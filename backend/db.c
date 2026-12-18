#include "db.h"

#include <ctype.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static sqlite3 *g_db = NULL;

/* ============================================================================
 * Dynamic StringBuilder Helpers
 * ========================================================================== */

void sb_init(StringBuilder *sb) {
    sb->cap = 1024;
    sb->len = 0;
    sb->data = (char *)malloc(sb->cap);
    if (sb->data) {
        sb->data[0] = '\0';
    }
}

void sb_free(StringBuilder *sb) {
    free(sb->data);
    sb->data = NULL;
    sb->len = 0;
    sb->cap = 0;
}

static int sb_ensure(StringBuilder *sb, size_t extra) {
    if (!sb->data) return 0;
    if (sb->len + extra + 1 <= sb->cap) return 1;

    size_t new_cap = sb->cap;
    while (sb->len + extra + 1 > new_cap) {
        new_cap *= 2;
    }
    char *new_data = (char *)realloc(sb->data, new_cap);
    if (!new_data) return 0;
    sb->data = new_data;
    sb->cap = new_cap;
    return 1;
}

int sb_append(StringBuilder *sb, const char *str) {
    if (!str) return 1;
    size_t n = strlen(str);
    if (!sb_ensure(sb, n)) return 0;
    memcpy(sb->data + sb->len, str, n + 1);
    sb->len += n;
    return 1;
}

int sb_appendf(StringBuilder *sb, const char *fmt, ...) {
    va_list args;
    va_start(args, fmt);
    va_list args_copy;
    va_copy(args_copy, args);
    int needed = vsnprintf(NULL, 0, fmt, args_copy);
    va_end(args_copy);

    if (needed < 0) {
        va_end(args);
        return 0;
    }
    if (!sb_ensure(sb, (size_t)needed)) {
        va_end(args);
        return 0;
    }
    vsnprintf(sb->data + sb->len, (size_t)needed + 1, fmt, args);
    sb->len += (size_t)needed;
    va_end(args);
    return 1;
}

int sb_append_json_str(StringBuilder *sb, const char *str) {
    if (!str) {
        return sb_append(sb, "\"\"");
    }
    if (!sb_append(sb, "\"")) return 0;

    for (const unsigned char *p = (const unsigned char *)str; *p; p++) {
        unsigned char c = *p;
        switch (c) {
            case '\"': if (!sb_append(sb, "\\\"")) return 0; break;
            case '\\': if (!sb_append(sb, "\\\\")) return 0; break;
            case '\b': if (!sb_append(sb, "\\b"))  return 0; break;
            case '\f': if (!sb_append(sb, "\\f"))  return 0; break;
            case '\n': if (!sb_append(sb, "\\n"))  return 0; break;
            case '\r': if (!sb_append(sb, "\\r"))  return 0; break;
            case '\t': if (!sb_append(sb, "\\t"))  return 0; break;
            default:
                if (c < 0x20) {
                    if (!sb_appendf(sb, "\\u%04x", c)) return 0;
                } else {
                    char ch[2] = {(char)c, '\0'};
                    if (!sb_append(sb, ch)) return 0;
                }
                break;
        }
    }
    return sb_append(sb, "\"");
}

static void set_err(char *err_buf, size_t err_size, const char *msg) {
    if (err_buf && err_size > 0) {
        snprintf(err_buf, err_size, "%s", msg ? msg : "Database error.");
    }
}

static const char *safe_col_text(sqlite3_stmt *stmt, int col) {
    const unsigned char *txt = sqlite3_column_text(stmt, col);
    return txt ? (const char *)txt : "";
}

/* ============================================================================
 * Database Open / Close / Initialization
 * ========================================================================== */

int db_open(const char *db_path) {
    if (sqlite3_open(db_path, &g_db) != SQLITE_OK) {
        fprintf(stderr, "Failed to open SQLite database: %s\n",
                g_db ? sqlite3_errmsg(g_db) : "out of memory");
        if (g_db) {
            sqlite3_close(g_db);
            g_db = NULL;
        }
        return 0;
    }
    sqlite3_busy_timeout(g_db, 3000);
    return 1;
}

void db_close(void) {
    if (g_db) {
        sqlite3_close(g_db);
        g_db = NULL;
    }
}

static int exec_sql(const char *sql) {
    char *errmsg = NULL;
    int rc = sqlite3_exec(g_db, sql, NULL, NULL, &errmsg);
    if (rc != SQLITE_OK) {
        fprintf(stderr, "SQLite error: %s\n", errmsg ? errmsg : "unknown");
        sqlite3_free(errmsg);
        return 0;
    }
    return 1;
}

