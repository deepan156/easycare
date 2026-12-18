# EasyCare Hospital Management Web Application

A simple, beginner-friendly Hospital Management Web Application designed for 1st-year college students. It demonstrates how a web frontend (**HTML, CSS, JavaScript**) communicates with a backend written in **C** and saves all records permanently in **SQLite**.

## Project Structure

```
d:\HOSPITAL\
├── backend\
│   ├── main.c          # Entry point: initializes SQLite & starts the C HTTP server
│   ├── db.h / db.c     # SQLite schema, sample seed data, and CRUD queries
│   └── http.h / http.c # HTTP request parser, static file server, and JSON REST API
├── frontend\
│   ├── index.html      # Single-page UI with sidebar and 6 sections
│   ├── style.css       # Clean white, light-blue, and teal responsive styles
│   └── app.js          # Connects forms & tables to the C backend with fetch()
├── build.bat           # Compiles hospital_server.exe using GCC (MSYS2 UCRT64)
├── run.bat             # Starts the server on http://localhost:8080
└── hospital.db         # Created automatically on first run with sample records
```

## How to Run

1. Double-click `run.bat` (or run `.\hospital_server.exe` in a terminal from `d:\HOSPITAL`).
2. Open your web browser and visit: **http://localhost:8080**
3. To recompile after editing any `.c` file, run `build.bat`.

## Features Included

- **Dashboard**: Shows Total Patients, Total Doctors, Today's Appointments, Total Bills, and recent appointments.
- **Patient Management**: Add, view, edit, and delete patients (Name, Age, Gender, Phone, Address, Blood Group).
- **Doctor Management**: Add, view, edit, and delete doctors (Doctor Name, Doctor ID, Specialization, Phone, Department).
- **Appointment Management**: Book appointments linking patients and doctors, view appointments, update status (`Scheduled`, `Completed`, `Cancelled`), or delete.
- **Billing Management**: Select a patient, enter Consultation Fee, Medicine Charges, and Treatment Charges, see the **Total Amount** calculated automatically, and save bills to SQLite.
- **About**: Explains hospital workflows and the 3-layer architecture (Frontend -> C Backend -> SQLite) for beginners.
