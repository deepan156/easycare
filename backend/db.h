#ifndef DB_H
#define DB_H

#include <stddef.h>
#include <sqlite3.h>

/* Dynamic string builder so JSON responses can grow safely without fixed limits. */
typedef struct {
    char *data;
    size_t len;
    size_t cap;
} StringBuilder;

void sb_init(StringBuilder *sb);
void sb_free(StringBuilder *sb);
int sb_append(StringBuilder *sb, const char *str);
int sb_appendf(StringBuilder *sb, const char *fmt, ...);
int sb_append_json_str(StringBuilder *sb, const char *str);

/* Database lifecycle */
int db_open(const char *db_path);
void db_close(void);
int db_init_schema_and_seed(void);

/* Dashboard statistics */
int db_get_dashboard_json(StringBuilder *out, const char *today_date, char *err_buf, size_t err_size);

/* Patient operations */
int db_list_patients_json(StringBuilder *out, char *err_buf, size_t err_size);
int db_add_patient(const char *name, int age, const char *gender, const char *phone,
                   const char *address, const char *blood_group, int *out_id,
                   char *err_buf, size_t err_size);
int db_update_patient(int id, const char *name, int age, const char *gender, const char *phone,
                      const char *address, const char *blood_group,
                      char *err_buf, size_t err_size);
int db_delete_patient(int id, char *err_buf, size_t err_size);

/* Doctor operations */
int db_list_doctors_json(StringBuilder *out, char *err_buf, size_t err_size);
int db_add_doctor(const char *doctor_code, const char *name, const char *specialization,
                  const char *phone, const char *department, const char *availability,
                  int *out_id, char *err_buf, size_t err_size);
int db_update_doctor(int id, const char *doctor_code, const char *name, const char *specialization,
                     const char *phone, const char *department, const char *availability,
                     char *err_buf, size_t err_size);
int db_delete_doctor(int id, char *err_buf, size_t err_size);
int db_is_doctor_available(const char *doctor_name, int *out_available);

/* Appointment operations */
int db_list_appointments_json(StringBuilder *out, char *err_buf, size_t err_size);
int db_add_appointment(const char *patient_name, const char *doctor_name,
                       const char *date_str, const char *time_str, const char *status,
                       int *out_id, char *err_buf, size_t err_size);
int db_update_appointment(int id, const char *patient_name, const char *doctor_name,
                          const char *date_str, const char *time_str, const char *status,
                          char *err_buf, size_t err_size);
int db_delete_appointment(int id, char *err_buf, size_t err_size);

/* Billing operations */
int db_list_bills_json(StringBuilder *out, char *err_buf, size_t err_size);
int db_add_bill(const char *patient_name, double consultation_fee,
                double medicine_charges, double treatment_charges,
                int *out_id, double *out_total, char *err_buf, size_t err_size);
int db_delete_bill(int id, char *err_buf, size_t err_size);

/* Individual login & registration */
int db_login_user(const char *username, const char *password, const char *expected_role,
                  StringBuilder *out, int *out_status_code, char *err_buf, size_t err_size);
int db_register_patient_user(const char *username, const char *password,
                             const char *name, int age, const char *gender,
                             const char *phone, const char *address, const char *blood_group,
                             StringBuilder *out, int *out_status_code,
                             char *err_buf, size_t err_size);
int db_create_default_login_for_patient(int patient_id, const char *name,
                                         char *out_username, size_t usize);

#endif /* DB_H */