int db_init_schema_and_seed(void) {
    const char *schema_sql =
        "CREATE TABLE IF NOT EXISTS app_meta ("
        "  key TEXT PRIMARY KEY,"
        "  value TEXT NOT NULL"
        ");"
        "CREATE TABLE IF NOT EXISTS patients ("
        "  id INTEGER PRIMARY KEY AUTOINCREMENT,"
        "  name TEXT NOT NULL,"
        "  age INTEGER NOT NULL,"
        "  gender TEXT NOT NULL,"
        "  phone TEXT NOT NULL,"
        "  address TEXT NOT NULL,"
        "  blood_group TEXT NOT NULL,"
        "  created_at TEXT DEFAULT (datetime('now', 'localtime'))"
        ");"
        "CREATE TABLE IF NOT EXISTS doctors ("
        "  id INTEGER PRIMARY KEY AUTOINCREMENT,"
        "  doctor_code TEXT NOT NULL UNIQUE,"
        "  name TEXT NOT NULL,"
        "  specialization TEXT NOT NULL,"
        "  phone TEXT NOT NULL,"
        "  department TEXT NOT NULL,"
        "  availability TEXT NOT NULL DEFAULT 'Available',"
        "  created_at TEXT DEFAULT (datetime('now', 'localtime'))"
        ");"
        "CREATE TABLE IF NOT EXISTS appointments ("
        "  id INTEGER PRIMARY KEY AUTOINCREMENT,"
        "  patient_name TEXT NOT NULL,"
        "  doctor_name TEXT NOT NULL,"
        "  appointment_date TEXT NOT NULL,"
        "  appointment_time TEXT NOT NULL,"
        "  status TEXT NOT NULL,"
        "  created_at TEXT DEFAULT (datetime('now', 'localtime'))"
        ");"
        "CREATE TABLE IF NOT EXISTS bills ("
        "  id INTEGER PRIMARY KEY AUTOINCREMENT,"
        "  patient_name TEXT NOT NULL,"
        "  consultation_fee REAL NOT NULL,"
        "  medicine_charges REAL NOT NULL,"
        "  treatment_charges REAL NOT NULL,"
        "  total_amount REAL NOT NULL,"
        "  created_at TEXT DEFAULT (datetime('now', 'localtime'))"
        ");"
        "CREATE TABLE IF NOT EXISTS users ("
        "  id INTEGER PRIMARY KEY AUTOINCREMENT,"
        "  username TEXT NOT NULL UNIQUE,"
        "  password TEXT NOT NULL,"
        "  role TEXT NOT NULL,"
        "  full_name TEXT NOT NULL,"
        "  patient_id INTEGER,"
        "  created_at TEXT DEFAULT (datetime('now', 'localtime'))"
        ");";

    if (!exec_sql(schema_sql)) {
        return 0;
    }

    /* Safely migrate existing doctors table to include availability column if missing. */
    sqlite3_stmt *col_stmt = NULL;
    int has_availability = 0;
    if (sqlite3_prepare_v2(g_db, "PRAGMA table_info(doctors);", -1, &col_stmt, NULL) == SQLITE_OK) {
        while (sqlite3_step(col_stmt) == SQLITE_ROW) {
            const char *cname = safe_col_text(col_stmt, 1);
            if (strcmp(cname, "availability") == 0) {
                has_availability = 1;
                break;
            }
        }
        sqlite3_finalize(col_stmt);
    }
    if (!has_availability) {
        if (!exec_sql("ALTER TABLE doctors ADD COLUMN availability TEXT NOT NULL DEFAULT 'Available';")) {
            return 0;
        }
    }

    /* Check if initial fictional sample records have already been added. */
    sqlite3_stmt *stmt = NULL;
    int already_seeded = 0;
    if (sqlite3_prepare_v2(g_db, "SELECT value FROM app_meta WHERE key = 'seeded';", -1, &stmt, NULL) == SQLITE_OK) {
        if (sqlite3_step(stmt) == SQLITE_ROW) {
            already_seeded = 1;
        }
        sqlite3_finalize(stmt);
    }

    if (!already_seeded) {
        const char *seed_sql =
            "BEGIN TRANSACTION;"
            "INSERT INTO patients (name, age, gender, phone, address, blood_group) VALUES"
            "  ('Aarav Sharma', 21, 'Male', '9876543210', '14 College Road, Green Park', 'O+'),"
            "  ('Priya Nair', 19, 'Female', '9876501234', '22 Lakeview Hostel, Block B', 'A+'),"
            "  ('Rohan Verma', 45, 'Male', '9811223344', '78 Sunrise Apartments, Sector 5', 'B+'),"
            "  ('Maya Patel', 34, 'Female', '9822334455', '9 Garden Street, East Wing', 'AB+');"
            "INSERT INTO doctors (doctor_code, name, specialization, phone, department) VALUES"
            "  ('DOC-101', 'Dr. Ananya Rao', 'General Physician', '9900112233', 'General Medicine'),"
            "  ('DOC-102', 'Dr. Vikram Mehta', 'Cardiologist', '9900223344', 'Cardiology'),"
            "  ('DOC-103', 'Dr. Neha Kulkarni', 'Pediatrician', '9900334455', 'Pediatrics');"
            "INSERT INTO appointments (patient_name, doctor_name, appointment_date, appointment_time, status) VALUES"
            "  ('Aarav Sharma', 'Dr. Ananya Rao', date('now', 'localtime'), '10:30', 'Scheduled'),"
            "  ('Priya Nair', 'Dr. Vikram Mehta', date('now', 'localtime'), '14:00', 'Completed'),"
            "  ('Rohan Verma', 'Dr. Neha Kulkarni', date('now', 'localtime', '+1 day'), '11:15', 'Scheduled');"
            "INSERT INTO bills (patient_name, consultation_fee, medicine_charges, treatment_charges, total_amount) VALUES"
            "  ('Priya Nair', 500.00, 320.00, 250.00, 1070.00),"
            "  ('Aarav Sharma', 400.00, 180.00, 0.00, 580.00);"
            "INSERT INTO app_meta (key, value) VALUES ('seeded', '1');"
            "COMMIT;";

        if (!exec_sql(seed_sql)) {
            exec_sql("ROLLBACK;");
            return 0;
        }
    }

    /* Seed sample hospital & individual patient login accounts if not yet seeded. */
    int users_seeded = 0;
    stmt = NULL;
    if (sqlite3_prepare_v2(g_db, "SELECT value FROM app_meta WHERE key = 'seeded_users';", -1, &stmt, NULL) == SQLITE_OK) {
        if (sqlite3_step(stmt) == SQLITE_ROW) {
            users_seeded = 1;
        }
        sqlite3_finalize(stmt);
    }

    if (!users_seeded) {
        const char *seed_users_sql =
            "BEGIN TRANSACTION;"
            "INSERT OR IGNORE INTO users (username, password, role, full_name, patient_id) VALUES"
            "  ('admin', 'admin123', 'hospital', 'Hospital Admin', NULL),"
            "  ('doctor', 'doctor123', 'hospital', 'Dr. Ananya Rao', NULL),"
            "  ('aarav', 'patient123', 'patient', 'Aarav Sharma', (SELECT id FROM patients WHERE name = 'Aarav Sharma' LIMIT 1)),"
            "  ('priya', 'patient123', 'patient', 'Priya Nair', (SELECT id FROM patients WHERE name = 'Priya Nair' LIMIT 1)),"
            "  ('rohan', 'patient123', 'patient', 'Rohan Verma', (SELECT id FROM patients WHERE name = 'Rohan Verma' LIMIT 1)),"
            "  ('maya', 'patient123', 'patient', 'Maya Patel', (SELECT id FROM patients WHERE name = 'Maya Patel' LIMIT 1));"
            "INSERT OR REPLACE INTO app_meta (key, value) VALUES ('seeded_users', '1');"
            "COMMIT;";

        if (!exec_sql(seed_users_sql)) {
            exec_sql("ROLLBACK;");
            return 0;
        }
    }

    return 1;
}

