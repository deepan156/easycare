#include "http.h"
#include "db.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MAX_REQUEST_SIZE (1024 * 1024)

/* ============================================================================
 * Small String & JSON Helpers
 * ========================================================================== */

static void trim_inplace(char *s) {
    if (!s) return;
    size_t len = strlen(s);
    size_t start = 0;
    while (start < len && isspace((unsigned char)s[start])) {
        start++;
    }
    size_t end = len;
    while (end > start && isspace((unsigned char)s[end - 1])) {
        end--;
    }
    if (start > 0 && end > start) {
        memmove(s, s + start, end - start);
    }
    s[end - start] = '\0';
}

/* Finds a top-level key in a JSON object and returns a pointer right after ':'. */
static const char *json_find_value(const char *json, const char *key) {
    if (!json || !key) return NULL;
    const char *p = json;
    while (*p && isspace((unsigned char)*p)) p++;
    if (*p != '{') return NULL;
    p++;

    int depth = 1;
    while (*p && depth > 0) {
        while (*p && isspace((unsigned char)*p)) p++;
        if (*p == '}') {
            depth--;
            p++;
            continue;
        }
        if (*p == ',') {
            p++;
            continue;
        }

        if (depth == 1 && *p == '"') {
            p++; /* skip opening quote */
            char cur_key[128];
            size_t k = 0;
            while (*p && *p != '"') {
                if (*p == '\\' && *(p + 1)) {
                    p++;
                }
                if (k + 1 < sizeof(cur_key)) {
                    cur_key[k++] = *p;
                }
                p++;
            }
            cur_key[k] = '\0';
            if (*p == '"') p++;

            while (*p && isspace((unsigned char)*p)) p++;
            if (*p == ':') {
                p++;
                while (*p && isspace((unsigned char)*p)) p++;
                if (strcmp(cur_key, key) == 0) {
                    return p;
                }
                /* Skip this value so we move to the next top-level key */
                if (*p == '"') {
                    p++;
                    while (*p && *p != '"') {
                        if (*p == '\\' && *(p + 1)) p++;
                        p++;
                    }
                    if (*p == '"') p++;
                } else if (*p == '{' || *p == '[') {
                    char open_c = *p;
                    char close_c = (open_c == '{') ? '}' : ']';
                    int sub = 1;
                    p++;
                    while (*p && sub > 0) {
                        if (*p == '"') {
                            p++;
                            while (*p && *p != '"') {
                                if (*p == '\\' && *(p + 1)) p++;
                                p++;
                            }
                            if (*p == '"') p++;
                            continue;
                        }
                        if (*p == open_c) sub++;
                        else if (*p == close_c) sub--;
                        p++;
                    }
                } else {
                    while (*p && *p != ',' && *p != '}') p++;
                }
                continue;
            }
        } else {
            p++;
        }
    }
    return NULL;
}

static int json_get_string(const char *json, const char *key, char *out, size_t out_size) {
    if (!out || out_size == 0) return 0;
    out[0] = '\0';

    const char *v = json_find_value(json, key);
    if (!v || *v != '"') return 0;
    v++;

    size_t i = 0;
    while (*v && *v != '"') {
        char ch = *v;
        if (ch == '\\' && *(v + 1)) {
            v++;
            switch (*v) {
                case '"':  ch = '"'; break;
                case '\\': ch = '\\'; break;
                case '/':  ch = '/'; break;
                case 'b':  ch = '\b'; break;
                case 'f':  ch = '\f'; break;
                case 'n':  ch = '\n'; break;
                case 'r':  ch = '\r'; break;
                case 't':  ch = '\t'; break;
                default:   ch = *v; break;
            }
        }
        if (i + 1 < out_size) {
            out[i++] = ch;
        }
        v++;
    }
    out[i] = '\0';
    trim_inplace(out);
    return 1;
}

