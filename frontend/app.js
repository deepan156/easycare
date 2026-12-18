// ============================================================================
// EasyCare Hospital Management System - Frontend JavaScript
// Connects HTML forms & tables to the C HTTP backend and SQLite database.
// ============================================================================

const state = {
  currentUser: null,
  patients: [],
  doctors: [],
  appointments: [],
  bills: [],
  selectedPatientId: null,
  selectedDoctorId: null,
  patientSearch: "",
  patientFilter: "all",
  doctorSearch: "",
  apptSearch: "",
  apptFilter: "all",
  billSearch: "",
  portalApptFilter: "all",
  portalApptSearch: "",
  portalBillSearch: "",
  portalDoctorSearch: ""
};

let alertTimer = null;

// Return today's date in YYYY-MM-DD (local time)
function getTodayDate() {
  const now = new Date();
  const y = now.getFullYear();
  const m = String(now.getMonth() + 1).padStart(2, "0");
  const d = String(now.getDate()).padStart(2, "0");
  return `${y}-${m}-${d}`;
}

// Escape special characters so user text renders safely inside HTML tables
function escapeHtml(value) {
  return String(value ?? "")
    .replace(/&/g, "&amp;")
    .replace(/</g, "&lt;")
    .replace(/>/g, "&gt;")
    .replace(/"/g, "&quot;")
    .replace(/'/g, "&#39;");
}

// Show a floating toast notification that auto-hides after 4.5 seconds
function showAlert(message, type = "info") {
  const box = document.getElementById("alertBox");
  const msg = document.getElementById("alertMessage");
  box.className = `alert-box ${type}`;
  msg.textContent = message;
  if (alertTimer) clearTimeout(alertTimer);
  alertTimer = setTimeout(() => {
    hideAlert();
  }, 4500);
}

function hideAlert() {
  if (alertTimer) {
    clearTimeout(alertTimer);
    alertTimer = null;
  }
  document.getElementById("alertBox").className = "alert-box hidden";
}

// Interactive custom confirmation modal replacing native window.confirm()
function askConfirm(message, title = "Confirm Action", okText = "Yes, Delete") {
  return new Promise((resolve) => {
    const modal = document.getElementById("confirmModal");
    const titleEl = document.getElementById("confirmModalTitle");
    const msgEl = document.getElementById("confirmModalMessage");
    const btnOk = document.getElementById("btnConfirmOk");
    const btnCancel = document.getElementById("btnConfirmCancel");

    titleEl.textContent = title;
    msgEl.textContent = message;
    btnOk.textContent = okText;
    modal.classList.remove("hidden");

    const cleanup = (result) => {
      modal.classList.add("hidden");
      btnOk.removeEventListener("click", onOk);
      btnCancel.removeEventListener("click", onCancel);
      modal.removeEventListener("click", onBackdrop);
      resolve(result);
    };
    const onOk = () => cleanup(true);
    const onCancel = () => cleanup(false);
    const onBackdrop = (e) => {
      if (e.target.id === "confirmModal") cleanup(false);
    };

    btnOk.addEventListener("click", onOk);
    btnCancel.addEventListener("click", onCancel);
    modal.addEventListener("click", onBackdrop);
  });
}

function setServerConnected(isConnected) {
  const pill = document.getElementById("serverStatus");
  if (isConnected) {
    pill.textContent = "Connected";
    pill.classList.remove("offline");
  } else {
    pill.textContent = "Disconnected";
    pill.classList.add("offline");
  }
}

const IS_STATIC_HOST = !["localhost", "127.0.0.1", ""].includes(window.location.hostname);
const CLOUD_DB_KEY = "easycare_cloud_db_v1";

function getOffsetDate(days) {
  const dt = new Date();
  dt.setDate(dt.getDate() + days);
  const y = dt.getFullYear();
  const m = String(dt.getMonth() + 1).padStart(2, "0");
  const d = String(dt.getDate()).padStart(2, "0");
  return `${y}-${m}-${d}`;
}

function getCloudDb() {
  const raw = localStorage.getItem(CLOUD_DB_KEY);
  if (raw) {
    try {
      const parsed = JSON.parse(raw);
      if (parsed && Array.isArray(parsed.patients) && Array.isArray(parsed.doctors)) {
        return parsed;
      }
    } catch (_) {
      // Re-seed below if corrupted
    }
  }

  const today = getTodayDate();
  const tomorrow = getOffsetDate(1);
  const initial = {
    nextIds: { patients: 5, doctors: 4, appointments: 4, bills: 3, users: 7 },
    patients: [
      { id: 1, name: "Aarav Sharma", age: 21, gender: "Male", phone: "9876543210", address: "14 College Road, Green Park", bloodGroup: "O+", createdAt: today },
      { id: 2, name: "Priya Nair", age: 19, gender: "Female", phone: "9876501234", address: "22 Lakeview Hostel, Block B", bloodGroup: "A+", createdAt: today },
      { id: 3, name: "Rohan Verma", age: 45, gender: "Male", phone: "9811223344", address: "78 Sunrise Apartments, Sector 5", bloodGroup: "B+", createdAt: today },
      { id: 4, name: "Maya Patel", age: 34, gender: "Female", phone: "9822334455", address: "9 Garden Street, East Wing", bloodGroup: "AB+", createdAt: today }
    ],
    doctors: [
      { id: 1, doctorId: "DOC-101", name: "Dr. Ananya Rao", specialization: "General Physician", phone: "9900112233", department: "General Medicine", availability: "Available", createdAt: today },
      { id: 2, doctorId: "DOC-102", name: "Dr. Vikram Mehta", specialization: "Cardiologist", phone: "9900223344", department: "Cardiology", availability: "Available", createdAt: today },
      { id: 3, doctorId: "DOC-103", name: "Dr. Neha Kulkarni", specialization: "Pediatrician", phone: "9900334455", department: "Pediatrics", availability: "Available", createdAt: today }
    ],
    appointments: [
      { id: 1, patientName: "Aarav Sharma", doctorName: "Dr. Ananya Rao", date: today, time: "10:30", status: "Scheduled", createdAt: today },
      { id: 2, patientName: "Priya Nair", doctorName: "Dr. Vikram Mehta", date: today, time: "14:00", status: "Completed", createdAt: today },
      { id: 3, patientName: "Rohan Verma", doctorName: "Dr. Neha Kulkarni", date: tomorrow, time: "11:15", status: "Scheduled", createdAt: today }
    ],
    bills: [
      { id: 1, patientName: "Priya Nair", consultationFee: 500, medicineCharges: 320, treatmentCharges: 250, totalAmount: 1070, createdAt: today },
      { id: 2, patientName: "Aarav Sharma", consultationFee: 400, medicineCharges: 180, treatmentCharges: 0, totalAmount: 580, createdAt: today }
    ],
    users: [
      { id: 1, username: "admin", password: "admin123", role: "hospital", fullName: "Hospital Admin", patientId: 0 },
      { id: 2, username: "doctor", password: "doctor123", role: "hospital", fullName: "Dr. Ananya Rao", patientId: 0 },
      { id: 3, username: "aarav", password: "patient123", role: "patient", fullName: "Aarav Sharma", patientId: 1 },
      { id: 4, username: "priya", password: "patient123", role: "patient", fullName: "Priya Nair", patientId: 2 },
      { id: 5, username: "rohan", password: "patient123", role: "patient", fullName: "Rohan Verma", patientId: 3 },
      { id: 6, username: "maya", password: "patient123", role: "patient", fullName: "Maya Patel", patientId: 4 }
    ]
  };
  localStorage.setItem(CLOUD_DB_KEY, JSON.stringify(initial));
  return initial;
}

function saveCloudDb(db) {
  localStorage.setItem(CLOUD_DB_KEY, JSON.stringify(db));
}

async function localApiRequest(url, options = {}) {
  const parsedUrl = new URL(url, window.location.origin);
  const path = parsedUrl.pathname;
  const method = (options.method || "GET").toUpperCase();
  const body = options.body ? JSON.parse(options.body) : {};
  const db = getCloudDb();

  setServerConnected(true);

  if (method === "POST" && path === "/api/login") {
    const uname = (body.username || "").trim().toLowerCase();
    const pass = body.password || "";
    const expectedRole = body.role || "";
    const user = db.users.find((u) => u.username.toLowerCase() === uname);
    if (!user || user.password !== pass) {
      throw new Error("Invalid username or password.");
    }
    if (expectedRole && user.role !== expectedRole) {
      throw new Error(
        user.role === "patient"
          ? "This is a Patient account. Please use Patient Login."
          : "This is a Hospital Management account. Please use Hospital Login."
      );
    }
    return {
      userId: user.id,
      username: user.username,
      role: user.role,
      fullName: user.fullName,
      patientId: user.patientId || 0
    };
  }

  if (method === "POST" && path === "/api/register") {
    const username = (body.username || "").trim();
    const password = body.password || "";
    if (username.length < 3) throw new Error("Username must be at least 3 characters.");
    if (password.length < 4) throw new Error("Password must be at least 4 characters.");
    if (db.users.some((u) => u.username.toLowerCase() === username.toLowerCase())) {
      throw new Error("This username is already taken. Please choose another username.");
    }
    const pid = db.nextIds.patients++;
    const uid = db.nextIds.users++;
    const newPatient = {
      id: pid,
      name: (body.name || "").trim(),
      age: Number(body.age),
      gender: body.gender,
      phone: (body.phone || "").trim(),
      address: (body.address || "").trim(),
      bloodGroup: body.bloodGroup,
      createdAt: getTodayDate()
    };
    const newUser = {
      id: uid,
      username,
      password,
      role: "patient",
      fullName: newPatient.name,
      patientId: pid
    };
    db.patients.unshift(newPatient);
    db.users.push(newUser);
    saveCloudDb(db);
    return {
      userId: uid,
      username: newUser.username,
      role: "patient",
      fullName: newUser.fullName,
      patientId: pid
    };
  }

  if (method === "GET" && path === "/api/dashboard") {
    const today = parsedUrl.searchParams.get("date") || getTodayDate();
    const todayAppointments = db.appointments.filter((a) => a.date === today).length;
    const totalRevenue = db.bills.reduce((s, b) => s + (Number(b.totalAmount) || 0), 0);
    return {
      totalPatients: db.patients.length,
      totalDoctors: db.doctors.length,
      todayAppointments,
      totalBills: db.bills.length,
      totalRevenue
    };
  }

  // Patients
  if (method === "GET" && path === "/api/patients") {
    return [...db.patients].sort((a, b) => b.id - a.id);
  }
  if (method === "POST" && path === "/api/patients") {
    const pid = db.nextIds.patients++;
    const name = (body.name || "").trim();
    const patient = {
      id: pid,
      name,
      age: Number(body.age),
      gender: body.gender,
      phone: (body.phone || "").trim(),
      address: (body.address || "").trim(),
      bloodGroup: body.bloodGroup,
      createdAt: getTodayDate()
    };
    db.patients.unshift(patient);

    const base = (name.split(/\s+/)[0] || "patient").toLowerCase().replace(/[^a-z0-9]/g, "") || "patient";
    let genUser = base;
    if (db.users.some((u) => u.username.toLowerCase() === genUser)) {
      genUser = `${base}${pid}`;
    }
    db.users.push({
      id: db.nextIds.users++,
      username: genUser,
      password: "patient123",
      role: "patient",
      fullName: name,
      patientId: pid
    });
    saveCloudDb(db);
    return { id: pid, username: genUser, message: "Patient added successfully." };
  }
  if (method === "PUT" && path.startsWith("/api/patients/")) {
    const id = Number(path.split("/").pop());
    const idx = db.patients.findIndex((p) => p.id === id);
    if (idx === -1) throw new Error("Patient record was not found.");
    db.patients[idx] = {
      ...db.patients[idx],
      name: (body.name || "").trim(),
      age: Number(body.age),
      gender: body.gender,
      phone: (body.phone || "").trim(),
      address: (body.address || "").trim(),
      bloodGroup: body.bloodGroup
    };
    saveCloudDb(db);
    return { message: "Patient updated successfully." };
  }
  if (method === "DELETE" && path.startsWith("/api/patients/")) {
    const id = Number(path.split("/").pop());
    const before = db.patients.length;
    db.patients = db.patients.filter((p) => p.id !== id);
    if (db.patients.length === before) throw new Error("Patient record was not found.");
    saveCloudDb(db);
    return { message: "Patient deleted successfully." };
  }

  // Doctors
  if (method === "GET" && path === "/api/doctors") {
    return [...db.doctors].sort((a, b) => b.id - a.id);
  }
  if (method === "POST" && path === "/api/doctors") {
    const code = (body.doctorId || "").trim();
    if (db.doctors.some((d) => d.doctorId === code)) {
      throw new Error("A doctor with this Doctor ID already exists. Please use a unique Doctor ID.");
    }
    const did = db.nextIds.doctors++;
    db.doctors.unshift({
      id: did,
      doctorId: code,
      name: (body.name || "").trim(),
      specialization: (body.specialization || "").trim(),
      phone: (body.phone || "").trim(),
      department: (body.department || "").trim(),
      availability: body.availability === "Not Available" ? "Not Available" : "Available",
      createdAt: getTodayDate()
    });
    saveCloudDb(db);
    return { id: did, message: "Doctor added successfully." };
  }
  if (method === "PUT" && path.startsWith("/api/doctors/")) {
    const id = Number(path.split("/").pop());
    const idx = db.doctors.findIndex((d) => d.id === id);
    if (idx === -1) throw new Error("Doctor record was not found.");
    const code = (body.doctorId || "").trim();
    if (db.doctors.some((d) => d.doctorId === code && d.id !== id)) {
      throw new Error("Another doctor already uses this Doctor ID. Please choose a different ID.");
    }
    db.doctors[idx] = {
      ...db.doctors[idx],
      doctorId: code,
      name: (body.name || "").trim(),
      specialization: (body.specialization || "").trim(),
      phone: (body.phone || "").trim(),
      department: (body.department || "").trim(),
      availability: body.availability === "Not Available" ? "Not Available" : "Available"
    };
    saveCloudDb(db);
    return { message: "Doctor updated successfully." };
  }
  if (method === "DELETE" && path.startsWith("/api/doctors/")) {
    const id = Number(path.split("/").pop());
    const before = db.doctors.length;
    db.doctors = db.doctors.filter((d) => d.id !== id);
    if (db.doctors.length === before) throw new Error("Doctor record was not found.");
    saveCloudDb(db);
    return { message: "Doctor deleted successfully." };
  }

  // Appointments
  if (method === "GET" && path === "/api/appointments") {
    return [...db.appointments].sort((a, b) =>
      `${b.date} ${b.time}`.localeCompare(`${a.date} ${a.time}`) || b.id - a.id
    );
  }
  if (method === "POST" && path === "/api/appointments") {
    const docName = (body.doctorName || "").trim();
    const doc = db.doctors.find((d) => d.name.trim().toLowerCase() === docName.toLowerCase());
    if (doc && doc.availability === "Not Available") {
      throw new Error(`${docName} is currently not available. Please book another available doctor.`);
    }
    const aid = db.nextIds.appointments++;
    db.appointments.unshift({
      id: aid,
      patientName: (body.patientName || "").trim(),
      doctorName: docName,
      date: body.date,
      time: body.time,
      status: body.status || "Scheduled",
      createdAt: getTodayDate()
    });
    saveCloudDb(db);
    return { id: aid, message: "Appointment booked successfully." };
  }
  if (method === "PUT" && path.startsWith("/api/appointments/")) {
    const id = Number(path.split("/").pop());
    const idx = db.appointments.findIndex((a) => a.id === id);
    if (idx === -1) throw new Error("Appointment was not found.");
    db.appointments[idx] = {
      ...db.appointments[idx],
      patientName: (body.patientName || "").trim(),
      doctorName: (body.doctorName || "").trim(),
      date: body.date,
      time: body.time,
      status: body.status
    };
    saveCloudDb(db);
    return { message: "Appointment updated successfully." };
  }
  if (method === "DELETE" && path.startsWith("/api/appointments/")) {
    const id = Number(path.split("/").pop());
    const before = db.appointments.length;
    db.appointments = db.appointments.filter((a) => a.id !== id);
    if (db.appointments.length === before) throw new Error("Appointment was not found.");
    saveCloudDb(db);
    return { message: "Appointment deleted." };
  }

  // Bills
  if (method === "GET" && path === "/api/bills") {
    return [...db.bills].sort((a, b) => b.id - a.id);
  }
  if (method === "POST" && path === "/api/bills") {
    const c = Number(body.consultationFee) || 0;
    const m = Number(body.medicineCharges) || 0;
    const t = Number(body.treatmentCharges) || 0;
    const total = Number((c + m + t).toFixed(2));
    const bid = db.nextIds.bills++;
    db.bills.unshift({
      id: bid,
      patientName: (body.patientName || "").trim(),
      consultationFee: c,
      medicineCharges: m,
      treatmentCharges: t,
      totalAmount: total,
      createdAt: getTodayDate()
    });
    saveCloudDb(db);
    return { id: bid, totalAmount: total, message: "Bill saved successfully." };
  }
  if (method === "DELETE" && path.startsWith("/api/bills/")) {
    const id = Number(path.split("/").pop());
    const before = db.bills.length;
    db.bills = db.bills.filter((b) => b.id !== id);
    if (db.bills.length === before) throw new Error("Bill record was not found.");
    saveCloudDb(db);
    return { message: "Bill deleted." };
  }

  throw new Error("API endpoint not found.");
}

// Wrapper around fetch() to communicate with our C backend JSON API (or Vercel browser storage)
async function apiRequest(url, options = {}) {
  if (IS_STATIC_HOST) {
    return localApiRequest(url, options);
  }

  try {
    const response = await fetch(url, {
      headers: { "Content-Type": "application/json" },
      ...options
    });

    setServerConnected(true);
    const data = await response.json().catch(() => ({}));

    if (!response.ok) {
      throw new Error(data.error || "Something went wrong. Please check your inputs and try again.");
    }
    return data;
  } catch (err) {
    if (err.name === "TypeError") {
      setServerConnected(false);
      throw new Error("Could not connect to the C backend server. Make sure hospital_server.exe is running.");
    }
    throw err;
  }
}

// ============================================================================
// Authentication (Individual Patient & Hospital Management Login)
// ============================================================================

function showAuthAlert(message, type = "error") {
  const box = document.getElementById("authAlertBox");
  const msg = document.getElementById("authAlertMessage");
  box.className = `alert-box ${type}`;
  msg.textContent = message;
}

function hideAuthAlert() {
  document.getElementById("authAlertBox").className = "alert-box hidden";
}

function switchAuthTab(tabName) {
  hideAuthAlert();
  document.querySelectorAll(".auth-tab").forEach((tab) => {
    tab.classList.toggle("active", tab.dataset.authTab === tabName);
  });

  const loginForm = document.getElementById("loginForm");
  const regForm = document.getElementById("registerForm");

  if (tabName === "patient-register") {
    loginForm.classList.add("hidden");
    regForm.classList.remove("hidden");
    return;
  }

  regForm.classList.add("hidden");
  loginForm.classList.remove("hidden");

  if (tabName === "hospital-login") {
    document.getElementById("loginRole").value = "hospital";
    document.getElementById("loginSubtitle").textContent =
      "Sign in with your Hospital Staff or Doctor account to manage patients, doctors, appointments, and billing.";
    document.getElementById("btnLoginSubmit").textContent = "Login to Hospital Management";
  } else {
    document.getElementById("loginRole").value = "patient";
    document.getElementById("loginSubtitle").textContent =
      "Sign in with your individual patient account to view your appointments, book visits, and print bills.";
    document.getElementById("btnLoginSubmit").textContent = "Login as Patient";
  }
}

async function handleLoginSubmit(event) {
  event.preventDefault();
  hideAuthAlert();
  const username = document.getElementById("loginUsername").value.trim();
  const password = document.getElementById("loginPassword").value;
  const role = document.getElementById("loginRole").value;

  if (!username || !password) {
    showAuthAlert("Please enter both your username and password.", "error");
    return;
  }

  try {
    const user = await apiRequest("/api/login", {
      method: "POST",
      body: JSON.stringify({ username, password, role })
    });
    localStorage.setItem("easycare_user", JSON.stringify(user));
    document.getElementById("loginForm").reset();
    await enterAuthenticatedPortal(user);
  } catch (err) {
    showAuthAlert(err.message, "error");
  }
}

async function handleRegisterSubmit(event) {
  event.preventDefault();
  hideAuthAlert();

  const payload = {
    username: document.getElementById("regUsername").value.trim(),
    password: document.getElementById("regPassword").value,
    name: document.getElementById("regName").value.trim(),
    age: document.getElementById("regAge").value.trim(),
    gender: document.getElementById("regGender").value,
    phone: document.getElementById("regPhone").value.trim(),
    bloodGroup: document.getElementById("regBloodGroup").value,
    address: document.getElementById("regAddress").value.trim()
  };

  if (payload.username.length < 3) {
    showAuthAlert("Username must be at least 3 characters long.", "error");
    return;
  }
  if (payload.password.length < 4) {
    showAuthAlert("Password must be at least 4 characters long.", "error");
    return;
  }
  const errMsg = validatePatient(payload);
  if (errMsg) {
    showAuthAlert(errMsg, "error");
    return;
  }

  try {
    const user = await apiRequest("/api/register", {
      method: "POST",
      body: JSON.stringify({ ...payload, age: Number(payload.age) })
    });
    localStorage.setItem("easycare_user", JSON.stringify(user));
    document.getElementById("registerForm").reset();
    await enterAuthenticatedPortal(user);
    showAlert(`Welcome, ${user.fullName}! Your individual patient account has been created.`, "success");
  } catch (err) {
    showAuthAlert(err.message, "error");
  }
}

async function enterAuthenticatedPortal(user) {
  state.currentUser = user;
  document.getElementById("authView").classList.add("hidden");
  document.getElementById("appView").classList.remove("hidden");

  document.getElementById("sidebarUserName").textContent = user.fullName;
  document.getElementById("sidebarUserRole").textContent =
    user.role === "hospital" ? "Hospital Management" : `Patient (@${user.username})`;
  document.getElementById("sidebarPortalLabel").textContent =
    user.role === "hospital" ? "Hospital Portal" : "Patient Portal";

  const isHospital = user.role === "hospital";
  document.getElementById("hospitalNavGroup").classList.toggle("hidden", !isHospital);
  document.getElementById("patientNavGroup").classList.toggle("hidden", isHospital);

  const footer = document.querySelector(".sidebar-footer");
  if (footer && IS_STATIC_HOST) {
    footer.innerHTML = "<p><strong>Hosted:</strong> Vercel</p><p><strong>Storage:</strong> Browser Saved</p>";
  }

  calculateBillTotal();
  if (isHospital) {
    switchSection("dashboard");
    await Promise.all([loadDashboard(), loadPatients(), loadDoctors(), loadAppointments(), loadBills()]);
  } else {
    switchSection("patient-dashboard");
    await Promise.all([loadPatients(), loadDoctors(), loadAppointments(), loadBills()]);
  }
}

function logoutUser() {
  state.currentUser = null;
  localStorage.removeItem("easycare_user");
  hideAlert();
  closePrintModal();
  document.getElementById("appView").classList.add("hidden");
  document.getElementById("authView").classList.remove("hidden");
  switchAuthTab("patient-login");
}

// ============================================================================
// Navigation
// ============================================================================

const sectionTitles = {
  dashboard: "Dashboard",
  patients: "Patient Management",
  doctors: "Doctor Management",
  appointments: "Appointment Management",
  billing: "Billing Management",
  "patient-dashboard": "My Dashboard",
  "patient-book": "Book Appointment",
  "patient-appointments": "My Appointments",
  "patient-bills": "My Bills & Receipts",
  "patient-doctors": "Available Hospital Doctors",
  about: "About This Application"
};

const patientAllowedSections = new Set([
  "patient-dashboard",
  "patient-book",
  "patient-appointments",
  "patient-bills",
  "patient-doctors",
  "about"
]);

function switchSection(sectionName) {
  if (!state.currentUser) return;

  // Enforce role isolation so patients and hospital staff only see their own portal sections
  if (state.currentUser.role === "patient" && !patientAllowedSections.has(sectionName)) {
    sectionName = "patient-dashboard";
  }
  if (state.currentUser.role === "hospital" && sectionName.startsWith("patient-")) {
    sectionName = "dashboard";
  }

  document.querySelectorAll(".page-section").forEach((sec) => {
    sec.classList.toggle("active", sec.id === `section-${sectionName}`);
  });

  document.querySelectorAll(".nav-btn[data-section]").forEach((btn) => {
    btn.classList.toggle("active", btn.dataset.section === sectionName);
  });

  document.getElementById("pageTitle").textContent = sectionTitles[sectionName] || "Dashboard";
  document.getElementById("sidebar").classList.remove("open");
  hideAlert();

  if (sectionName === "dashboard") {
    loadDashboard();
    loadAppointments();
  } else if (sectionName === "patients") {
    Promise.all([loadPatients(), loadAppointments()]);
  } else if (sectionName === "doctors") {
    loadDoctors();
  } else if (sectionName === "appointments") {
    Promise.all([loadPatients(), loadDoctors(), loadAppointments()]);
  } else if (sectionName === "billing") {
    Promise.all([loadPatients(), loadBills()]);
  } else if (sectionName.startsWith("patient-")) {
    Promise.all([loadPatients(), loadDoctors(), loadAppointments(), loadBills()]);
  }
}

// ============================================================================
// Dashboard
// ============================================================================

async function loadDashboard() {
  try {
    const today = getTodayDate();
    const stats = await apiRequest(`/api/dashboard?date=${encodeURIComponent(today)}`);
    document.getElementById("statPatients").textContent = stats.totalPatients;
    document.getElementById("statDoctors").textContent = stats.totalDoctors;
    document.getElementById("statTodayAppointments").textContent = stats.todayAppointments;
    document.getElementById("statBills").textContent = stats.totalBills;
    document.getElementById("statRevenue").textContent =
      `Total Billed: $${Number(stats.totalRevenue || 0).toFixed(2)}`;
  } catch (err) {
    showAlert(err.message, "error");
  }
}

function renderDashboardAppointments() {
  const tbody = document.getElementById("dashboardAppointmentsBody");
  if (!state.appointments.length) {
    tbody.innerHTML = '<tr><td colspan="7" class="empty-cell">No appointments booked yet.</td></tr>';
    return;
  }

  const recent = state.appointments.slice(0, 5);
  tbody.innerHTML = recent.map((a) => `
    <tr>
      <td>#${a.id}</td>
      <td>${escapeHtml(a.patientName)}</td>
      <td>${escapeHtml(a.doctorName)}</td>
      <td>${escapeHtml(a.date)}</td>
      <td>${escapeHtml(a.time)}</td>
      <td><span class="status-badge status-${escapeHtml(a.status)}">${escapeHtml(a.status)}</span></td>
      <td>
        ${a.status === "Scheduled"
          ? `<button type="button" class="btn btn-primary btn-sm" data-action="dash-complete-appt" data-id="${a.id}">Complete</button>`
          : '<span class="hint-text">-</span>'}
      </td>
    </tr>
  `).join("");
}

// ============================================================================
// Patient Management
// ============================================================================

function getPatientFormValues() {
  return {
    name: document.getElementById("patientName").value.trim(),
    age: document.getElementById("patientAge").value.trim(),
    gender: document.getElementById("patientGender").value,
    phone: document.getElementById("patientPhone").value.trim(),
    address: document.getElementById("patientAddress").value.trim(),
    bloodGroup: document.getElementById("patientBloodGroup").value
  };
}

function validatePatient(p) {
  if (!p.name) return "Please enter the patient's name.";
  const ageNum = Number(p.age);
  if (p.age === "" || Number.isNaN(ageNum) || !Number.isInteger(ageNum) || ageNum < 0 || ageNum > 120) {
    return "Please enter a valid age between 0 and 120.";
  }
  if (!p.gender) return "Please select the patient's gender.";
  if (p.phone.length < 5) return "Please enter a valid phone number.";
  if (!p.address) return "Please enter the patient's address.";
  if (!p.bloodGroup) return "Please select a blood group.";
  return null;
}

function getPatientScheduleInfo(patientName) {
  const target = (patientName || "").trim().toLowerCase();
  const matches = state.appointments.filter(
    (a) => (a.patientName || "").trim().toLowerCase() === target
  );
  const scheduled = matches.find((a) => a.status === "Scheduled") || null;
  const latest = matches[0] || null;
  return { scheduled, latest, matches };
}

function renderSelectedPatientDetails() {
  const box = document.getElementById("selectedPatientDetails");
  if (!state.selectedPatientId) {
    box.className = "patient-detail-box hidden";
    box.innerHTML = "";
    return;
  }

  const patient = state.patients.find((p) => p.id === state.selectedPatientId);
  if (!patient) {
    box.className = "patient-detail-box hidden";
    box.innerHTML = "";
    return;
  }

  const { scheduled, latest } = getPatientScheduleInfo(patient.name);
  let scheduleHtml = "<strong>Schedule:</strong> No appointment scheduled yet.";
  let actionHtml = "";

  if (scheduled) {
    scheduleHtml = `<strong>Scheduled Visit:</strong> ${escapeHtml(scheduled.doctorName)} on ${escapeHtml(scheduled.date)} at ${escapeHtml(scheduled.time)} <span class="status-badge status-Scheduled">Scheduled</span>`;
    actionHtml = `<button type="button" class="btn btn-primary" data-action="complete-patient-appt" data-appt-id="${scheduled.id}">Complete Schedule</button>`;
  } else if (latest) {
    scheduleHtml = `<strong>Latest Visit:</strong> ${escapeHtml(latest.doctorName)} on ${escapeHtml(latest.date)} at ${escapeHtml(latest.time)} <span class="status-badge status-${escapeHtml(latest.status)}">${escapeHtml(latest.status)}</span>`;
  }

  box.className = "patient-detail-box";
  box.innerHTML = `
    <div class="patient-detail-info">
      <h4>Patient Details: ${escapeHtml(patient.name)} (#${patient.id})</h4>
      <p><strong>Age/Gender:</strong> ${patient.age} / ${escapeHtml(patient.gender)} &bull; <strong>Blood Group:</strong> ${escapeHtml(patient.bloodGroup)} &bull; <strong>Phone:</strong> ${escapeHtml(patient.phone)}</p>
      <p>${scheduleHtml}</p>
    </div>
    ${actionHtml ? `<div>${actionHtml}</div>` : ""}
  `;
}

function clearPatientForm() {
  document.getElementById("patientForm").reset();
  document.getElementById("patientEditId").value = "";
  state.selectedPatientId = null;
  const badge = document.getElementById("patientModeLabel");
  badge.textContent = "Adding New Patient";
  badge.classList.remove("editing");
  renderSelectedPatientDetails();
  renderPatientsTable();
}

function selectPatientForEdit(patient) {
  state.selectedPatientId = patient.id;
  document.getElementById("patientEditId").value = patient.id;
  document.getElementById("patientName").value = patient.name;
  document.getElementById("patientAge").value = patient.age;
  document.getElementById("patientGender").value = patient.gender;
  document.getElementById("patientPhone").value = patient.phone;
  document.getElementById("patientAddress").value = patient.address;
  document.getElementById("patientBloodGroup").value = patient.bloodGroup;

  const badge = document.getElementById("patientModeLabel");
  badge.textContent = `Editing Patient #${patient.id}: ${patient.name}`;
  badge.classList.add("editing");
  renderSelectedPatientDetails();
  renderPatientsTable();
}

async function loadPatients(showCountNotice = false) {
  try {
    state.patients = await apiRequest("/api/patients");
    renderSelectedPatientDetails();
    renderPatientsTable();
    populatePatientDropdowns();
    if (showCountNotice) {
      showAlert(`Showing ${state.patients.length} registered patient(s).`, "info");
    }
  } catch (err) {
    showAlert(err.message, "error");
  }
}

function renderPatientsTable() {
  const tbody = document.getElementById("patientsTableBody");
  const countBadge = document.getElementById("patientFilterCount");
  const q = state.patientSearch.trim().toLowerCase();

  const filtered = state.patients.filter((p) => {
    const matchesSearch = !q ||
      (p.name || "").toLowerCase().includes(q) ||
      (p.phone || "").toLowerCase().includes(q) ||
      (p.address || "").toLowerCase().includes(q) ||
      (p.bloodGroup || "").toLowerCase().includes(q);
    if (!matchesSearch) return false;

    if (state.patientFilter === "all") return true;
    const { scheduled, latest } = getPatientScheduleInfo(p.name);
    const activeStatus = scheduled ? "Scheduled" : (latest ? latest.status : "None");
    return activeStatus === state.patientFilter;
  });

  if (countBadge) {
    countBadge.textContent = `${filtered.length} of ${state.patients.length} Patient(s)`;
  }

  if (!filtered.length) {
    tbody.innerHTML = '<tr><td colspan="9" class="empty-cell">No matching patients found.</td></tr>';
    return;
  }

  tbody.innerHTML = filtered.map((p) => {
    const isSelected = state.selectedPatientId === p.id ? "selected-row" : "";
    const { scheduled, latest } = getPatientScheduleInfo(p.name);

    let scheduleCell = '<span class="schedule-meta">No Schedule</span>';
    if (scheduled) {
      scheduleCell = `
        <span class="status-badge status-Scheduled">Scheduled</span>
        <span class="schedule-meta">${escapeHtml(scheduled.doctorName)} (${escapeHtml(scheduled.date)} ${escapeHtml(scheduled.time)})</span>
      `;
    } else if (latest) {
      scheduleCell = `
        <span class="status-badge status-${escapeHtml(latest.status)}">${escapeHtml(latest.status)}</span>
        <span class="schedule-meta">${escapeHtml(latest.doctorName)} (${escapeHtml(latest.date)} ${escapeHtml(latest.time)})</span>
      `;
    }

    return `
      <tr class="${isSelected}" data-patient-id="${p.id}">
        <td>#${p.id}</td>
        <td>${escapeHtml(p.name)}</td>
        <td>${p.age}</td>
        <td>${escapeHtml(p.gender)}</td>
        <td>${escapeHtml(p.phone)}</td>
        <td>${escapeHtml(p.address)}</td>
        <td>${escapeHtml(p.bloodGroup)}</td>
        <td>${scheduleCell}</td>
        <td>
          <div class="row-actions">
            ${scheduled
              ? `<button type="button" class="btn btn-primary btn-sm" data-action="complete-patient-appt" data-appt-id="${scheduled.id}">Complete</button>`
              : '<span class="action-slot-empty" aria-hidden="true"></span>'}
            <button type="button" class="btn btn-warning btn-sm" data-action="edit-patient" data-id="${p.id}">Edit</button>
            <button type="button" class="btn btn-danger btn-sm" data-action="delete-patient" data-id="${p.id}">Delete</button>
          </div>
        </td>
      </tr>
    `;
  }).join("");
}

async function addPatient() {
  const values = getPatientFormValues();
  const errorMsg = validatePatient(values);
  if (errorMsg) {
    showAlert(errorMsg, "error");
    return;
  }

  try {
    const res = await apiRequest("/api/patients", {
      method: "POST",
      body: JSON.stringify({ ...values, age: Number(values.age) })
    });
    clearPatientForm();
    await loadPatients();
    await loadDashboard();
    const loginInfo = res.username
      ? ` Patient login created -> Username: "${res.username}", Password: "patient123".`
      : "";
    showAlert(`Patient added and saved to SQLite database.${loginInfo}`, "success");
  } catch (err) {
    showAlert(err.message, "error");
  }
}

async function editPatient() {
  const id = Number(document.getElementById("patientEditId").value);
  if (!id) {
    showAlert("Please click a patient row (or its Edit button) in the table first, update the form, and then click Edit Patient.", "info");
    return;
  }

  const values = getPatientFormValues();
  const errorMsg = validatePatient(values);
  if (errorMsg) {
    showAlert(errorMsg, "error");
    return;
  }

  try {
    await apiRequest(`/api/patients/${id}`, {
      method: "PUT",
      body: JSON.stringify({ ...values, age: Number(values.age) })
    });
    clearPatientForm();
    await loadPatients();
    await loadDashboard();
    showAlert("Patient details updated successfully.", "success");
  } catch (err) {
    showAlert(err.message, "error");
  }
}

async function deletePatientById(id) {
  if (!id) {
    showAlert("Please select a patient from the table first to delete.", "info");
    return;
  }

  const patient = state.patients.find((p) => p.id === id);
  const label = patient ? patient.name : `#${id}`;
  if (!(await askConfirm(`Are you sure you want to delete patient "${label}"?`, "Delete Patient"))) {
    return;
  }

  try {
    await apiRequest(`/api/patients/${id}`, { method: "DELETE" });
    if (state.selectedPatientId === id) {
      clearPatientForm();
    }
    await loadPatients();
    await loadDashboard();
    showAlert(`Patient "${label}" was deleted.`, "success");
  } catch (err) {
    showAlert(err.message, "error");
  }
}

// ============================================================================
// Doctor Management
// ============================================================================

function getDoctorFormValues() {
  return {
    name: document.getElementById("doctorName").value.trim(),
    doctorId: document.getElementById("doctorCode").value.trim(),
    specialization: document.getElementById("doctorSpecialization").value.trim(),
    phone: document.getElementById("doctorPhone").value.trim(),
    department: document.getElementById("doctorDepartment").value.trim(),
    availability: document.getElementById("doctorAvailability").value || "Available"
  };
}

function validateDoctor(d) {
  if (!d.name) return "Please enter the doctor's name.";
  if (!d.doctorId) return "Please enter a Doctor ID (for example, DOC-104).";
  if (!d.specialization) return "Please enter the doctor's specialization.";
  if (d.phone.length < 5) return "Please enter a valid phone number.";
  if (!d.department) return "Please enter the department name.";
  return null;
}

function clearDoctorForm() {
  document.getElementById("doctorForm").reset();
  document.getElementById("doctorAvailability").value = "Available";
  document.getElementById("doctorEditId").value = "";
  state.selectedDoctorId = null;
  const badge = document.getElementById("doctorModeLabel");
  badge.textContent = "Adding New Doctor";
  badge.classList.remove("editing");
  renderDoctorsTable();
}

function selectDoctorForEdit(doc) {
  state.selectedDoctorId = doc.id;
  document.getElementById("doctorEditId").value = doc.id;
  document.getElementById("doctorName").value = doc.name;
  document.getElementById("doctorCode").value = doc.doctorId;
  document.getElementById("doctorSpecialization").value = doc.specialization;
  document.getElementById("doctorPhone").value = doc.phone;
  document.getElementById("doctorDepartment").value = doc.department;
  document.getElementById("doctorAvailability").value = doc.availability || "Available";

  const badge = document.getElementById("doctorModeLabel");
  badge.textContent = `Editing Doctor ${doc.doctorId}: ${doc.name}`;
  badge.classList.add("editing");
  renderDoctorsTable();
}

async function loadDoctors(showCountNotice = false) {
  try {
    state.doctors = await apiRequest("/api/doctors");
    renderDoctorsTable();
    populateDoctorDropdowns();
    if (showCountNotice) {
      showAlert(`Showing ${state.doctors.length} doctor record(s).`, "info");
    }
  } catch (err) {
    showAlert(err.message, "error");
  }
}

function renderDoctorsTable() {
  const tbody = document.getElementById("doctorsTableBody");
  const countBadge = document.getElementById("doctorFilterCount");
  const q = state.doctorSearch.trim().toLowerCase();

  const filtered = state.doctors.filter((d) => {
    if (!q) return true;
    return (d.name || "").toLowerCase().includes(q) ||
      (d.doctorId || "").toLowerCase().includes(q) ||
      (d.specialization || "").toLowerCase().includes(q) ||
      (d.department || "").toLowerCase().includes(q);
  });

  if (countBadge) {
    countBadge.textContent = `${filtered.length} of ${state.doctors.length} Doctor(s)`;
  }

  if (!filtered.length) {
    tbody.innerHTML = '<tr><td colspan="7" class="empty-cell">No matching doctors found.</td></tr>';
    return;
  }

  tbody.innerHTML = filtered.map((d) => {
    const isSelected = state.selectedDoctorId === d.id ? "selected-row" : "";
    const avail = d.availability === "Not Available" ? "Not Available" : "Available";
    const isAvail = avail === "Available";
    return `
      <tr class="${isSelected}" data-doctor-id="${d.id}">
        <td><strong>${escapeHtml(d.doctorId)}</strong></td>
        <td>${escapeHtml(d.name)}</td>
        <td>${escapeHtml(d.specialization)}</td>
        <td>${escapeHtml(d.phone)}</td>
        <td>${escapeHtml(d.department)}</td>
        <td><span class="status-badge ${isAvail ? "status-Available" : "status-NotAvailable"}">${avail}</span></td>
        <td>
          <div class="row-actions">
            <button type="button" class="btn ${isAvail ? "btn-light" : "btn-primary"} btn-sm" data-action="toggle-doctor-avail" data-id="${d.id}">
              ${isAvail ? "Set Unavailable" : "Set Available"}
            </button>
            <button type="button" class="btn btn-warning btn-sm" data-action="edit-doctor" data-id="${d.id}">Edit</button>
            <button type="button" class="btn btn-danger btn-sm" data-action="delete-doctor" data-id="${d.id}">Delete</button>
          </div>
        </td>
      </tr>
    `;
  }).join("");
}

async function toggleDoctorAvailability(id) {
  const doc = state.doctors.find((d) => d.id === id);
  if (!doc) return;
  const nextAvail = doc.availability === "Not Available" ? "Available" : "Not Available";
  try {
    await apiRequest(`/api/doctors/${id}`, {
      method: "PUT",
      body: JSON.stringify({
        doctorId: doc.doctorId,
        name: doc.name,
        specialization: doc.specialization,
        phone: doc.phone,
        department: doc.department,
        availability: nextAvail
      })
    });
    await loadDoctors();
    showAlert(`${doc.name} is now marked as ${nextAvail}.`, "success");
  } catch (err) {
    showAlert(err.message, "error");
  }
}

async function addDoctor() {
  const values = getDoctorFormValues();
  const errorMsg = validateDoctor(values);
  if (errorMsg) {
    showAlert(errorMsg, "error");
    return;
  }

  try {
    await apiRequest("/api/doctors", {
      method: "POST",
      body: JSON.stringify(values)
    });
    clearDoctorForm();
    await loadDoctors();
    await loadDashboard();
    showAlert("Doctor added and saved to SQLite database.", "success");
  } catch (err) {
    showAlert(err.message, "error");
  }
}

async function editDoctor() {
  const id = Number(document.getElementById("doctorEditId").value);
  if (!id) {
    showAlert("Please click a doctor row (or its Edit button) in the table first, update the fields, and then click Edit Doctor.", "info");
    return;
  }

  const values = getDoctorFormValues();
  const errorMsg = validateDoctor(values);
  if (errorMsg) {
    showAlert(errorMsg, "error");
    return;
  }

  try {
    await apiRequest(`/api/doctors/${id}`, {
      method: "PUT",
      body: JSON.stringify(values)
    });
    clearDoctorForm();
    await loadDoctors();
    await loadDashboard();
    showAlert("Doctor record updated successfully.", "success");
  } catch (err) {
    showAlert(err.message, "error");
  }
}

async function deleteDoctorById(id) {
  if (!id) {
    showAlert("Please select a doctor from the table first to delete.", "info");
    return;
  }

  const doc = state.doctors.find((d) => d.id === id);
  const label = doc ? `${doc.name} (${doc.doctorId})` : `#${id}`;
  if (!(await askConfirm(`Are you sure you want to delete doctor "${label}"?`, "Delete Doctor"))) {
    return;
  }

  try {
    await apiRequest(`/api/doctors/${id}`, { method: "DELETE" });
    if (state.selectedDoctorId === id) {
      clearDoctorForm();
    }
    await loadDoctors();
    await loadDashboard();
    showAlert(`Doctor "${label}" was deleted.`, "success");
  } catch (err) {
    showAlert(err.message, "error");
  }
}

// ============================================================================
// Dropdown Synchronization (Appointments & Billing)
// ============================================================================

function populatePatientDropdowns() {
  const targets = ["apptPatient", "billPatient"];
  targets.forEach((elId) => {
    const select = document.getElementById(elId);
    if (!select) return;
    const currentVal = select.value;
    if (!state.patients.length) {
      select.innerHTML = '<option value="">No patients found - register a patient first</option>';
      return;
    }
    select.innerHTML =
      '<option value="">Select Patient</option>' +
      state.patients.map((p) => `<option value="${escapeHtml(p.name)}">${escapeHtml(p.name)} (Age ${p.age})</option>`).join("");
    if (currentVal && state.patients.some((p) => p.name === currentVal)) {
      select.value = currentVal;
    }
  });
  renderPatientDashboard();
}

function populateDoctorDropdowns() {
  const targets = ["apptDoctor", "portalApptDoctor"];
  const unavailableDocs = state.doctors.filter((d) => d.availability === "Not Available");
  const availableDocs = state.doctors.filter((d) => d.availability !== "Not Available");

  targets.forEach((elId) => {
    const select = document.getElementById(elId);
    if (!select) return;
    const currentVal = select.value;
    if (!state.doctors.length) {
      select.innerHTML = '<option value="">No doctors found - add a doctor first</option>';
      return;
    }
    select.innerHTML =
      '<option value="">Select Available Doctor</option>' +
      state.doctors.map((d) => {
        const isUnavailable = d.availability === "Not Available";
        const suffix = isUnavailable ? " — Not Available (Book Another Doctor)" : " — Available";
        return `<option value="${escapeHtml(d.name)}" ${isUnavailable ? "disabled" : ""}>${escapeHtml(d.name)} (${escapeHtml(d.department)})${suffix}</option>`;
      }).join("");
    if (currentVal && availableDocs.some((d) => d.name === currentVal)) {
      select.value = currentVal;
    }
  });

  const notice = document.getElementById("portalDoctorAvailNotice");
  if (notice) {
    if (!state.doctors.length) {
      notice.classList.add("hidden");
    } else if (!availableDocs.length) {
      notice.textContent = "All doctors are currently Not Available. Please check back later.";
      notice.classList.remove("hidden");
    } else if (unavailableDocs.length > 0) {
      const names = unavailableDocs.map((d) => d.name).join(", ");
      notice.textContent = `Currently Not Available: ${names}. Please choose another available doctor.`;
      notice.classList.remove("hidden");
    } else {
      notice.classList.add("hidden");
    }
  }

  renderPatientDashboard();
}

// ============================================================================
// Appointment Management
// ============================================================================

async function loadAppointments(showCountNotice = false) {
  try {
    state.appointments = await apiRequest("/api/appointments");
    renderAppointmentsTable();
    renderDashboardAppointments();
    renderSelectedPatientDetails();
    renderPatientsTable();
    renderPatientDashboard();
    if (showCountNotice) {
      showAlert(`Showing ${state.appointments.length} appointment(s).`, "info");
    }
  } catch (err) {
    showAlert(err.message, "error");
  }
}

function renderAppointmentsTable() {
  const tbody = document.getElementById("appointmentsTableBody");
  const countBadge = document.getElementById("apptFilterCount");
  const q = state.apptSearch.trim().toLowerCase();

  const filtered = state.appointments.filter((a) => {
    const matchesStatus = state.apptFilter === "all" || a.status === state.apptFilter;
    if (!matchesStatus) return false;
    if (!q) return true;
    return (a.patientName || "").toLowerCase().includes(q) ||
      (a.doctorName || "").toLowerCase().includes(q) ||
      (a.date || "").toLowerCase().includes(q);
  });

  if (countBadge) {
    countBadge.textContent = `${filtered.length} of ${state.appointments.length} Appointment(s)`;
  }

  if (!filtered.length) {
    tbody.innerHTML = '<tr><td colspan="7" class="empty-cell">No matching appointments found.</td></tr>';
    return;
  }

  tbody.innerHTML = filtered.map((a) => `
    <tr>
      <td>#${a.id}</td>
      <td>${escapeHtml(a.patientName)}</td>
      <td>${escapeHtml(a.doctorName)}</td>
      <td>${escapeHtml(a.date)}</td>
      <td>${escapeHtml(a.time)}</td>
      <td><span class="status-badge status-${escapeHtml(a.status)}">${escapeHtml(a.status)}</span></td>
      <td>
        <div class="row-actions">
          ${a.status !== "Completed"
            ? `<button type="button" class="btn btn-primary btn-sm" data-action="complete-appt" data-id="${a.id}">Complete</button>`
            : '<span class="action-slot-empty" aria-hidden="true"></span>'}
          ${a.status !== "Cancelled"
            ? `<button type="button" class="btn btn-warning btn-sm" data-action="cancel-appt" data-id="${a.id}">Cancel</button>`
            : '<span class="action-slot-empty-sm" aria-hidden="true"></span>'}
          <button type="button" class="btn btn-danger btn-sm" data-action="delete-appt" data-id="${a.id}">Delete</button>
        </div>
      </td>
    </tr>
  `).join("");
}

async function bookAppointment(event) {
  event.preventDefault();
  const payload = {
    patientName: document.getElementById("apptPatient").value,
    doctorName: document.getElementById("apptDoctor").value,
    date: document.getElementById("apptDate").value,
    time: document.getElementById("apptTime").value,
    status: document.getElementById("apptStatus").value
  };

  if (!payload.patientName) {
    showAlert("Please select a patient.", "error");
    return;
  }
  if (!payload.doctorName) {
    showAlert("Please select a doctor.", "error");
    return;
  }
  if (!payload.date || !payload.time) {
    showAlert("Please choose both an appointment date and time.", "error");
    return;
  }

  try {
    await apiRequest("/api/appointments", {
      method: "POST",
      body: JSON.stringify(payload)
    });
    document.getElementById("appointmentForm").reset();
    document.getElementById("apptDate").value = getTodayDate();
    document.getElementById("apptStatus").value = "Scheduled";
    await loadAppointments();
    await loadDashboard();
    showAlert("Appointment booked and saved successfully.", "success");
  } catch (err) {
    showAlert(err.message, "error");
  }
}

async function updateAppointmentStatus(id, newStatus) {
  const appt = state.appointments.find((a) => a.id === id);
  if (!appt) return;

  try {
    await apiRequest(`/api/appointments/${id}`, {
      method: "PUT",
      body: JSON.stringify({
        patientName: appt.patientName,
        doctorName: appt.doctorName,
        date: appt.date,
        time: appt.time,
        status: newStatus
      })
    });
    await loadAppointments();
    await loadDashboard();
    showAlert(`Appointment #${id} marked as ${newStatus}.`, "success");
  } catch (err) {
    showAlert(err.message, "error");
  }
}

async function deleteAppointmentById(id) {
  if (!(await askConfirm(`Delete appointment #${id}?`, "Delete Appointment"))) return;
  try {
    await apiRequest(`/api/appointments/${id}`, { method: "DELETE" });
    await loadAppointments();
    await loadDashboard();
    showAlert(`Appointment #${id} deleted.`, "success");
  } catch (err) {
    showAlert(err.message, "error");
  }
}

// ============================================================================
// Billing Management
// ============================================================================

function renderLiveBillPreview() {
  const box = document.getElementById("liveBillPreview");
  if (!box) return;

  const hospitalName = getHospitalName();
  const patientName = document.getElementById("billPatient").value || "Select a patient...";
  const c = Math.max(0, parseFloat(document.getElementById("billConsultation").value) || 0);
  const m = Math.max(0, parseFloat(document.getElementById("billMedicine").value) || 0);
  const t = Math.max(0, parseFloat(document.getElementById("billTreatment").value) || 0);
  const total = c + m + t;

  box.innerHTML = `
    <div class="live-receipt-title">
      <h4>${escapeHtml(hospitalName)}</h4>
      <p>Patient: <strong>${escapeHtml(patientName)}</strong> &bull; Date: ${escapeHtml(getTodayDate())}</p>
    </div>
    <div class="live-receipt-line"><span>Consultation Fee</span><span>$${c.toFixed(2)}</span></div>
    <div class="live-receipt-line"><span>Medicine Charges</span><span>$${m.toFixed(2)}</span></div>
    <div class="live-receipt-line"><span>Treatment Charges</span><span>$${t.toFixed(2)}</span></div>
    <div class="live-receipt-total"><span>Total Amount</span><span>$${total.toFixed(2)}</span></div>
  `;
}

function calculateBillTotal() {
  const c = parseFloat(document.getElementById("billConsultation").value) || 0;
  const m = parseFloat(document.getElementById("billMedicine").value) || 0;
  const t = parseFloat(document.getElementById("billTreatment").value) || 0;
  const total = Math.max(0, c) + Math.max(0, m) + Math.max(0, t);
  document.getElementById("billTotal").value = total.toFixed(2);
  renderLiveBillPreview();
}

async function loadBills(showCountNotice = false) {
  try {
    state.bills = await apiRequest("/api/bills");
    renderBillsTable();
    renderPatientDashboard();
    if (showCountNotice) {
      showAlert(`Showing ${state.bills.length} saved bill(s).`, "info");
    }
  } catch (err) {
    showAlert(err.message, "error");
  }
}

function renderBillsTable() {
  const tbody = document.getElementById("billsTableBody");
  const countBadge = document.getElementById("billFilterCount");
  const q = state.billSearch.trim().toLowerCase();

  const filtered = state.bills.filter((b) => {
    if (!q) return true;
    return (b.patientName || "").toLowerCase().includes(q) || String(b.id).includes(q);
  });

  if (countBadge) {
    countBadge.textContent = `${filtered.length} of ${state.bills.length} Bill(s)`;
  }

  if (!filtered.length) {
    tbody.innerHTML = '<tr><td colspan="7" class="empty-cell">No matching bills found.</td></tr>';
    return;
  }

  tbody.innerHTML = filtered.map((b) => `
    <tr>
      <td>#${b.id}</td>
      <td>${escapeHtml(b.patientName)}</td>
      <td>$${Number(b.consultationFee).toFixed(2)}</td>
      <td>$${Number(b.medicineCharges).toFixed(2)}</td>
      <td>$${Number(b.treatmentCharges).toFixed(2)}</td>
      <td><strong>$${Number(b.totalAmount).toFixed(2)}</strong></td>
      <td>
        <div class="row-actions">
          <button type="button" class="btn btn-secondary btn-sm" data-action="print-bill" data-id="${b.id}">Print</button>
          <button type="button" class="btn btn-danger btn-sm" data-action="delete-bill" data-id="${b.id}">Delete</button>
        </div>
      </td>
    </tr>
  `).join("");
}

const FIXED_HOSPITAL_NAME = "EasyCare Hospital";

function getHospitalName() {
  return FIXED_HOSPITAL_NAME;
}

function openPrintModal(title, documentHtml) {
  document.getElementById("printModalTitle").textContent = title;
  document.getElementById("printDocumentArea").innerHTML = documentHtml;
  document.getElementById("printModal").classList.remove("hidden");
}

function closePrintModal() {
  document.getElementById("printModal").classList.add("hidden");
}

function openPrintSingleBill(billId) {
  const bill = state.bills.find((b) => b.id === billId);
  if (!bill) {
    showAlert("Bill record was not found.", "error");
    return;
  }

  const hospitalName = getHospitalName();
  const printedOn = new Date().toLocaleString();
  const billDate = bill.createdAt || getTodayDate();

  const html = `
    <div class="print-header">
      <h2>${escapeHtml(hospitalName)}</h2>
      <p>Official Patient Billing Receipt</p>
    </div>

    <div class="print-meta-grid">
      <div><strong>Bill Number:</strong> #${bill.id}</div>
      <div><strong>Bill Date:</strong> ${escapeHtml(billDate)}</div>
      <div><strong>Patient Name:</strong> ${escapeHtml(bill.patientName)}</div>
      <div><strong>Printed On:</strong> ${escapeHtml(printedOn)}</div>
    </div>

    <table>
      <thead>
        <tr>
          <th>Charge Description</th>
          <th style="text-align: right;">Amount</th>
        </tr>
      </thead>
      <tbody>
        <tr>
          <td>Consultation Fee</td>
          <td style="text-align: right;">$${Number(bill.consultationFee).toFixed(2)}</td>
        </tr>
        <tr>
          <td>Medicine Charges</td>
          <td style="text-align: right;">$${Number(bill.medicineCharges).toFixed(2)}</td>
        </tr>
        <tr>
          <td>Treatment Charges</td>
          <td style="text-align: right;">$${Number(bill.treatmentCharges).toFixed(2)}</td>
        </tr>
        <tr class="print-total-row">
          <td>Total Amount Payable</td>
          <td style="text-align: right;">$${Number(bill.totalAmount).toFixed(2)}</td>
        </tr>
      </tbody>
    </table>

    <div class="print-footer">
      <span>Generated by ${escapeHtml(hospitalName)} Management System</span>
      <span>Authorized Signature: ______________________</span>
    </div>
  `;

  openPrintModal(`Print Bill #${bill.id} - ${bill.patientName}`, html);
}

function openPrintAllBills() {
  if (!state.bills.length) {
    showAlert("There are no saved bills to print yet.", "info");
    return;
  }

  const hospitalName = getHospitalName();
  const printedOn = new Date().toLocaleString();

  let totalConsult = 0;
  let totalMedicine = 0;
  let totalTreatment = 0;
  let grandTotal = 0;

  const rowsHtml = state.bills.map((b) => {
    const c = Number(b.consultationFee) || 0;
    const m = Number(b.medicineCharges) || 0;
    const t = Number(b.treatmentCharges) || 0;
    const tot = Number(b.totalAmount) || 0;
    totalConsult += c;
    totalMedicine += m;
    totalTreatment += t;
    grandTotal += tot;

    return `
      <tr>
        <td>#${b.id}</td>
        <td>${escapeHtml(b.patientName)}</td>
        <td>${escapeHtml(b.createdAt || getTodayDate())}</td>
        <td>$${c.toFixed(2)}</td>
        <td>$${m.toFixed(2)}</td>
        <td>$${t.toFixed(2)}</td>
        <td><strong>$${tot.toFixed(2)}</strong></td>
      </tr>
    `;
  }).join("");

  const html = `
    <div class="print-header">
      <h2>${escapeHtml(hospitalName)}</h2>
      <p>Hospital Billing Document &mdash; Complete Statement of All Bills</p>
    </div>

    <div class="print-meta-grid">
      <div><strong>Hospital Name:</strong> ${escapeHtml(hospitalName)}</div>
      <div><strong>Total Bills Count:</strong> ${state.bills.length}</div>
      <div><strong>Document Type:</strong> All Bills Summary</div>
      <div><strong>Printed On:</strong> ${escapeHtml(printedOn)}</div>
    </div>

    <table>
      <thead>
        <tr>
          <th>Bill ID</th>
          <th>Patient Name</th>
          <th>Date</th>
          <th>Consultation</th>
          <th>Medicine</th>
          <th>Treatment</th>
          <th>Total</th>
        </tr>
      </thead>
      <tbody>
        ${rowsHtml}
        <tr class="print-total-row">
          <td colspan="3">Grand Total (${state.bills.length} Bills)</td>
          <td>$${totalConsult.toFixed(2)}</td>
          <td>$${totalMedicine.toFixed(2)}</td>
          <td>$${totalTreatment.toFixed(2)}</td>
          <td>$${grandTotal.toFixed(2)}</td>
        </tr>
      </tbody>
    </table>

    <div class="print-footer">
      <span>Official Hospital Billing Record &bull; ${escapeHtml(hospitalName)}</span>
      <span>Hospital Administrator Signature: ______________________</span>
    </div>
  `;

  openPrintModal(`Print All Bills - ${hospitalName}`, html);
}

async function generateBill(event) {
  event.preventDefault();
  const patientName = document.getElementById("billPatient").value;
  const consultationFee = parseFloat(document.getElementById("billConsultation").value);
  const medicineCharges = parseFloat(document.getElementById("billMedicine").value);
  const treatmentCharges = parseFloat(document.getElementById("billTreatment").value);

  if (!patientName) {
    showAlert("Please select a patient for this bill.", "error");
    return;
  }
  if ([consultationFee, medicineCharges, treatmentCharges].some((n) => Number.isNaN(n) || n < 0)) {
    showAlert("Please enter valid non-negative amounts for all fees.", "error");
    return;
  }

  try {
    const res = await apiRequest("/api/bills", {
      method: "POST",
      body: JSON.stringify({
        patientName,
        consultationFee,
        medicineCharges,
        treatmentCharges
      })
    });
    document.getElementById("billingForm").reset();
    document.getElementById("billConsultation").value = "0";
    document.getElementById("billMedicine").value = "0";
    document.getElementById("billTreatment").value = "0";
    calculateBillTotal();
    await loadBills();
    await loadDashboard();
    showAlert(`Bill #${res.id} generated! Total Amount: $${Number(res.totalAmount).toFixed(2)}.`, "success");
  } catch (err) {
    showAlert(err.message, "error");
  }
}

async function deleteBillById(id) {
  if (!(await askConfirm(`Delete bill #${id}?`, "Delete Bill"))) return;
  try {
    await apiRequest(`/api/bills/${id}`, { method: "DELETE" });
    await loadBills();
    await loadDashboard();
    showAlert(`Bill #${id} deleted.`, "success");
  } catch (err) {
    showAlert(err.message, "error");
  }
}

// ============================================================================
// Patient Dashboard (Individual Logged-In Patient Portal)
// ============================================================================

function getLoggedInPatientRecord() {
  if (!state.currentUser || state.currentUser.role !== "patient") return null;
  if (state.currentUser.patientId) {
    const byId = state.patients.find((p) => p.id === state.currentUser.patientId);
    if (byId) return byId;
  }
  const target = (state.currentUser.fullName || "").trim().toLowerCase();
  return state.patients.find((p) => (p.name || "").trim().toLowerCase() === target) || null;
}

function renderPatientDashboard() {
  if (!state.currentUser || state.currentUser.role !== "patient") return;

  const patient = getLoggedInPatientRecord();
  const patientName = patient ? patient.name : state.currentUser.fullName;
  document.getElementById("patientPortalHeading").textContent = `Welcome, ${patientName}`;

  const profileBox = document.getElementById("portalPatientProfile");
  const recentApptsBody = document.getElementById("portalRecentAppointmentsBody");
  const apptsBody = document.getElementById("portalAppointmentsBody");
  const billsBody = document.getElementById("portalBillsBody");
  const doctorsBody = document.getElementById("portalDoctorsBody");

  // Available hospital doctors table with search & interactive "Book Visit" button
  const docQ = state.portalDoctorSearch.trim().toLowerCase();
  const filteredDoctors = state.doctors.filter((d) => {
    if (!docQ) return true;
    return (d.name || "").toLowerCase().includes(docQ) ||
      (d.doctorId || "").toLowerCase().includes(docQ) ||
      (d.specialization || "").toLowerCase().includes(docQ) ||
      (d.department || "").toLowerCase().includes(docQ);
  });
  document.getElementById("portalDoctorCount").textContent = `${filteredDoctors.length} of ${state.doctors.length} Doctor(s)`;

  if (!filteredDoctors.length) {
    doctorsBody.innerHTML = '<tr><td colspan="7" class="empty-cell">No matching doctors found.</td></tr>';
  } else {
    doctorsBody.innerHTML = filteredDoctors.map((d) => {
      const isAvail = d.availability !== "Not Available";
      return `
        <tr>
          <td><strong>${escapeHtml(d.doctorId)}</strong></td>
          <td>${escapeHtml(d.name)}</td>
          <td>${escapeHtml(d.specialization)}</td>
          <td>${escapeHtml(d.department)}</td>
          <td>${escapeHtml(d.phone)}</td>
          <td><span class="status-badge ${isAvail ? "status-Available" : "status-NotAvailable"}">${isAvail ? "Available" : "Not Available"}</span></td>
          <td>
            ${isAvail
              ? `<button type="button" class="btn btn-primary btn-sm" data-action="portal-pick-doctor" data-doctor-name="${escapeHtml(d.name)}">Book Visit</button>`
              : '<span class="unavailable-hint">Book Another Doctor</span>'}
          </td>
        </tr>
      `;
    }).join("");
  }

  const target = patientName.trim().toLowerCase();
  const myApptsAll = state.appointments.filter((a) => (a.patientName || "").trim().toLowerCase() === target);
  const apptQ = state.portalApptSearch.trim().toLowerCase();
  const myAppts = myApptsAll.filter((a) => {
    const matchesStatus = state.portalApptFilter === "all" || a.status === state.portalApptFilter;
    if (!matchesStatus) return false;
    if (!apptQ) return true;
    return (a.doctorName || "").toLowerCase().includes(apptQ) ||
      (a.date || "").toLowerCase().includes(apptQ);
  });
  document.getElementById("portalApptCount").textContent = `${myAppts.length} of ${myApptsAll.length} Appointment(s)`;

  const myBillsAll = state.bills.filter((b) => (b.patientName || "").trim().toLowerCase() === target);
  const billQ = state.portalBillSearch.trim().toLowerCase();
  const myBills = myBillsAll.filter((b) => {
    if (!billQ) return true;
    return String(b.id).includes(billQ) || (b.createdAt || "").toLowerCase().includes(billQ);
  });
  document.getElementById("portalBillCount").textContent = `${myBills.length} of ${myBillsAll.length} Bill(s)`;

  const scheduledCount = myApptsAll.filter((a) => a.status === "Scheduled").length;
  const completedCount = myApptsAll.filter((a) => a.status === "Completed").length;
  const totalAmount = myBillsAll.reduce((sum, b) => sum + (Number(b.totalAmount) || 0), 0);

  document.getElementById("ptStatScheduled").textContent = scheduledCount;
  document.getElementById("ptStatCompleted").textContent = completedCount;
  document.getElementById("ptStatBills").textContent = myBillsAll.length;
  document.getElementById("ptStatAmount").textContent = `$${totalAmount.toFixed(2)}`;

  if (patient) {
    profileBox.className = "patient-detail-box";
    profileBox.innerHTML = `
      <div class="patient-detail-info">
        <h4>My Profile: ${escapeHtml(patient.name)} (Patient ID #${patient.id})</h4>
        <p><strong>Age:</strong> ${patient.age} &bull; <strong>Gender:</strong> ${escapeHtml(patient.gender)} &bull; <strong>Blood Group:</strong> ${escapeHtml(patient.bloodGroup)} &bull; <strong>Phone:</strong> ${escapeHtml(patient.phone)}</p>
        <p><strong>Address:</strong> ${escapeHtml(patient.address)}</p>
      </div>
    `;
  } else {
    profileBox.className = "patient-detail-box hidden";
    profileBox.innerHTML = "";
  }

  // Recent appointments preview on Patient Dashboard overview
  if (!myApptsAll.length) {
    recentApptsBody.innerHTML = '<tr><td colspan="5" class="empty-cell">No appointments yet. Click "Book New Appointment" to schedule one!</td></tr>';
  } else {
    recentApptsBody.innerHTML = myApptsAll.slice(0, 5).map((a) => `
      <tr>
        <td>#${a.id}</td>
        <td>${escapeHtml(a.doctorName)}</td>
        <td>${escapeHtml(a.date)}</td>
        <td>${escapeHtml(a.time)}</td>
        <td><span class="status-badge status-${escapeHtml(a.status)}">${escapeHtml(a.status)}</span></td>
      </tr>
    `).join("");
  }

  if (!myAppts.length) {
    apptsBody.innerHTML = '<tr><td colspan="6" class="empty-cell">No matching appointments found.</td></tr>';
  } else {
    apptsBody.innerHTML = myAppts.map((a) => `
      <tr>
        <td>#${a.id}</td>
        <td>${escapeHtml(a.doctorName)}</td>
        <td>${escapeHtml(a.date)}</td>
        <td>${escapeHtml(a.time)}</td>
        <td><span class="status-badge status-${escapeHtml(a.status)}">${escapeHtml(a.status)}</span></td>
        <td>
          ${a.status === "Scheduled"
            ? `<button type="button" class="btn btn-warning btn-sm" data-action="portal-cancel-appt" data-id="${a.id}">Cancel</button>`
            : '<span class="hint-text">-</span>'}
        </td>
      </tr>
    `).join("");
  }

  if (!myBills.length) {
    billsBody.innerHTML = '<tr><td colspan="7" class="empty-cell">No matching bills found.</td></tr>';
  } else {
    billsBody.innerHTML = myBills.map((b) => `
      <tr>
        <td>#${b.id}</td>
        <td>${escapeHtml(b.createdAt || getTodayDate())}</td>
        <td>$${Number(b.consultationFee).toFixed(2)}</td>
        <td>$${Number(b.medicineCharges).toFixed(2)}</td>
        <td>$${Number(b.treatmentCharges).toFixed(2)}</td>
        <td><strong>$${Number(b.totalAmount).toFixed(2)}</strong></td>
        <td>
          <button type="button" class="btn btn-secondary btn-sm" data-action="portal-print-bill" data-id="${b.id}">Print Receipt</button>
        </td>
      </tr>
    `).join("");
  }
}

async function bookPortalAppointment(event) {
  event.preventDefault();
  if (!state.currentUser || state.currentUser.role !== "patient") return;

  const patient = getLoggedInPatientRecord();
  const patientName = patient ? patient.name : state.currentUser.fullName;
  const doctorName = document.getElementById("portalApptDoctor").value;
  const date = document.getElementById("portalApptDate").value;
  const time = document.getElementById("portalApptTime").value;

  if (!doctorName) {
    showAlert("Please choose a doctor.", "error");
    return;
  }
  if (!date || !time) {
    showAlert("Please select a preferred date and time.", "error");
    return;
  }

  try {
    await apiRequest("/api/appointments", {
      method: "POST",
      body: JSON.stringify({
        patientName,
        doctorName,
        date,
        time,
        status: "Scheduled"
      })
    });
    document.getElementById("portalApptForm").reset();
    document.getElementById("portalApptDate").value = getTodayDate();
    await loadAppointments();
    switchSection("patient-appointments");
    showAlert(`Appointment booked with ${doctorName}!`, "success");
  } catch (err) {
    showAlert(err.message, "error");
  }
}

// ============================================================================
// Event Listeners & Startup
// ============================================================================

document.addEventListener("DOMContentLoaded", async () => {
  // Password show/hide toggles
  const wirePasswordToggle = (btnId, inputId) => {
    const btn = document.getElementById(btnId);
    const input = document.getElementById(inputId);
    btn.addEventListener("click", () => {
      const showing = input.type === "text";
      input.type = showing ? "password" : "text";
      btn.textContent = showing ? "Show" : "Hide";
    });
  };
  wirePasswordToggle("toggleLoginPassword", "loginPassword");
  wirePasswordToggle("toggleRegPassword", "regPassword");

  // Login & Registration listeners
  document.querySelectorAll(".auth-tab").forEach((tab) => {
    tab.addEventListener("click", () => switchAuthTab(tab.dataset.authTab));
  });
  document.getElementById("loginForm").addEventListener("submit", handleLoginSubmit);
  document.getElementById("registerForm").addEventListener("submit", handleRegisterSubmit);
  document.getElementById("btnSidebarLogout").addEventListener("click", logoutUser);
  document.getElementById("btnTopLogout").addEventListener("click", logoutUser);

  // Sidebar & quick-jump navigation
  document.querySelectorAll(".nav-btn[data-section]").forEach((btn) => {
    btn.addEventListener("click", () => switchSection(btn.dataset.section));
  });

  document.querySelectorAll("[data-jump]").forEach((btn) => {
    btn.addEventListener("click", () => {
      switchSection(btn.dataset.jump);
      if (btn.dataset.focus) {
        setTimeout(() => {
          const el = document.getElementById(btn.dataset.focus);
          if (el) el.focus();
        }, 60);
      }
    });
  });

  document.getElementById("dashboardAppointmentsBody").addEventListener("click", (e) => {
    const btn = e.target.closest("button[data-action='dash-complete-appt']");
    if (!btn) return;
    updateAppointmentStatus(Number(btn.dataset.id), "Completed");
  });

  // Live search & filter pills for Patients, Doctors, Appointments, Bills
  document.getElementById("patientSearchInput").addEventListener("input", (e) => {
    state.patientSearch = e.target.value;
    renderPatientsTable();
  });
  document.getElementById("patientFilterPills").addEventListener("click", (e) => {
    const pill = e.target.closest("[data-patient-filter]");
    if (!pill) return;
    state.patientFilter = pill.dataset.patientFilter;
    document.querySelectorAll("#patientFilterPills .filter-pill").forEach((b) => {
      b.classList.toggle("active", b === pill);
    });
    renderPatientsTable();
  });

  document.getElementById("doctorSearchInput").addEventListener("input", (e) => {
    state.doctorSearch = e.target.value;
    renderDoctorsTable();
  });

  document.getElementById("apptSearchInput").addEventListener("input", (e) => {
    state.apptSearch = e.target.value;
    renderAppointmentsTable();
  });
  document.getElementById("apptFilterPills").addEventListener("click", (e) => {
    const pill = e.target.closest("[data-appt-filter]");
    if (!pill) return;
    state.apptFilter = pill.dataset.apptFilter;
    document.querySelectorAll("#apptFilterPills .filter-pill").forEach((b) => {
      b.classList.toggle("active", b === pill);
    });
    renderAppointmentsTable();
  });

  document.getElementById("billSearchInput").addEventListener("input", (e) => {
    state.billSearch = e.target.value;
    renderBillsTable();
  });

  document.getElementById("menuToggle").addEventListener("click", () => {
    document.getElementById("sidebar").classList.toggle("open");
  });

  document.getElementById("alertClose").addEventListener("click", hideAlert);

  // Patient buttons
  document.getElementById("btnAddPatient").addEventListener("click", addPatient);
  document.getElementById("btnViewPatients").addEventListener("click", async () => {
    await loadPatients(true);
    document.getElementById("patientsTableCard").scrollIntoView({ behavior: "smooth" });
  });
  document.getElementById("btnEditPatient").addEventListener("click", editPatient);
  document.getElementById("btnDeletePatient").addEventListener("click", () => {
    deletePatientById(state.selectedPatientId);
  });
  document.getElementById("btnClearPatient").addEventListener("click", clearPatientForm);

  document.getElementById("selectedPatientDetails").addEventListener("click", (e) => {
    const btn = e.target.closest("button[data-action='complete-patient-appt']");
    if (!btn) return;
    updateAppointmentStatus(Number(btn.dataset.apptId), "Completed");
  });

  document.getElementById("patientsTableBody").addEventListener("click", (e) => {
    const btn = e.target.closest("button[data-action]");
    if (btn) {
      const id = Number(btn.dataset.id);
      if (btn.dataset.action === "complete-patient-appt") {
        updateAppointmentStatus(Number(btn.dataset.apptId), "Completed");
      } else if (btn.dataset.action === "edit-patient") {
        const patient = state.patients.find((p) => p.id === id);
        if (patient) selectPatientForEdit(patient);
      } else if (btn.dataset.action === "delete-patient") {
        deletePatientById(id);
      }
      return;
    }

    const row = e.target.closest("tr[data-patient-id]");
    if (row) {
      const id = Number(row.dataset.patientId);
      const patient = state.patients.find((p) => p.id === id);
      if (patient) selectPatientForEdit(patient);
    }
  });

  // Doctor buttons
  document.getElementById("btnAddDoctor").addEventListener("click", addDoctor);
  document.getElementById("btnViewDoctors").addEventListener("click", async () => {
    await loadDoctors(true);
    document.getElementById("doctorsTableCard").scrollIntoView({ behavior: "smooth" });
  });
  document.getElementById("btnEditDoctor").addEventListener("click", editDoctor);
  document.getElementById("btnDeleteDoctor").addEventListener("click", () => {
    deleteDoctorById(state.selectedDoctorId);
  });
  document.getElementById("btnClearDoctor").addEventListener("click", clearDoctorForm);

  document.getElementById("doctorsTableBody").addEventListener("click", (e) => {
    const btn = e.target.closest("button[data-action]");
    if (btn) {
      const id = Number(btn.dataset.id);
      if (btn.dataset.action === "toggle-doctor-avail") {
        toggleDoctorAvailability(id);
      } else if (btn.dataset.action === "edit-doctor") {
        const doc = state.doctors.find((d) => d.id === id);
        if (doc) selectDoctorForEdit(doc);
      } else if (btn.dataset.action === "delete-doctor") {
        deleteDoctorById(id);
      }
      return;
    }

    const row = e.target.closest("tr[data-doctor-id]");
    if (row) {
      const id = Number(row.dataset.doctorId);
      const doc = state.doctors.find((d) => d.id === id);
      if (doc) selectDoctorForEdit(doc);
    }
  });

  // Appointment buttons
  document.getElementById("apptDate").value = getTodayDate();
  document.getElementById("appointmentForm").addEventListener("submit", bookAppointment);
  document.getElementById("btnViewAppointments").addEventListener("click", async () => {
    await loadAppointments(true);
    document.getElementById("appointmentsTableCard").scrollIntoView({ behavior: "smooth" });
  });
  document.getElementById("btnClearAppointment").addEventListener("click", () => {
    document.getElementById("appointmentForm").reset();
    document.getElementById("apptDate").value = getTodayDate();
    document.getElementById("apptStatus").value = "Scheduled";
  });

  document.getElementById("appointmentsTableBody").addEventListener("click", (e) => {
    const btn = e.target.closest("button[data-action]");
    if (!btn) return;
    const id = Number(btn.dataset.id);
    if (btn.dataset.action === "complete-appt") {
      updateAppointmentStatus(id, "Completed");
    } else if (btn.dataset.action === "cancel-appt") {
      updateAppointmentStatus(id, "Cancelled");
    } else if (btn.dataset.action === "delete-appt") {
      deleteAppointmentById(id);
    }
  });

  // Fixed hospital name, billing auto-calculation & print buttons
  localStorage.removeItem("easycare_hospital_name");
  document.getElementById("hospitalNameInput").value = FIXED_HOSPITAL_NAME;
  document.getElementById("billPatient").addEventListener("change", renderLiveBillPreview);

  ["billConsultation", "billMedicine", "billTreatment"].forEach((id) => {
    document.getElementById(id).addEventListener("input", calculateBillTotal);
  });
  document.getElementById("billingForm").addEventListener("submit", generateBill);
  document.getElementById("btnViewBills").addEventListener("click", async () => {
    await loadBills(true);
    document.getElementById("billsTableCard").scrollIntoView({ behavior: "smooth" });
  });
  document.getElementById("btnPrintAllBills").addEventListener("click", openPrintAllBills);
  document.getElementById("btnClearBill").addEventListener("click", () => {
    const currentHospital = getHospitalName();
    document.getElementById("billingForm").reset();
    document.getElementById("hospitalNameInput").value = currentHospital;
    document.getElementById("billConsultation").value = "0";
    document.getElementById("billMedicine").value = "0";
    document.getElementById("billTreatment").value = "0";
    calculateBillTotal();
  });

  document.getElementById("billsTableBody").addEventListener("click", (e) => {
    const btn = e.target.closest("button[data-action]");
    if (!btn) return;
    const id = Number(btn.dataset.id);
    if (btn.dataset.action === "print-bill") {
      openPrintSingleBill(id);
    } else if (btn.dataset.action === "delete-bill") {
      deleteBillById(id);
    }
  });

  document.getElementById("btnPrintNow").addEventListener("click", () => window.print());
  document.getElementById("btnClosePrint").addEventListener("click", closePrintModal);
  document.getElementById("printModal").addEventListener("click", (e) => {
    if (e.target.id === "printModal") closePrintModal();
  });

  // Patient Dashboard (Individual Patient Portal) events
  document.getElementById("portalApptDate").value = getTodayDate();
  document.getElementById("portalApptForm").addEventListener("submit", bookPortalAppointment);

  document.getElementById("portalApptSearchInput").addEventListener("input", (e) => {
    state.portalApptSearch = e.target.value;
    renderPatientDashboard();
  });
  document.getElementById("portalBillSearchInput").addEventListener("input", (e) => {
    state.portalBillSearch = e.target.value;
    renderPatientDashboard();
  });
  document.getElementById("portalDoctorSearchInput").addEventListener("input", (e) => {
    state.portalDoctorSearch = e.target.value;
    renderPatientDashboard();
  });

  document.getElementById("portalApptFilterPills").addEventListener("click", (e) => {
    const pill = e.target.closest("[data-portal-appt-filter]");
    if (!pill) return;
    state.portalApptFilter = pill.dataset.portalApptFilter;
    document.querySelectorAll("#portalApptFilterPills .filter-pill").forEach((b) => {
      b.classList.toggle("active", b === pill);
    });
    renderPatientDashboard();
  });

  document.getElementById("portalDoctorsBody").addEventListener("click", (e) => {
    const btn = e.target.closest("button[data-action='portal-pick-doctor']");
    if (!btn) return;
    switchSection("patient-book");
    const doctorSelect = document.getElementById("portalApptDoctor");
    doctorSelect.value = btn.dataset.doctorName;
    document.getElementById("portalApptDate").focus();
    showAlert(`Selected ${btn.dataset.doctorName}. Choose your date & time to book.`, "info");
  });

  document.getElementById("portalAppointmentsBody").addEventListener("click", async (e) => {
    const btn = e.target.closest("button[data-action='portal-cancel-appt']");
    if (!btn) return;
    const id = Number(btn.dataset.id);
    if (await askConfirm(`Cancel appointment #${id}?`, "Cancel Appointment", "Yes, Cancel")) {
      updateAppointmentStatus(id, "Cancelled");
    }
  });

  document.getElementById("portalBillsBody").addEventListener("click", (e) => {
    const btn = e.target.closest("button[data-action='portal-print-bill']");
    if (!btn) return;
    openPrintSingleBill(Number(btn.dataset.id));
  });

  // Restore saved individual login session if present, else show login screen
  const savedUserRaw = localStorage.getItem("easycare_user");
  if (savedUserRaw) {
    try {
      const savedUser = JSON.parse(savedUserRaw);
      if (savedUser && savedUser.username && savedUser.role) {
        await enterAuthenticatedPortal(savedUser);
        return;
      }
    } catch (_) {
      localStorage.removeItem("easycare_user");
    }
  }
  switchAuthTab("patient-login");
});