/* ============================================================================
 * Dashboard Stats
 * ========================================================================== */

static int query_count(const char *sql, const char *param, int *out_count) {
    sqlite3_stmt *stmt = NULL;
    if (sqlite3_prepare_v2(g_db, sql, -1, &stmt, NULL) != SQLITE_OK) {
        return 0;
    }
    if (param) {
        sqlite3_bind_text(stmt, 1, param, -1, SQLITE_STATIC);
    }
    int ok = 0;
    if (sqlite3_step(stmt) == SQLITE_ROW) {
        *out_count = sqlite3_column_int(stmt, 0);
        ok = 1;
    }
    sqlite3_finalize(stmt);
    return ok;
}

int db_get_dashboard_json(StringBuilder *out, const char *today_date, char *err_buf, size_t err_size) {
    int total_patients = 0;
    int total_doctors = 0;
    int today_appointments = 0;
    int total_bills = 0;
    double total_revenue = 0.0;

    if (!query_count("SELECT COUNT(*) FROM patients;", NULL, &total_patients) ||
        !query_count("SELECT COUNT(*) FROM doctors;", NULL, &total_doctors) ||
        !query_count("SELECT COUNT(*) FROM bills;", NULL, &total_bills)) {
        set_err(err_buf, err_size, "Could not load dashboard summary counts.");
        return 0;
    }

    if (today_date && today_date[0] != '\0') {
        if (!query_count("SELECT COUNT(*) FROM appointments WHERE appointment_date = ?;",
                         today_date, &today_appointments)) {
            set_err(err_buf, err_size, "Could not load today's appointments count.");
            return 0;
        }
    } else {
        if (!query_count("SELECT COUNT(*) FROM appointments WHERE appointment_date = date('now', 'localtime');",
                         NULL, &today_appointments)) {
            set_err(err_buf, err_size, "Could not load today's appointments count.");
            return 0;
        }
    }

    sqlite3_stmt *stmt = NULL;
    if (sqlite3_prepare_v2(g_db, "SELECT COALESCE(SUM(total_amount), 0) FROM bills;", -1, &stmt, NULL) == SQLITE_OK) {
        if (sqlite3_step(stmt) == SQLITE_ROW) {
            total_revenue = sqlite3_column_double(stmt, 0);
        }
        sqlite3_finalize(stmt);
    }

    sb_appendf(out,
               "{\"totalPatients\":%d,\"totalDoctors\":%d,\"todayAppointments\":%d,"
               "\"totalBills\":%d,\"totalRevenue\":%.2f}",
               total_patients, total_doctors, today_appointments, total_bills, total_revenue);
    return 1;
}

/* ============================================================================
 * Patients CRUD
 * ========================================================================== */

int db_list_patients_json(StringBuilder *out, char *err_buf, size_t err_size) {
    sqlite3_stmt *stmt = NULL;
    const char *sql =
        "SELECT id, name, age, gender, phone, address, blood_group, created_at "
        "FROM patients ORDER BY id DESC;";

    if (sqlite3_prepare_v2(g_db, sql, -1, &stmt, NULL) != SQLITE_OK) {
        set_err(err_buf, err_size, "Could not load patient records.");
        return 0;
    }

    sb_append(out, "[");
    int first = 1;
    while (sqlite3_step(stmt) == SQLITE_ROW) {
        if (!first) sb_append(out, ",");
        first = 0;

        sb_appendf(out, "{\"id\":%d,", sqlite3_column_int(stmt, 0));
        sb_append(out, "\"name\":");
        sb_append_json_str(out, safe_col_text(stmt, 1));
        sb_appendf(out, ",\"age\":%d,", sqlite3_column_int(stmt, 2));
        sb_append(out, "\"gender\":");
        sb_append_json_str(out, safe_col_text(stmt, 3));
        sb_append(out, ",\"phone\":");
        sb_append_json_str(out, safe_col_text(stmt, 4));
        sb_append(out, ",\"address\":");
        sb_append_json_str(out, safe_col_text(stmt, 5));
        sb_append(out, ",\"bloodGroup\":");
        sb_append_json_str(out, safe_col_text(stmt, 6));
        sb_append(out, ",\"createdAt\":");
        sb_append_json_str(out, safe_col_text(stmt, 7));
        sb_append(out, "}");
    }
    sb_append(out, "]");
    sqlite3_finalize(stmt);
    return 1;
}