static int json_get_int(const char *json, const char *key, int *out_val) {
    const char *v = json_find_value(json, key);
    if (!v) return 0;

    char buf[64];
    size_t i = 0;
    if (*v == '"') {
        v++;
        while (*v && *v != '"' && i + 1 < sizeof(buf)) {
            buf[i++] = *v++;
        }
    } else {
        while (*v && *v != ',' && *v != '}' && !isspace((unsigned char)*v) && i + 1 < sizeof(buf)) {
            buf[i++] = *v++;
        }
    }
    buf[i] = '\0';
    if (buf[0] == '\0') return 0;

    char *endptr = NULL;
    long val = strtol(buf, &endptr, 10);
    if (*endptr != '\0') return 0;
    *out_val = (int)val;
    return 1;
}

static int json_get_double(const char *json, const char *key, double *out_val) {
    const char *v = json_find_value(json, key);
    if (!v) return 0;

    char buf[64];
    size_t i = 0;
    if (*v == '"') {
        v++;
        while (*v && *v != '"' && i + 1 < sizeof(buf)) {
            buf[i++] = *v++;
        }
    } else {
        while (*v && *v != ',' && *v != '}' && !isspace((unsigned char)*v) && i + 1 < sizeof(buf)) {
            buf[i++] = *v++;
        }
    }
    buf[i] = '\0';
    if (buf[0] == '\0') return 0;

    char *endptr = NULL;
    double val = strtod(buf, &endptr);
    if (*endptr != '\0') return 0;
    *out_val = val;
    return 1;
}

/* ============================================================================
 * HTTP Response Helpers
 * ========================================================================== */

static void send_all(SOCKET sock, const char *buf, size_t len) {
    size_t sent = 0;
    while (sent < len) {
        int n = send(sock, buf + sent, (int)(len - sent), 0);
        if (n <= 0) break;
        sent += (size_t)n;
    }
}

static void send_response(SOCKET sock, int status_code, const char *status_text,
                          const char *content_type, const char *body, size_t body_len,
                          int no_cache) {
    char header[1024];
    int hlen = snprintf(
        header, sizeof(header),
        "HTTP/1.1 %d %s\r\n"
        "Content-Type: %s\r\n"
        "Content-Length: %zu\r\n"
        "Access-Control-Allow-Origin: *\r\n"
        "Access-Control-Allow-Methods: GET, POST, PUT, DELETE, OPTIONS\r\n"
        "Access-Control-Allow-Headers: Content-Type\r\n"
        "%s"
        "Connection: close\r\n\r\n",
        status_code, status_text, content_type, body_len,
        no_cache ? "Cache-Control: no-store\r\n" : ""
    );
    if (hlen > 0) {
        send_all(sock, header, (size_t)hlen);
    }
    if (body && body_len > 0) {
        send_all(sock, body, body_len);
    }
}

static void send_json(SOCKET sock, int status_code, const char *status_text, const char *json) {
    send_response(sock, status_code, status_text, "application/json; charset=utf-8",
                  json, strlen(json), 1);
}

static void send_error_json(SOCKET sock, int status_code, const char *status_text, const char *message) {
    StringBuilder sb;
    sb_init(&sb);
    sb_append(&sb, "{\"error\":");
    sb_append_json_str(&sb, message);
    sb_append(&sb, "}");
    send_json(sock, status_code, status_text, sb.data ? sb.data : "{\"error\":\"Server error\"}");
    sb_free(&sb);
}

