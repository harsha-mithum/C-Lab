# Hospital Patient and Appointment Management System

> **Source:** [hospital_management.c](./hospital_management.c) (2,589 lines) · **Tutorial:** [TUTORIAL.md](./TUTORIAL.md) · **Monorepo Index:** [C-Lab](../README.md)

A standalone C11 console application for managing hospital patient registrations, doctor rosters, department-based appointment scheduling with emergency priority preemption, treatment completion, itemized medical billing, statistics, and text file persistence.

---

## Scenario

A private multi-specialty hospital runs five busy outpatient departments—General Medicine, Pediatrics, Cardiology, Dental, and Orthopedics—each with strict daily doctor capacities and consultation fees. Receptionists must prevent doctor and patient time conflicts, accommodate urgent **Emergency** patients immediately by shifting lower-priority appointments into the next open 30-minute slot, record clinical diagnoses and prescriptions upon treatment completion, apply patient-category discounts (VIP 20%, Staff 30%, Regular 5%), and preserve complete treatment and billing histories across restarts.

---

## User Stories

- **As a Hospital Receptionist**, I want to register patients and doctors and book, reschedule, or cancel appointments while blocking doctor and patient time overlaps, so that clinic schedules never double-book.
- **As a Triage Nurse**, I want **Emergency** appointments to take highest priority (`Emergency > VIP > Staff > Regular`) and automatically shift a lower-priority booking to the next free 30-minute slot if needed, so that urgent cases are seen without delay.
- **As an Attending Doctor**, I want to record diagnosis, prescription, and treatment charges upon completing an appointment, so that the patient's medical record and itemized bill are generated together.
- **As a Hospital Administrator**, I want real-time department-wise patient counts, daily scheduled/cancelled appointment totals, and daily/all-time revenue reports, so that I can track clinic utilization and billing accurately.

---

## System Configuration

### Departments, Daily Capacities & Consultation Fees

| Department | Daily Appointment Capacity | Consultation Fee (Rs.) |
| :--- | :---: | :---: |
| General Medicine | 20 | 1,500.00 |
| Pediatrics | 15 | 2,000.00 |
| Cardiology | 10 | 3,500.00 |
| Dental | 12 | 2,500.00 |
| Orthopedics | 10 | 3,000.00 |

### Patient Categories, Priority & Discounts

Priority order: **`Emergency > VIP > Staff > Regular`**

| Patient Category | Priority Rank | Discount |
| :--- | :---: | :---: |
| Emergency | 1 (Highest) | 0% |
| VIP | 2 | 20% |
| Staff | 3 | 30% |
| Regular | 4 (Lowest) | 5% |

---

## Main Menu & Operations

```text
HOSPITAL MANAGEMENT SYSTEM
==========================

1. Register Patient
2. Register Doctor
3. View Doctors
4. Book Appointment
5. Cancel Appointment
6. Reschedule Appointment
7. Complete Treatment
8. Search Patient
9. View Statistics
10. Exit
```

- **Register Patient / Register Doctor:** Registers patients (`P001`, age, gender, phone, category) and doctors (`D001`, department, qualification, phone, daily capacity, consultation fee) with duplicate ID checks.
- **View Doctors:** Lists registered doctors with department, consultation fee, availability status, and remaining daily appointment capacity.
- **Book Appointment:** Schedules appointments with conflict detection; supports **Emergency priority preemption** by automatically shifting a lower-priority appointment to the next free 30-minute slot (`SLOT_STEP_MINUTES = 30`, up to `23:30`).
- **Cancel / Reschedule Appointment:** Cancels scheduled appointments or moves them to a new date/time while re-validating doctor and patient availability and daily capacity.
- **Complete Treatment:** Records diagnosis, prescription, and treatment charge, marks the appointment `COMPLETED`, calculates the discounted medical bill, and appends both treatment and billing records.
- **Search Patient:** Displays patient profile alongside full appointment, treatment, and billing history.
- **View Statistics:** Summarizes registered patients, doctors, daily scheduled/cancelled/completed appointments, department-wise patient counts, and daily/total hospital revenue.

---

## Business Rules & Billing Formulas

- **No Doctor Double-Booking:** A doctor cannot hold two active appointments on the same date and time slot.
- **No Patient Overlap:** A patient cannot hold two active appointments at the same date and time.
- **Daily Capacity Enforcement:** Non-emergency bookings cannot exceed a doctor's configured daily appointment limit (defaulting to the department capacity).
- **Emergency Priority:** Emergency patients receive highest priority and can preempt lower-priority appointments in occupied slots (auto-shifting the displaced booking to the next available 30-minute slot).
- **Medical Billing:**
  - `Gross Amount = Consultation Fee + Treatment Charge`
  - `Discount = Gross Amount * (Discount % / 100)`
  - `Final Payable = Gross Amount - Discount`

---

## Data Models

- **Enums:** `Department`, `PatientCategory`, `AppointmentStatus`
- **Structs:** `Patient`, `Doctor`, `Appointment`, `Treatment`, `HospitalBill`

---

## Data Persistence & File Formats

| File | Update Strategy | Record Schema |
| :--- | :--- | :--- |
| `patients.txt` | Atomic rewrite (`.tmp` → `rename`) | `PatientID\|Name\|Age\|Gender\|Phone\|Category` |
| `doctors.txt` | Atomic rewrite (`.tmp` → `rename`) | `DoctorID\|Name\|Department\|Qualification\|Phone\|DailyCapacity\|ConsultationFee\|Available` |
| `appointments.txt` | Atomic rewrite (`.tmp` → `rename`) | `AppointmentID\|PatientID\|DoctorID\|Department\|Date\|Time\|Priority\|ConsultationFee\|Status\|Notes` |
| `treatments.txt` | **Append-only** (`"a"` mode) | `TreatmentID\|AppointmentID\|PatientID\|DoctorID\|Department\|CompletionDate\|Diagnosis\|Prescription\|TreatmentCharge` |
| `hospital_bills.txt` | **Append-only** (`"a"` mode) | `BillID\|AppointmentID\|TreatmentID\|PatientID\|PatientCategory\|DoctorID\|Department\|BillDate\|ConsultationFee\|TreatmentCharge\|GrossAmount\|DiscountRate\|DiscountAmount\|FinalAmount` |

---

## Build & Run

### Windows (PowerShell + MinGW GCC)

```powershell
cd 07-hospital-management
gcc -Wall -Wextra -Wpedantic -std=c11 -o hospital_management.exe hospital_management.c
.\hospital_management.exe
```

### Linux / macOS (GCC)

```bash
cd 07-hospital-management
gcc -Wall -Wextra -Wpedantic -std=c11 -o hospital_management hospital_management.c
./hospital_management
```

---

## Verification Checklist

1. Register patients (Emergency, VIP, Staff, Regular) and doctors across departments.
2. Book an appointment, then attempt a conflicting doctor slot and conflicting patient slot to verify rejection.
3. Book an **Emergency** appointment in an occupied slot to verify priority preemption and slot shifting.
4. Reschedule and cancel appointments, complete a treatment to generate an itemized bill, and verify `treatments.txt` and `hospital_bills.txt` persist across program restarts.

---

## Further Reading

- **[TUTORIAL.md](./TUTORIAL.md)** — Full step-by-step code walkthrough covering scheduling, emergency preemption, billing, and design Q&A.
- **[PRACTICE_GUIDE.md](../PRACTICE_GUIDE.md)** — Shared C architecture patterns and file-handling reference across the monorepo.