int db_add_patient(const char *name, int age, const char *gender, const char *phone,
                   const char *address, const char *blood_group, int *out_id,
                   char *err_buf, size_t err_size) {
    sqlite3_stmt *stmt = NULL;
    const char *sql =
        "INSERT INTO patients (name, age, gender, phone, address, blood_group) "
        "VALUES (?, ?, ?, ?, ?, ?);";

    if (sqlite3_prepare_v2(g_db, sql, -1, &stmt, NULL) != SQLITE_OK) {
        set_err(err_buf, err_size, "Could not prepare patient insert query.");
        return 0;
    }

    sqlite3_bind_text(stmt, 1, name, -1, SQLITE_TRANSIENT);
    sqlite3_bind_int(stmt, 2, age);
    sqlite3_bind_text(stmt, 3, gender, -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 4, phone, -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 5, address, -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 6, blood_group, -1, SQLITE_TRANSIENT);

    int rc = sqlite3_step(stmt);
    sqlite3_finalize(stmt);
    if (rc != SQLITE_DONE) {
        set_err(err_buf, err_size, "Could not save patient record.");
        return 0;
    }
    if (out_id) *out_id = (int)sqlite3_last_insert_rowid(g_db);
    return 1;
}

int db_update_patient(int id, const char *name, int age, const char *gender, const char *phone,
                      const char *address, const char *blood_group,
                      char *err_buf, size_t err_size) {
    sqlite3_stmt *stmt = NULL;
    const char *sql =
        "UPDATE patients SET name = ?, age = ?, gender = ?, phone = ?, "
        "address = ?, blood_group = ? WHERE id = ?;";

    if (sqlite3_prepare_v2(g_db, sql, -1, &stmt, NULL) != SQLITE_OK) {
        set_err(err_buf, err_size, "Could not prepare patient update query.");
        return 0;
    }

    sqlite3_bind_text(stmt, 1, name, -1, SQLITE_TRANSIENT);
    sqlite3_bind_int(stmt, 2, age);
    sqlite3_bind_text(stmt, 3, gender, -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 4, phone, -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 5, address, -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 6, blood_group, -1, SQLITE_TRANSIENT);
    sqlite3_bind_int(stmt, 7, id);

    int rc = sqlite3_step(stmt);
    sqlite3_finalize(stmt);
    if (rc != SQLITE_DONE) {
        set_err(err_buf, err_size, "Could not update patient record.");
        return 0;
    }
    if (sqlite3_changes(g_db) == 0) {
        set_err(err_buf, err_size, "Patient record was not found.");
        return 0;
    }
    return 1;
}

int db_delete_patient(int id, char *err_buf, size_t err_size) {
    sqlite3_stmt *stmt = NULL;
    if (sqlite3_prepare_v2(g_db, "DELETE FROM patients WHERE id = ?;", -1, &stmt, NULL) != SQLITE_OK) {
        set_err(err_buf, err_size, "Could not prepare patient delete query.");
        return 0;
    }
    sqlite3_bind_int(stmt, 1, id);
    int rc = sqlite3_step(stmt);
    sqlite3_finalize(stmt);
    if (rc != SQLITE_DONE) {
        set_err(err_buf, err_size, "Could not delete patient record.");
        return 0;
    }
    if (sqlite3_changes(g_db) == 0) {
        set_err(err_buf, err_size, "Patient record was not found.");
        return 0;
    }
    return 1;
}

/* ============================================================================
 * Doctors CRUD
 * ========================================================================== */

int db_list_doctors_json(StringBuilder *out, char *err_buf, size_t err_size) {
    sqlite3_stmt *stmt = NULL;
    const char *sql =
        "SELECT id, doctor_code, name, specialization, phone, department, availability, created_at "
        "FROM doctors ORDER BY id DESC;";

    if (sqlite3_prepare_v2(g_db, sql, -1, &stmt, NULL) != SQLITE_OK) {
        set_err(err_buf, err_size, "Could not load doctor records.");
        return 0;
    }

    sb_append(out, "[");
    int first = 1;
    while (sqlite3_step(stmt) == SQLITE_ROW) {
        if (!first) sb_append(out, ",");
        first = 0;

        const char *avail = safe_col_text(stmt, 6);
        if (avail[0] == '\0') avail = "Available";

        sb_appendf(out, "{\"id\":%d,", sqlite3_column_int(stmt, 0));
        sb_append(out, "\"doctorId\":");
        sb_append_json_str(out, safe_col_text(stmt, 1));
        sb_append(out, ",\"name\":");
        sb_append_json_str(out, safe_col_text(stmt, 2));
        sb_append(out, ",\"specialization\":");
        sb_append_json_str(out, safe_col_text(stmt, 3));
        sb_append(out, ",\"phone\":");
        sb_append_json_str(out, safe_col_text(stmt, 4));
        sb_append(out, ",\"department\":");
        sb_append_json_str(out, safe_col_text(stmt, 5));
        sb_append(out, ",\"availability\":");
        sb_append_json_str(out, avail);
        sb_append(out, ",\"createdAt\":");
        sb_append_json_str(out, safe_col_text(stmt, 7));
        sb_append(out, "}");
    }
    sb_append(out, "]");
    sqlite3_finalize(stmt);
    return 1;
}