static void serve_static_file(SOCKET sock, const char *frontend_dir, const char *filename, const char *mime) {
    char full_path[1024];
    snprintf(full_path, sizeof(full_path), "%s\\%s", frontend_dir, filename);

    FILE *f = fopen(full_path, "rb");
    if (!f) {
        send_error_json(sock, 404, "Not Found", "Requested page or file was not found.");
        return;
    }

    fseek(f, 0, SEEK_END);
    long fsize = ftell(f);
    fseek(f, 0, SEEK_SET);
    if (fsize < 0) {
        fclose(f);
        send_error_json(sock, 500, "Internal Server Error", "Could not read file.");
        return;
    }

    char *buf = (char *)malloc((size_t)fsize + 1);
    if (!buf) {
        fclose(f);
        send_error_json(sock, 500, "Internal Server Error", "Out of memory.");
        return;
    }

    size_t read_bytes = fread(buf, 1, (size_t)fsize, f);
    fclose(f);

    send_response(sock, 200, "OK", mime, buf, read_bytes, 0);
    free(buf);
}

/* Extracts integer ID from routes like /api/patients/12 */
static int parse_route_id(const char *path, const char *prefix, int *out_id) {
    size_t plen = strlen(prefix);
    if (strncmp(path, prefix, plen) != 0) return 0;
    const char *id_str = path + plen;
    if (*id_str == '\0') return 0;
    char *endptr = NULL;
    long val = strtol(id_str, &endptr, 10);
    if (*endptr != '\0' || val <= 0) return 0;
    *out_id = (int)val;
    return 1;
}

static void extract_query_param(const char *query, const char *key, char *out, size_t out_size) {
    out[0] = '\0';
    if (!query || !key) return;
    size_t klen = strlen(key);
    const char *p = query;
    while (*p) {
        if (strncmp(p, key, klen) == 0 && p[klen] == '=') {
            const char *val = p + klen + 1;
            size_t i = 0;
            while (*val && *val != '&' && i + 1 < out_size) {
                out[i++] = *val++;
            }
            out[i] = '\0';
            return;
        }
        const char *amp = strchr(p, '&');
        if (!amp) break;
        p = amp + 1;
    }
}

/* ============================================================================
 * API Route Handlers
 * ========================================================================== */