int db_add_doctor(const char *doctor_code, const char *name, const char *specialization,
                  const char *phone, const char *department, const char *availability,
                  int *out_id, char *err_buf, size_t err_size) {
    const char *avail = (availability && strcmp(availability, "Not Available") == 0)
        ? "Not Available" : "Available";

    sqlite3_stmt *stmt = NULL;
    const char *sql =
        "INSERT INTO doctors (doctor_code, name, specialization, phone, department, availability) "
        "VALUES (?, ?, ?, ?, ?, ?);";

    if (sqlite3_prepare_v2(g_db, sql, -1, &stmt, NULL) != SQLITE_OK) {
        set_err(err_buf, err_size, "Could not prepare doctor insert query.");
        return 0;
    }

    sqlite3_bind_text(stmt, 1, doctor_code, -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 2, name, -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 3, specialization, -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 4, phone, -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 5, department, -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 6, avail, -1, SQLITE_TRANSIENT);

    int rc = sqlite3_step(stmt);
    sqlite3_finalize(stmt);
    if (rc == SQLITE_CONSTRAINT) {
        set_err(err_buf, err_size, "A doctor with this Doctor ID already exists. Please use a unique Doctor ID.");
        return 0;
    }
    if (rc != SQLITE_DONE) {
        set_err(err_buf, err_size, "Could not save doctor record.");
        return 0;
    }
    if (out_id) *out_id = (int)sqlite3_last_insert_rowid(g_db);
    return 1;
}

int db_update_doctor(int id, const char *doctor_code, const char *name, const char *specialization,
                     const char *phone, const char *department, const char *availability,
                     char *err_buf, size_t err_size) {
    const char *avail = (availability && strcmp(availability, "Not Available") == 0)
        ? "Not Available" : "Available";

    sqlite3_stmt *stmt = NULL;
    const char *sql =
        "UPDATE doctors SET doctor_code = ?, name = ?, specialization = ?, "
        "phone = ?, department = ?, availability = ? WHERE id = ?;";

    if (sqlite3_prepare_v2(g_db, sql, -1, &stmt, NULL) != SQLITE_OK) {
        set_err(err_buf, err_size, "Could not prepare doctor update query.");
        return 0;
    }

    sqlite3_bind_text(stmt, 1, doctor_code, -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 2, name, -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 3, specialization, -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 4, phone, -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 5, department, -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 6, avail, -1, SQLITE_TRANSIENT);
    sqlite3_bind_int(stmt, 7, id);

    int rc = sqlite3_step(stmt);
    sqlite3_finalize(stmt);
    if (rc == SQLITE_CONSTRAINT) {
        set_err(err_buf, err_size, "Another doctor already uses this Doctor ID. Please choose a different ID.");
        return 0;
    }
    if (rc != SQLITE_DONE) {
        set_err(err_buf, err_size, "Could not update doctor record.");
        return 0;
    }
    if (sqlite3_changes(g_db) == 0) {
        set_err(err_buf, err_size, "Doctor record was not found.");
        return 0;
    }
    return 1;
}

int db_is_doctor_available(const char *doctor_name, int *out_available) {
    if (out_available) *out_available = 1;
    sqlite3_stmt *stmt = NULL;
    const char *sql = "SELECT availability FROM doctors WHERE lower(trim(name)) = lower(trim(?)) LIMIT 1;";
    if (sqlite3_prepare_v2(g_db, sql, -1, &stmt, NULL) != SQLITE_OK) {
        return 0;
    }
    sqlite3_bind_text(stmt, 1, doctor_name, -1, SQLITE_TRANSIENT);
    if (sqlite3_step(stmt) == SQLITE_ROW) {
        const char *avail = safe_col_text(stmt, 0);
        if (strcmp(avail, "Not Available") == 0 && out_available) {
            *out_available = 0;
        }
    }
    sqlite3_finalize(stmt);
    return 1;
}

int db_delete_doctor(int id, char *err_buf, size_t err_size) {
    sqlite3_stmt *stmt = NULL;
    if (sqlite3_prepare_v2(g_db, "DELETE FROM doctors WHERE id = ?;", -1, &stmt, NULL) != SQLITE_OK) {
        set_err(err_buf, err_size, "Could not prepare doctor delete query.");
        return 0;
    }
    sqlite3_bind_int(stmt, 1, id);
    int rc = sqlite3_step(stmt);
    sqlite3_finalize(stmt);
    if (rc != SQLITE_DONE) {
        set_err(err_buf, err_size, "Could not delete doctor record.");
        return 0;
    }
    if (sqlite3_changes(g_db) == 0) {
        set_err(err_buf, err_size, "Doctor record was not found.");
        return 0;
    }
    return 1;
}

/* ============================================================================
 * Appointments CRUD
 * ========================================================================== */

int db_list_appointments_json(StringBuilder *out, char *err_buf, size_t err_size) {
    sqlite3_stmt *stmt = NULL;
    const char *sql =
        "SELECT id, patient_name, doctor_name, appointment_date, appointment_time, status, created_at "
        "FROM appointments ORDER BY appointment_date DESC, appointment_time DESC, id DESC;";

    if (sqlite3_prepare_v2(g_db, sql, -1, &stmt, NULL) != SQLITE_OK) {
        set_err(err_buf, err_size, "Could not load appointments.");
        return 0;
    }

    sb_append(out, "[");
    int first = 1;
    while (sqlite3_step(stmt) == SQLITE_ROW) {
        if (!first) sb_append(out, ",");
        first = 0;

        sb_appendf(out, "{\"id\":%d,", sqlite3_column_int(stmt, 0));
        sb_append(out, "\"patientName\":");
        sb_append_json_str(out, safe_col_text(stmt, 1));
        sb_append(out, ",\"doctorName\":");
        sb_append_json_str(out, safe_col_text(stmt, 2));
        sb_append(out, ",\"date\":");
        sb_append_json_str(out, safe_col_text(stmt, 3));
        sb_append(out, ",\"time\":");
        sb_append_json_str(out, safe_col_text(stmt, 4));
        sb_append(out, ",\"status\":");
        sb_append_json_str(out, safe_col_text(stmt, 5));
        sb_append(out, ",\"createdAt\":");
        sb_append_json_str(out, safe_col_text(stmt, 6));
        sb_append(out, "}");
    }
    sb_append(out, "]");
    sqlite3_finalize(stmt);
    return 1;
}

int db_add_appointment(const char *patient_name, const char *doctor_name,
                       const char *date_str, const char *time_str, const char *status,
                       int *out_id, char *err_buf, size_t err_size) {
    sqlite3_stmt *stmt = NULL;
    const char *sql =
        "INSERT INTO appointments (patient_name, doctor_name, appointment_date, appointment_time, status) "
        "VALUES (?, ?, ?, ?, ?);";

    if (sqlite3_prepare_v2(g_db, sql, -1, &stmt, NULL) != SQLITE_OK) {
        set_err(err_buf, err_size, "Could not prepare appointment query.");
        return 0;
    }

    sqlite3_bind_text(stmt, 1, patient_name, -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 2, doctor_name, -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 3, date_str, -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 4, time_str, -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 5, status, -1, SQLITE_TRANSIENT);

    int rc = sqlite3_step(stmt);
    sqlite3_finalize(stmt);
    if (rc != SQLITE_DONE) {
        set_err(err_buf, err_size, "Could not book appointment.");
        return 0;
    }
    if (out_id) *out_id = (int)sqlite3_last_insert_rowid(g_db);
    return 1;
}

int db_update_appointment(int id, const char *patient_name, const char *doctor_name,
                          const char *date_str, const char *time_str, const char *status,
                          char *err_buf, size_t err_size) {
    sqlite3_stmt *stmt = NULL;
    const char *sql =
        "UPDATE appointments SET patient_name = ?, doctor_name = ?, "
        "appointment_date = ?, appointment_time = ?, status = ? WHERE id = ?;";

    if (sqlite3_prepare_v2(g_db, sql, -1, &stmt, NULL) != SQLITE_OK) {
        set_err(err_buf, err_size, "Could not prepare appointment update query.");
        return 0;
    }

    sqlite3_bind_text(stmt, 1, patient_name, -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 2, doctor_name, -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 3, date_str, -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 4, time_str, -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 5, status, -1, SQLITE_TRANSIENT);
    sqlite3_bind_int(stmt, 6, id);

    int rc = sqlite3_step(stmt);
    sqlite3_finalize(stmt);
    if (rc != SQLITE_DONE) {
        set_err(err_buf, err_size, "Could not update appointment.");
        return 0;
    }
    if (sqlite3_changes(g_db) == 0) {
        set_err(err_buf, err_size, "Appointment was not found.");
        return 0;
    }
    return 1;
}

int db_delete_appointment(int id, char *err_buf, size_t err_size) {
    sqlite3_stmt *stmt = NULL;
    if (sqlite3_prepare_v2(g_db, "DELETE FROM appointments WHERE id = ?;", -1, &stmt, NULL) != SQLITE_OK) {
        set_err(err_buf, err_size, "Could not prepare appointment delete query.");
        return 0;
    }
    sqlite3_bind_int(stmt, 1, id);
    int rc = sqlite3_step(stmt);
    sqlite3_finalize(stmt);
    if (rc != SQLITE_DONE) {
        set_err(err_buf, err_size, "Could not delete appointment.");
        return 0;
    }
    if (sqlite3_changes(g_db) == 0) {
        set_err(err_buf, err_size, "Appointment was not found.");
        return 0;
    }
    return 1;
}

/* ============================================================================
 * Billing CRUD
 * ========================================================================== */