static void handle_api(SOCKET sock, const char *method, const char *path,
                       const char *query, const char *body) {
    char err[256] = {0};

    /* 0. Authentication: Login & New Patient Registration */
    if (strcmp(method, "POST") == 0 && strcmp(path, "/api/login") == 0) {
        char username[128], password[128], expected_role[32];
        json_get_string(body, "username", username, sizeof(username));
        json_get_string(body, "password", password, sizeof(password));
        json_get_string(body, "role", expected_role, sizeof(expected_role));

        if (username[0] == '\0' || password[0] == '\0') {
            send_error_json(sock, 400, "Bad Request", "Please enter both username and password.");
            return;
        }

        StringBuilder sb;
        sb_init(&sb);
        int status = 200;
        if (db_login_user(username, password, expected_role, &sb, &status, err, sizeof(err))) {
            send_json(sock, 200, "OK", sb.data);
        } else {
            send_error_json(sock, status, status == 403 ? "Forbidden" : "Unauthorized", err);
        }
        sb_free(&sb);
        return;
    }

    if (strcmp(method, "POST") == 0 && strcmp(path, "/api/register") == 0) {
        char username[128], password[128], name[128], gender[32], phone[32], address[256], blood[16];
        int age = -1;

        json_get_string(body, "username", username, sizeof(username));
        json_get_string(body, "password", password, sizeof(password));
        json_get_string(body, "name", name, sizeof(name));
        json_get_string(body, "gender", gender, sizeof(gender));
        json_get_string(body, "phone", phone, sizeof(phone));
        json_get_string(body, "address", address, sizeof(address));
        json_get_string(body, "bloodGroup", blood, sizeof(blood));

        if (strlen(username) < 3) {
            send_error_json(sock, 400, "Bad Request", "Username must be at least 3 characters.");
            return;
        }
        if (strlen(password) < 4) {
            send_error_json(sock, 400, "Bad Request", "Password must be at least 4 characters.");
            return;
        }
        if (name[0] == '\0') {
            send_error_json(sock, 400, "Bad Request", "Please enter your full name.");
            return;
        }
        if (!json_get_int(body, "age", &age) || age < 0 || age > 120) {
            send_error_json(sock, 400, "Bad Request", "Please enter a valid age between 0 and 120.");
            return;
        }
        if (gender[0] == '\0' || strlen(phone) < 5 || address[0] == '\0' || blood[0] == '\0') {
            send_error_json(sock, 400, "Bad Request", "Please fill in all registration fields.");
            return;
        }

        StringBuilder sb;
        sb_init(&sb);
        int status = 201;
        if (db_register_patient_user(username, password, name, age, gender, phone, address, blood,
                                     &sb, &status, err, sizeof(err))) {
            send_json(sock, 201, "Created", sb.data);
        } else {
            send_error_json(sock, status, status == 400 ? "Bad Request" : "Internal Server Error", err);
        }
        sb_free(&sb);
        return;
    }

    /* 1. Dashboard */
    if (strcmp(method, "GET") == 0 && strcmp(path, "/api/dashboard") == 0) {
        char today[32];
        extract_query_param(query, "date", today, sizeof(today));
        StringBuilder sb;
        sb_init(&sb);
        if (db_get_dashboard_json(&sb, today, err, sizeof(err))) {
            send_json(sock, 200, "OK", sb.data);
        } else {
            send_error_json(sock, 500, "Internal Server Error", err);
        }
        sb_free(&sb);
        return;
    }

    /* 2. Patients */
    if (strcmp(method, "GET") == 0 && strcmp(path, "/api/patients") == 0) {
        StringBuilder sb;
        sb_init(&sb);
        if (db_list_patients_json(&sb, err, sizeof(err))) {
            send_json(sock, 200, "OK", sb.data);
        } else {
            send_error_json(sock, 500, "Internal Server Error", err);
        }
        sb_free(&sb);
        return;
    }

    if (strcmp(method, "POST") == 0 && strcmp(path, "/api/patients") == 0) {
        char name[128], gender[32], phone[32], address[256], blood[16];
        int age = -1;

        json_get_string(body, "name", name, sizeof(name));
        json_get_string(body, "gender", gender, sizeof(gender));
        json_get_string(body, "phone", phone, sizeof(phone));
        json_get_string(body, "address", address, sizeof(address));
        json_get_string(body, "bloodGroup", blood, sizeof(blood));

        if (name[0] == '\0') {
            send_error_json(sock, 400, "Bad Request", "Please enter the patient's name.");
            return;
        }
        if (!json_get_int(body, "age", &age) || age < 0 || age > 120) {
            send_error_json(sock, 400, "Bad Request", "Please enter a valid age between 0 and 120.");
            return;
        }
        if (gender[0] == '\0') {
            send_error_json(sock, 400, "Bad Request", "Please select the patient's gender.");
            return;
        }
        if (strlen(phone) < 5) {
            send_error_json(sock, 400, "Bad Request", "Please enter a valid phone number.");
            return;
        }
        if (address[0] == '\0') {
            send_error_json(sock, 400, "Bad Request", "Please enter the patient's address.");
            return;
        }
        if (blood[0] == '\0') {
            send_error_json(sock, 400, "Bad Request", "Please select a blood group.");
            return;
        }

        int new_id = 0;
        if (db_add_patient(name, age, gender, phone, address, blood, &new_id, err, sizeof(err))) {
            char gen_user[64] = {0};
            db_create_default_login_for_patient(new_id, name, gen_user, sizeof(gen_user));
            StringBuilder sb;
            sb_init(&sb);
            sb_appendf(&sb, "{\"id\":%d,\"username\":", new_id);
            sb_append_json_str(&sb, gen_user);
            sb_append(&sb, ",\"message\":\"Patient added successfully.\"}");
            send_json(sock, 201, "Created", sb.data);
            sb_free(&sb);
        } else {
            send_error_json(sock, 500, "Internal Server Error", err);
        }
        return;
    }

    int id = 0;
    if (strcmp(method, "PUT") == 0 && parse_route_id(path, "/api/patients/", &id)) {
        char name[128], gender[32], phone[32], address[256], blood[16];
        int age = -1;

        json_get_string(body, "name", name, sizeof(name));
        json_get_string(body, "gender", gender, sizeof(gender));
        json_get_string(body, "phone", phone, sizeof(phone));
        json_get_string(body, "address", address, sizeof(address));
        json_get_string(body, "bloodGroup", blood, sizeof(blood));

        if (name[0] == '\0') {
            send_error_json(sock, 400, "Bad Request", "Please enter the patient's name.");
            return;
        }
        if (!json_get_int(body, "age", &age) || age < 0 || age > 120) {
            send_error_json(sock, 400, "Bad Request", "Please enter a valid age between 0 and 120.");
            return;
        }
        if (gender[0] == '\0' || strlen(phone) < 5 || address[0] == '\0' || blood[0] == '\0') {
            send_error_json(sock, 400, "Bad Request", "Please fill in all patient fields.");
            return;
        }

        if (db_update_patient(id, name, age, gender, phone, address, blood, err, sizeof(err))) {
            send_json(sock, 200, "OK", "{\"message\":\"Patient updated successfully.\"}");
        } else {
            send_error_json(sock, 404, "Not Found", err);
        }
        return;
    }

    if (strcmp(method, "DELETE") == 0 && parse_route_id(path, "/api/patients/", &id)) {
        if (db_delete_patient(id, err, sizeof(err))) {
            send_json(sock, 200, "OK", "{\"message\":\"Patient deleted successfully.\"}");
        } else {
            send_error_json(sock, 404, "Not Found", err);
        }
        return;
    }

    /* 3. Doctors */
    if (strcmp(method, "GET") == 0 && strcmp(path, "/api/doctors") == 0) {
        StringBuilder sb;
        sb_init(&sb);
        if (db_list_doctors_json(&sb, err, sizeof(err))) {
            send_json(sock, 200, "OK", sb.data);
        } else {
            send_error_json(sock, 500, "Internal Server Error", err);
        }
        sb_free(&sb);
        return;
    }

    if (strcmp(method, "POST") == 0 && strcmp(path, "/api/doctors") == 0) {
        char doc_id[64], name[128], spec[128], phone[32], dept[128], avail[32];
        json_get_string(body, "doctorId", doc_id, sizeof(doc_id));
        json_get_string(body, "name", name, sizeof(name));
        json_get_string(body, "specialization", spec, sizeof(spec));
        json_get_string(body, "phone", phone, sizeof(phone));
        json_get_string(body, "department", dept, sizeof(dept));
        json_get_string(body, "availability", avail, sizeof(avail));
        if (avail[0] == '\0') snprintf(avail, sizeof(avail), "Available");

        if (name[0] == '\0') {
            send_error_json(sock, 400, "Bad Request", "Please enter the doctor's name.");
            return;
        }
        if (doc_id[0] == '\0') {
            send_error_json(sock, 400, "Bad Request", "Please enter a Doctor ID (for example, DOC-104).");
            return;
        }
        if (spec[0] == '\0' || strlen(phone) < 5 || dept[0] == '\0') {
            send_error_json(sock, 400, "Bad Request", "Please fill in specialization, phone number, and department.");
            return;
        }

        int new_id = 0;
        if (db_add_doctor(doc_id, name, spec, phone, dept, avail, &new_id, err, sizeof(err))) {
            char resp[128];
            snprintf(resp, sizeof(resp), "{\"id\":%d,\"message\":\"Doctor added successfully.\"}", new_id);
            send_json(sock, 201, "Created", resp);
        } else {
            send_error_json(sock, 400, "Bad Request", err);
        }
        return;
    }

    if (strcmp(method, "PUT") == 0 && parse_route_id(path, "/api/doctors/", &id)) {
        char doc_id[64], name[128], spec[128], phone[32], dept[128], avail[32];
        json_get_string(body, "doctorId", doc_id, sizeof(doc_id));
        json_get_string(body, "name", name, sizeof(name));
        json_get_string(body, "specialization", spec, sizeof(spec));
        json_get_string(body, "phone", phone, sizeof(phone));
        json_get_string(body, "department", dept, sizeof(dept));
        json_get_string(body, "availability", avail, sizeof(avail));
        if (avail[0] == '\0') snprintf(avail, sizeof(avail), "Available");

        if (name[0] == '\0' || doc_id[0] == '\0' || spec[0] == '\0' || strlen(phone) < 5 || dept[0] == '\0') {
            send_error_json(sock, 400, "Bad Request", "Please fill in all doctor details.");
            return;
        }

        if (db_update_doctor(id, doc_id, name, spec, phone, dept, avail, err, sizeof(err))) {
            send_json(sock, 200, "OK", "{\"message\":\"Doctor updated successfully.\"}");
        } else {
            send_error_json(sock, 400, "Bad Request", err);
        }
        return;
    }

    if (strcmp(method, "DELETE") == 0 && parse_route_id(path, "/api/doctors/", &id)) {
        if (db_delete_doctor(id, err, sizeof(err))) {
            send_json(sock, 200, "OK", "{\"message\":\"Doctor deleted successfully.\"}");
        } else {
            send_error_json(sock, 404, "Not Found", err);
        }
        return;
    }

    /* 4. Appointments */
    if (strcmp(method, "GET") == 0 && strcmp(path, "/api/appointments") == 0) {
        StringBuilder sb;
        sb_init(&sb);
        if (db_list_appointments_json(&sb, err, sizeof(err))) {
            send_json(sock, 200, "OK", sb.data);
        } else {
            send_error_json(sock, 500, "Internal Server Error", err);
        }
        sb_free(&sb);
        return;
    }

    if (strcmp(method, "POST") == 0 && strcmp(path, "/api/appointments") == 0) {
        char patient[128], doctor[128], date_str[32], time_str[32], status[32];
        json_get_string(body, "patientName", patient, sizeof(patient));
        json_get_string(body, "doctorName", doctor, sizeof(doctor));
        json_get_string(body, "date", date_str, sizeof(date_str));
        json_get_string(body, "time", time_str, sizeof(time_str));
        json_get_string(body, "status", status, sizeof(status));

        if (patient[0] == '\0') {
            send_error_json(sock, 400, "Bad Request", "Please select a patient.");
            return;
        }
        if (doctor[0] == '\0') {
            send_error_json(sock, 400, "Bad Request", "Please select a doctor.");
            return;
        }
        if (date_str[0] == '\0' || time_str[0] == '\0') {
            send_error_json(sock, 400, "Bad Request", "Please choose an appointment date and time.");
            return;
        }
        if (status[0] == '\0') {
            snprintf(status, sizeof(status), "Scheduled");
        }

        int doc_available = 1;
        if (db_is_doctor_available(doctor, &doc_available) && !doc_available) {
            char msg[256];
            snprintf(msg, sizeof(msg),
                     "%s is currently not available. Please book another available doctor.",
                     doctor);
            send_error_json(sock, 400, "Bad Request", msg);
            return;
        }

        int new_id = 0;
        if (db_add_appointment(patient, doctor, date_str, time_str, status, &new_id, err, sizeof(err))) {
            char resp[128];
            snprintf(resp, sizeof(resp), "{\"id\":%d,\"message\":\"Appointment booked successfully.\"}", new_id);
            send_json(sock, 201, "Created", resp);
        } else {
            send_error_json(sock, 500, "Internal Server Error", err);
        }
        return;
    }

    if (strcmp(method, "PUT") == 0 && parse_route_id(path, "/api/appointments/", &id)) {
        char patient[128], doctor[128], date_str[32], time_str[32], status[32];
        json_get_string(body, "patientName", patient, sizeof(patient));
        json_get_string(body, "doctorName", doctor, sizeof(doctor));
        json_get_string(body, "date", date_str, sizeof(date_str));
        json_get_string(body, "time", time_str, sizeof(time_str));
        json_get_string(body, "status", status, sizeof(status));

        if (patient[0] == '\0' || doctor[0] == '\0' || date_str[0] == '\0' || time_str[0] == '\0' || status[0] == '\0') {
            send_error_json(sock, 400, "Bad Request", "Please fill in all appointment fields.");
            return;
        }

        if (db_update_appointment(id, patient, doctor, date_str, time_str, status, err, sizeof(err))) {
            send_json(sock, 200, "OK", "{\"message\":\"Appointment updated successfully.\"}");
        } else {
            send_error_json(sock, 404, "Not Found", err);
        }
        return;
    }

    if (strcmp(method, "DELETE") == 0 && parse_route_id(path, "/api/appointments/", &id)) {
        if (db_delete_appointment(id, err, sizeof(err))) {
            send_json(sock, 200, "OK", "{\"message\":\"Appointment deleted.\"}");
        } else {
            send_error_json(sock, 404, "Not Found", err);
        }
        return;
    }

    /* 5. Billing */
    if (strcmp(method, "GET") == 0 && strcmp(path, "/api/bills") == 0) {
        StringBuilder sb;
        sb_init(&sb);
        if (db_list_bills_json(&sb, err, sizeof(err))) {
            send_json(sock, 200, "OK", sb.data);
        } else {
            send_error_json(sock, 500, "Internal Server Error", err);
        }
        sb_free(&sb);
        return;
    }

    if (strcmp(method, "POST") == 0 && strcmp(path, "/api/bills") == 0) {
        char patient[128];
        double consult = 0.0, medicine = 0.0, treatment = 0.0;

        json_get_string(body, "patientName", patient, sizeof(patient));
        if (patient[0] == '\0') {
            send_error_json(sock, 400, "Bad Request", "Please select a patient for this bill.");
            return;
        }
        if (!json_get_double(body, "consultationFee", &consult) || consult < 0 ||
            !json_get_double(body, "medicineCharges", &medicine) || medicine < 0 ||
            !json_get_double(body, "treatmentCharges", &treatment) || treatment < 0) {
            send_error_json(sock, 400, "Bad Request", "Charges must be valid non-negative numbers.");
            return;
        }

        int new_id = 0;
        double total = 0.0;
        if (db_add_bill(patient, consult, medicine, treatment, &new_id, &total, err, sizeof(err))) {
            char resp[160];
            snprintf(resp, sizeof(resp),
                     "{\"id\":%d,\"totalAmount\":%.2f,\"message\":\"Bill saved successfully.\"}",
                     new_id, total);
            send_json(sock, 201, "Created", resp);
        } else {
            send_error_json(sock, 500, "Internal Server Error", err);
        }
        return;
    }

    if (strcmp(method, "DELETE") == 0 && parse_route_id(path, "/api/bills/", &id)) {
        if (db_delete_bill(id, err, sizeof(err))) {
            send_json(sock, 200, "OK", "{\"message\":\"Bill deleted.\"}");
        } else {
            send_error_json(sock, 404, "Not Found", err);
        }
        return;
    }

    send_error_json(sock, 404, "Not Found", "API endpoint not found.");
}