int db_list_bills_json(StringBuilder *out, char *err_buf, size_t err_size) {
    sqlite3_stmt *stmt = NULL;
    const char *sql =
        "SELECT id, patient_name, consultation_fee, medicine_charges, "
        "treatment_charges, total_amount, created_at "
        "FROM bills ORDER BY id DESC;";

    if (sqlite3_prepare_v2(g_db, sql, -1, &stmt, NULL) != SQLITE_OK) {
        set_err(err_buf, err_size, "Could not load billing records.");
        return 0;
    }

    sb_append(out, "[");
    int first = 1;
    while (sqlite3_step(stmt) == SQLITE_ROW) {
        if (!first) sb_append(out, ",");
        first = 0;

        sb_appendf(out, "{\"id\":%d,", sqlite3_column_int(stmt, 0));
        sb_append(out, "\"patientName\":");
        sb_append_json_str(out, safe_col_text(stmt, 1));
        sb_appendf(out,
                   ",\"consultationFee\":%.2f,\"medicineCharges\":%.2f,"
                   "\"treatmentCharges\":%.2f,\"totalAmount\":%.2f,",
                   sqlite3_column_double(stmt, 2),
                   sqlite3_column_double(stmt, 3),
                   sqlite3_column_double(stmt, 4),
                   sqlite3_column_double(stmt, 5));
        sb_append(out, "\"createdAt\":");
        sb_append_json_str(out, safe_col_text(stmt, 6));
        sb_append(out, "}");
    }
    sb_append(out, "]");
    sqlite3_finalize(stmt);
    return 1;
}

int db_add_bill(const char *patient_name, double consultation_fee,
                double medicine_charges, double treatment_charges,
                int *out_id, double *out_total, char *err_buf, size_t err_size) {
    double total = consultation_fee + medicine_charges + treatment_charges;

    sqlite3_stmt *stmt = NULL;
    const char *sql =
        "INSERT INTO bills (patient_name, consultation_fee, medicine_charges, treatment_charges, total_amount) "
        "VALUES (?, ?, ?, ?, ?);";

    if (sqlite3_prepare_v2(g_db, sql, -1, &stmt, NULL) != SQLITE_OK) {
        set_err(err_buf, err_size, "Could not prepare billing query.");
        return 0;
    }

    sqlite3_bind_text(stmt, 1, patient_name, -1, SQLITE_TRANSIENT);
    sqlite3_bind_double(stmt, 2, consultation_fee);
    sqlite3_bind_double(stmt, 3, medicine_charges);
    sqlite3_bind_double(stmt, 4, treatment_charges);
    sqlite3_bind_double(stmt, 5, total);

    int rc = sqlite3_step(stmt);
    sqlite3_finalize(stmt);
    if (rc != SQLITE_DONE) {
        set_err(err_buf, err_size, "Could not save bill.");
        return 0;
    }
    if (out_id) *out_id = (int)sqlite3_last_insert_rowid(g_db);
    if (out_total) *out_total = total;
    return 1;
}

int db_delete_bill(int id, char *err_buf, size_t err_size) {
    sqlite3_stmt *stmt = NULL;
    if (sqlite3_prepare_v2(g_db, "DELETE FROM bills WHERE id = ?;", -1, &stmt, NULL) != SQLITE_OK) {
        set_err(err_buf, err_size, "Could not prepare bill delete query.");
        return 0;
    }
    sqlite3_bind_int(stmt, 1, id);
    int rc = sqlite3_step(stmt);
    sqlite3_finalize(stmt);
    if (rc != SQLITE_DONE) {
        set_err(err_buf, err_size, "Could not delete bill.");
        return 0;
    }
    if (sqlite3_changes(g_db) == 0) {
        set_err(err_buf, err_size, "Bill record was not found.");
        return 0;
    }
    return 1;
}

/* ============================================================================
 * Individual Login & Patient Registration
 * ========================================================================== */

int db_login_user(const char *username, const char *password, const char *expected_role,
                  StringBuilder *out, int *out_status_code, char *err_buf, size_t err_size) {
    sqlite3_stmt *stmt = NULL;
    const char *sql =
        "SELECT id, username, password, role, full_name, COALESCE(patient_id, 0) "
        "FROM users WHERE lower(username) = lower(?);";

    if (sqlite3_prepare_v2(g_db, sql, -1, &stmt, NULL) != SQLITE_OK) {
        if (out_status_code) *out_status_code = 500;
        set_err(err_buf, err_size, "Could not check login credentials.");
        return 0;
    }

    sqlite3_bind_text(stmt, 1, username, -1, SQLITE_TRANSIENT);
    int step = sqlite3_step(stmt);
    if (step != SQLITE_ROW) {
        sqlite3_finalize(stmt);
        if (out_status_code) *out_status_code = 401;
        set_err(err_buf, err_size, "Invalid username or password.");
        return 0;
    }

    int user_id = sqlite3_column_int(stmt, 0);
    char db_user[128], db_pass[128], db_role[32], db_name[128];
    snprintf(db_user, sizeof(db_user), "%s", safe_col_text(stmt, 1));
    snprintf(db_pass, sizeof(db_pass), "%s", safe_col_text(stmt, 2));
    snprintf(db_role, sizeof(db_role), "%s", safe_col_text(stmt, 3));
    snprintf(db_name, sizeof(db_name), "%s", safe_col_text(stmt, 4));
    int patient_id = sqlite3_column_int(stmt, 5);
    sqlite3_finalize(stmt);

    if (strcmp(db_pass, password) != 0) {
        if (out_status_code) *out_status_code = 401;
        set_err(err_buf, err_size, "Invalid username or password.");
        return 0;
    }

    if (expected_role && expected_role[0] != '\0' && strcmp(db_role, expected_role) != 0) {
        if (out_status_code) *out_status_code = 403;
        if (strcmp(db_role, "patient") == 0) {
            set_err(err_buf, err_size, "This is a Patient account. Please use Patient Login.");
        } else {
            set_err(err_buf, err_size, "This is a Hospital Management account. Please use Hospital Login.");
        }
        return 0;
    }

    sb_appendf(out, "{\"userId\":%d,\"username\":", user_id);
    sb_append_json_str(out, db_user);
    sb_append(out, ",\"role\":");
    sb_append_json_str(out, db_role);
    sb_append(out, ",\"fullName\":");
    sb_append_json_str(out, db_name);
    sb_appendf(out, ",\"patientId\":%d}", patient_id);
    return 1;
}