/* ============================================================================
 * HTTP Request Reader & Dispatcher
 * ========================================================================== */

static int find_header_end(const char *buf, size_t len) {
    for (size_t i = 0; i + 3 < len; i++) {
        if (buf[i] == '\r' && buf[i + 1] == '\n' && buf[i + 2] == '\r' && buf[i + 3] == '\n') {
            return (int)i;
        }
    }
    return -1;
}

static int parse_content_length(const char *headers) {
    const char *p = headers;
    while (*p) {
        if (_strnicmp(p, "Content-Length:", 15) == 0) {
            return atoi(p + 15);
        }
        const char *nl = strchr(p, '\n');
        if (!nl) break;
        p = nl + 1;
    }
    return 0;
}

void http_handle_client(SOCKET client_sock, const char *frontend_dir) {
    char *req = (char *)malloc(MAX_REQUEST_SIZE + 1);
    if (!req) {
        closesocket(client_sock);
        return;
    }

    size_t total = 0;
    int header_end = -1;
    int content_length = 0;

    while (total < MAX_REQUEST_SIZE) {
        int n = recv(client_sock, req + total, (int)(MAX_REQUEST_SIZE - total), 0);
        if (n <= 0) break;
        total += (size_t)n;
        req[total] = '\0';

        if (header_end < 0) {
            header_end = find_header_end(req, total);
            if (header_end >= 0) {
                req[header_end] = '\0';
                content_length = parse_content_length(req);
                if (content_length < 0) content_length = 0;
                if ((size_t)(header_end + 4 + content_length) > MAX_REQUEST_SIZE) {
                    send_error_json(client_sock, 413, "Payload Too Large", "Request is too large.");
                    free(req);
                    closesocket(client_sock);
                    return;
                }
            }
        }

        if (header_end >= 0 && total >= (size_t)(header_end + 4 + content_length)) {
            break;
        }
    }

    if (header_end < 0) {
        free(req);
        closesocket(client_sock);
        return;
    }

    char method[16] = {0};
    char raw_target[512] = {0};
    if (sscanf(req, "%15s %511s", method, raw_target) != 2) {
        send_error_json(client_sock, 400, "Bad Request", "Malformed HTTP request.");
        free(req);
        closesocket(client_sock);
        return;
    }

    if (strcmp(method, "OPTIONS") == 0) {
        send_response(client_sock, 204, "No Content", "text/plain", "", 0, 1);
        free(req);
        closesocket(client_sock);
        return;
    }

    /* Separate path and optional query string */
    char path[512] = {0};
    char query[512] = {0};
    char *qmark = strchr(raw_target, '?');
    if (qmark) {
        size_t plen = (size_t)(qmark - raw_target);
        if (plen >= sizeof(path)) plen = sizeof(path) - 1;
        memcpy(path, raw_target, plen);
        path[plen] = '\0';
        snprintf(query, sizeof(query), "%s", qmark + 1);
    } else {
        snprintf(path, sizeof(path), "%s", raw_target);
    }

    const char *body = req + header_end + 4;

    if (strstr(path, "..") != NULL) {
        send_error_json(client_sock, 403, "Forbidden", "Invalid path.");
    } else if (strncmp(path, "/api/", 5) == 0) {
        handle_api(client_sock, method, path, query, body);
    } else if (strcmp(method, "GET") == 0) {
        if (strcmp(path, "/") == 0 || strcmp(path, "/index.html") == 0) {
            serve_static_file(client_sock, frontend_dir, "index.html", "text/html; charset=utf-8");
        } else if (strcmp(path, "/style.css") == 0) {
            serve_static_file(client_sock, frontend_dir, "style.css", "text/css; charset=utf-8");
        } else if (strcmp(path, "/app.js") == 0) {
            serve_static_file(client_sock, frontend_dir, "app.js", "application/javascript; charset=utf-8");
        } else if (strcmp(path, "/bg-hospital.jpg") == 0) {
            serve_static_file(client_sock, frontend_dir, "bg-hospital.jpg", "image/jpeg");
        } else {
            send_error_json(client_sock, 404, "Not Found", "Page not found.");
        }
    } else {
        send_error_json(client_sock, 405, "Method Not Allowed", "Unsupported HTTP method.");
    }

    free(req);
    closesocket(client_sock);
}