int db_register_patient_user(const char *username, const char *password,
                             const char *name, int age, const char *gender,
                             const char *phone, const char *address, const char *blood_group,
                             StringBuilder *out, int *out_status_code,
                             char *err_buf, size_t err_size) {
    /* Check if username is already taken */
    sqlite3_stmt *chk = NULL;
    if (sqlite3_prepare_v2(g_db, "SELECT id FROM users WHERE lower(username) = lower(?);", -1, &chk, NULL) != SQLITE_OK) {
        if (out_status_code) *out_status_code = 500;
        set_err(err_buf, err_size, "Could not validate username.");
        return 0;
    }
    sqlite3_bind_text(chk, 1, username, -1, SQLITE_TRANSIENT);
    int exists = (sqlite3_step(chk) == SQLITE_ROW);
    sqlite3_finalize(chk);

    if (exists) {
        if (out_status_code) *out_status_code = 400;
        set_err(err_buf, err_size, "This username is already taken. Please choose another username.");
        return 0;
    }

    if (!exec_sql("BEGIN TRANSACTION;")) {
        if (out_status_code) *out_status_code = 500;
        set_err(err_buf, err_size, "Could not start registration.");
        return 0;
    }

    int patient_id = 0;
    if (!db_add_patient(name, age, gender, phone, address, blood_group, &patient_id, err_buf, err_size)) {
        exec_sql("ROLLBACK;");
        if (out_status_code) *out_status_code = 500;
        return 0;
    }

    sqlite3_stmt *ustmt = NULL;
    const char *usql =
        "INSERT INTO users (username, password, role, full_name, patient_id) "
        "VALUES (?, ?, 'patient', ?, ?);";
    if (sqlite3_prepare_v2(g_db, usql, -1, &ustmt, NULL) != SQLITE_OK) {
        exec_sql("ROLLBACK;");
        if (out_status_code) *out_status_code = 500;
        set_err(err_buf, err_size, "Could not create patient login account.");
        return 0;
    }

    sqlite3_bind_text(ustmt, 1, username, -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(ustmt, 2, password, -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(ustmt, 3, name, -1, SQLITE_TRANSIENT);
    sqlite3_bind_int(ustmt, 4, patient_id);

    int rc = sqlite3_step(ustmt);
    sqlite3_finalize(ustmt);
    if (rc != SQLITE_DONE) {
        exec_sql("ROLLBACK;");
        if (out_status_code) *out_status_code = 400;
        set_err(err_buf, err_size, "Could not save patient login account.");
        return 0;
    }

    int user_id = (int)sqlite3_last_insert_rowid(g_db);
    if (!exec_sql("COMMIT;")) {
        exec_sql("ROLLBACK;");
        if (out_status_code) *out_status_code = 500;
        set_err(err_buf, err_size, "Could not finish registration.");
        return 0;
    }

    sb_appendf(out, "{\"userId\":%d,\"username\":", user_id);
    sb_append_json_str(out, username);
    sb_append(out, ",\"role\":\"patient\",\"fullName\":");
    sb_append_json_str(out, name);
    sb_appendf(out, ",\"patientId\":%d}", patient_id);
    return 1;
}

int db_create_default_login_for_patient(int patient_id, const char *name,
                                         char *out_username, size_t usize) {
    if (!out_username || usize < 16) return 0;

    char base[48];
    size_t j = 0;
    for (size_t i = 0; name && name[i] && !isspace((unsigned char)name[i]) && j + 1 < sizeof(base); i++) {
        if (isalnum((unsigned char)name[i])) {
            base[j++] = (char)tolower((unsigned char)name[i]);
        }
    }
    base[j] = '\0';
    if (base[0] == '\0') {
        snprintf(base, sizeof(base), "patient");
    }

    char candidate[64];
    snprintf(candidate, sizeof(candidate), "%s", base);

    /* If username exists, append patient_id to guarantee uniqueness */
    sqlite3_stmt *chk = NULL;
    if (sqlite3_prepare_v2(g_db, "SELECT 1 FROM users WHERE lower(username) = lower(?);", -1, &chk, NULL) == SQLITE_OK) {
        sqlite3_bind_text(chk, 1, candidate, -1, SQLITE_TRANSIENT);
        if (sqlite3_step(chk) == SQLITE_ROW) {
            snprintf(candidate, sizeof(candidate), "%s%d", base, patient_id);
        }
        sqlite3_finalize(chk);
    }

    sqlite3_stmt *stmt = NULL;
    const char *sql =
        "INSERT OR IGNORE INTO users (username, password, role, full_name, patient_id) "
        "VALUES (?, 'patient123', 'patient', ?, ?);";
    if (sqlite3_prepare_v2(g_db, sql, -1, &stmt, NULL) != SQLITE_OK) {
        return 0;
    }
    sqlite3_bind_text(stmt, 1, candidate, -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 2, name, -1, SQLITE_TRANSIENT);
    sqlite3_bind_int(stmt, 3, patient_id);
    int rc = sqlite3_step(stmt);
    sqlite3_finalize(stmt);

    if (rc == SQLITE_DONE) {
        snprintf(out_username, usize, "%s", candidate);
        return 1;
    }
    return 0;
}
