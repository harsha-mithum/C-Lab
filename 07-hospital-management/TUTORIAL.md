# Step-by-Step Tutorial: Building the Hospital Patient & Appointment Management System in C

This tutorial walks step by step through [hospital_management.c](./hospital_management.c) — a standalone **Hospital Patient and Appointment Management System** in C.

> **Scenario:** A private multi-specialty hospital with five clinical departments (General Medicine, Pediatrics, Cardiology, Dental, Orthopedics) needs a reception and billing system to register patients and doctors, prevent doctor or patient double-bookings, automatically accommodate Emergency appointments by shifting lower-priority bookings, record treatment outcomes, and generate discounted medical bills with full persistence.

By the end of this guide, you will understand how every module of the program works, why each design decision was made, how all business rules and file persistence mechanisms operate, and how to compile and test every scenario.

---

## Architecture Overview

The program is organized into a clean, 12-section modular C architecture:

```mermaid
flowchart TD
    Startup["1. Startup: loadAllData()"] --> FilesIn["Reads patients.txt, doctors.txt,<br/>appointments.txt, treatments.txt, hospital_bills.txt"]
    FilesIn --> Memory["In-Memory Arrays of Structs<br/>patients[], doctors[], appointments[], treatments[], bills[]"]
    Memory --> Menu["Main Menu Loop (Options 1-10)"]
    Menu --> Ops["Core Operations<br/>Register / View Doctors / Book / Cancel / Reschedule / Complete / Search / Stats"]
    Ops --> Rules["Business Rule Guards<br/>Doctor Slot Conflict, Patient Slot Conflict,<br/>Daily Capacity Cap, Emergency Priority & Waitlist"]
    Rules --> StateSave["Atomic State Save (.tmp -> rename)<br/>patients.txt, doctors.txt, appointments.txt"]
    Rules --> HistAppend["Append-Only Logs ('a' mode)<br/>treatments.txt, hospital_bills.txt"]
    Menu -->|Option 10: Exit| ExitSave["saveAllStateData() & Exit"]
```

### Section Map of `hospital_management.c`

| Section | Lines | Purpose |
| :--- | :---: | :--- |
| 1. Constants & Configuration | 40–80 | Department capacities, consultation fees, discount rates, file names |
| 2. Enumerations & Structures | 81–168 | Domain models (`Patient`, `Doctor`, `Appointment`, `Treatment`, `HospitalBill`) |
| 3. Global State Arrays | 169–193 | In-memory record arrays, record counters, auto-ID sequence counters |
| 4. Function Declarations | 194–291 | Forward prototypes for all utilities, persistence, and menu functions |
| 5. Conversion & Configuration Helpers | 292–387 | Enum-to-string converters, department fees/capacities, priority/discounts |
| 6. String, Date & Time Utilities | 388–513 | Case-insensitive matching, pipe splitting, `YYYY-MM-DD` & `HH:MM` parsing |
| 7. Safe Console Input Utilities | 514–708 | Buffer-safe line input, numeric range checks, phone/date/time validation |
| 8. Lookup & Business Rule Helpers | 709–937 | Conflict detection, daily load checks, Emergency preemption, waitlist promotion |
| 9. File Loading & Saving Functions | 938–1366 | Startup loading, atomic `.tmp` saves, append-only treatment & bill history |
| 10. Display Helpers | 1367–1479 | Department table, priority-sorted doctor schedules, formatted bill receipts |
| 11. Core Menu Operations | 1480–2541 | All 10 menu operations, full patient history search, daily & all-time statistics |
| 12. Main Function | 2542–2589 | Application entry point, startup restore banner, EOF-safe menu loop |

---

## Step 1: Headers, Constants, and Hospital Configuration (Lines 34–80)

All hospital configuration values are centralized as named `#define` constants at the top of the file—no magic numbers are buried inside functions:

```c
#include <ctype.h>   /* isspace(), isdigit(), tolower() for validation & matching */
#include <stdio.h>   /* FILE, fopen, fgets, fprintf, sscanf, printf */
#include <stdlib.h>  /* strtol(), strtod(), atoi() for safe numeric parsing */
#include <string.h>  /* strcmp, strcpy, strlen, strchr, memmove, memset */
#include <time.h>    /* time(), localtime() for default current date */
```

Key hospital configuration constants:

| Department | Daily Capacity Constant | Capacity | Fee Constant | Consultation Fee (Rs.) |
| :--- | :--- | :---: | :--- | :---: |
| General Medicine | `CAP_GENERAL_MEDICINE` | 20 | `FEE_GENERAL_MEDICINE` | 1,500.00 |
| Pediatrics | `CAP_PEDIATRICS` | 15 | `FEE_PEDIATRICS` | 2,000.00 |
| Cardiology | `CAP_CARDIOLOGY` | 10 | `FEE_CARDIOLOGY` | 3,500.00 |
| Dental | `CAP_DENTAL` | 12 | `FEE_DENTAL` | 2,500.00 |
| Orthopedics | `CAP_ORTHOPEDICS` | 10 | `FEE_ORTHOPEDICS` | 3,000.00 |

Patient discount constants:
- `DISCOUNT_EMERGENCY 0.0` (0%)
- `DISCOUNT_VIP 20.0` (20%)
- `DISCOUNT_STAFF 30.0` (30%)
- `DISCOUNT_REGULAR 5.0` (5%)

Data file constants:
- `patients.txt`, `doctors.txt`, `appointments.txt`, `treatments.txt`, `hospital_bills.txt`

> **Why this matters:** If hospital administration changes Cardiology's daily capacity or the Staff discount rate, you update a single `#define` line and recompile.

---

## Step 2: Modeling Entities with `enum` and `struct` (Lines 81–168)

### 2.1 Enumerations (`typedef enum`)

Enumerations replace fragile string/integer literals with compile-time constants:

```c
typedef enum {
    PAT_EMERGENCY = 0, /* Priority 0 (Highest),  0% discount */
    PAT_VIP = 1,       /* Priority 1,           20% discount */
    PAT_STAFF = 2,     /* Priority 2,           30% discount */
    PAT_REGULAR = 3    /* Priority 3 (Lowest),   5% discount */
} PatientCategory;
```

Because the integer values `0, 1, 2, 3` directly encode the hospital priority rule **`Emergency > VIP > Staff > Regular`** (smaller rank = higher priority), both preemption checks (`existing->priorityRank <= requesterPrio`) and waitlist promotions (`for (int prio = 0; prio < NUM_PATIENT_CATEGORIES; prio++)`) become clean and bug-free.

The other enums model:
- `Department`: `DEPT_GENERAL_MEDICINE`, `DEPT_PEDIATRICS`, `DEPT_CARDIOLOGY`, `DEPT_DENTAL`, `DEPT_ORTHOPEDICS`
- `AppointmentStatus`: `APT_SCHEDULED`, `APT_COMPLETED`, `APT_CANCELLED`, `APT_WAITLISTED`

### 2.2 Structures (`typedef struct`)

Five structures model the hospital's domain entities:

1. **`Patient`** — `patientId`, `name`, `age`, `gender`, `phone`, `category`.
2. **`Doctor`** — `doctorId`, `name`, `department`, `qualification`, `phone`, `dailyCapacity`, `consultationFee`, `available`.
3. **`Appointment`** — `appointmentId`, `patientId`, `doctorId`, `department`, `date` (`YYYY-MM-DD`), `timeSlot` (`HH:MM`), `priorityRank`, `consultationFee`, `status`, `notes`.
4. **`Treatment`** — Immutable medical record storing `treatmentId`, `appointmentId`, `patientId`, `doctorId`, `department`, `completionDate`, `diagnosis`, `prescription`, and `treatmentCharge`.
5. **`HospitalBill`** — Immutable billing record storing `billId`, `appointmentId`, `treatmentId`, `patientId`, `patientCategory`, `doctorId`, `department`, `billDate`, `consultationFee`, `treatmentCharge`, `grossAmount`, `discountRate`, `discountAmount`, and `finalAmount`.

---

## Step 3: In-Memory State Arrays & ID Sequences (Lines 169–193)

```c
static Patient patients[MAX_PATIENTS];
static int patientCount = 0;

static Doctor doctors[MAX_DOCTORS];
static int doctorCount = 0;

static Appointment appointments[MAX_APPOINTMENTS];
static int appointmentCount = 0;

static Treatment treatments[MAX_TREATMENTS];
static int treatmentCount = 0;

static HospitalBill bills[MAX_BILLS];
static int billCount = 0;

static int nextPatientSeq = 1;
static int nextDoctorSeq = 1;
static int nextAppointmentSeq = 1;
static int nextTreatmentSeq = 1;
static int nextBillSeq = 1;
```

- Every entity array is paired with a `*Count` variable.
- Five sequence counters generate clean IDs (`P001`, `D001`, `APT0001`, `TRT0001`, `BILL0001`). On startup, each loader scans existing IDs and advances its sequence counter past the highest stored number so restarting the program never produces ID collisions.

---

## Step 4: Conversion & Configuration Helpers (Lines 292–387)

Data files store human-readable text (`Cardiology`, `Emergency`, `SCHEDULED`), while the program operates on enums in memory. Section 5 provides safe bidirectional helpers:
- `departmentToStr()` / `strToDepartment()`, `getDepartmentDailyCapacity()`, `getDepartmentConsultationFee()`
- `patientCategoryToStr()` / `strToPatientCategory()`, `getPatientDiscountRate()`, `getPatientPriorityRank()`
- `appointmentStatusToStr()` / `strToAppointmentStatus()`

Every `strTo*()` function matches case-insensitively and returns `1` on success or `0` on unrecognized input, preventing malformed file lines from corrupting state.

---

## Step 5: String, Date, Time, and Pipe-Field Utilities (Lines 388–513)

1. **Case-Insensitive Matching (`equalsIgnoreCase`, `containsIgnoreCase`):**
   Allows users to type `p001` or `P001`, `apt0001` or `APT0001`, and search partial patient names regardless of capitalization.
2. **Safe Pipe Field Splitting (`splitPipeFields`):**
   Unlike `sscanf("%[^|]|...")`—which fails if an optional field such as `notes` is empty (`||`)—`splitPipeFields()` splits a line in place at every `|` delimiter, safely preserving empty fields and spaces inside names, diagnoses, and prescriptions.
3. **Pure-C Calendar & 24-Hour Time Validation (`parseDate`, `parseTimeSlot`):**
   - `parseDate()` validates exact `YYYY-MM-DD` format with leap-year checking (`isLeapYear`, `daysInMonth`), rejecting impossible dates like `2026-02-30` or `2026-13-01`.
   - `parseTimeSlot()` validates exact 24-hour `HH:MM` slots (`00:00` to `23:59`).
   - `timeSlotToMinutes()` and `minutesToTimeSlot()` convert slots to and from integer minutes so Emergency priority shifting can step cleanly in 30-minute increments (`SLOT_STEP_MINUTES = 30`).

---

## Step 6: Bulletproof Console Input Utilities (Lines 514–708)

Raw `scanf()` fails badly on invalid input (leaving stray characters or `\n` in `stdin`). Section 7 replaces all `scanf()` prompts with `fgets()`-based validators:

- **`readLine()`:** Reads a complete line safely, trims `\n`, and flushes overflow characters from `stdin`.
- **`readIntInRange()`:** Parses integers via `strtol()`, verifying `*endPtr == '\0'` (rejects inputs like `4abc`) and bounds `[minVal, maxVal]`. Returns `-1` cleanly on `EOF`.
- **`readDoubleInRange()`:** Parses monetary charges via `strtod()`, rejecting negative or non-numeric amounts.
- **`readValidatedString()`:** Blocks empty strings (unless `allowEmpty` is set), blocks the `|` delimiter so user text can never break file storage, and enforces buffer length limits.
- **`readValidatedPhone()`:** Ensures phone numbers contain only digits, `+`, `-`, or spaces with 7–15 digits.
- **`readValidDate()` & `readValidTimeSlot()`:** Loop until valid calendar dates (with Enter-for-default support) and 24-hour `HH:MM` times are entered.

---

## Step 7: Business Rules Engine & Priority Helpers (Lines 709–937)

All four core scheduling business rules are implemented as dedicated helper functions reused by both booking and rescheduling:

1. **Doctor Time-Slot Conflict Prevention (`findDoctorSlotConflict`):**
   Checks whether a doctor already has a `SCHEDULED` appointment on the exact same `date` and `timeSlot` (supporting `ignoreAptIndex` during rescheduling so an appointment does not conflict with itself).
2. **Patient Time-Slot Conflict Prevention (`findPatientSlotConflict`):**
   Checks whether a patient already has a `SCHEDULED` appointment with *any* doctor on the same `date` and `timeSlot`.
3. **Daily Appointment Capacity Enforcement (`countDoctorDailyLoad`):**
   Counts all `SCHEDULED` and `COMPLETED` appointments for a doctor on a given date.
   > **Design Note:** Both `SCHEDULED` and `COMPLETED` appointments count toward daily capacity (a doctor who already treated a patient at 09:00 used one of their daily slots), whereas `CANCELLED` and `WAITLISTED` appointments do not.
4. **Emergency Priority Allocation (`findNextAvailableSlotForShift`, `findLowestPriorityPreemptableAppointment`, `promoteWaitlistedAppointments`):**
   - **Time-slot collision (spare capacity available):** If an **Emergency** patient requests a slot occupied by a lower-priority patient (`VIP`, `Staff`, or `Regular`—never another `Emergency`), the displaced appointment is automatically shifted forward to the next 30-minute slot free for both that doctor and that patient (or `WAITLISTED` if no same-day slot is free), and the Emergency patient gets the requested time immediately.
   - **Doctor at full daily capacity (`used == dailyCapacity`):**
     - For an **Emergency** patient: `findLowestPriorityPreemptableAppointment()` locates the lowest-priority `SCHEDULED` non-Emergency appointment (`Regular` → `Staff` → `VIP`, latest slot first) and moves it to `WAITLISTED`, strictly preserving `used <= dailyCapacity` while admitting the Emergency patient.
     - For non-Emergency patients: booking is rejected with a clear `Capacity Reached` message, and the user may optionally add the request to the **Priority Waitlist** (`WAITLISTED`).
   - **Automatic Waitlist Promotion:** Whenever a `SCHEDULED` appointment is cancelled or rescheduled off a doctor/date, `promoteWaitlistedAppointments()` scans `WAITLISTED` appointments for that doctor/date in strict priority order **`Emergency → VIP → Staff → Regular`** (FIFO within the same tier) and promotes the highest-priority eligible appointment automatically.

---

## Step 8: Text File Persistence Layer (Lines 938–1366)

### 8.1 Pipe-Delimited (`|`) File Schemas

Every file begins with a `#` header comment (skipped on load) and uses `|` as its delimiter:

| File | Mode | Update Strategy | Record Format |
| :--- | :---: | :--- | :--- |
| `patients.txt` | `"r"` / `"w"` | Atomic `.tmp` + `remove()` + `rename()` | `PatientID\|Name\|Age\|Gender\|Phone\|Category` |
| `doctors.txt` | `"r"` / `"w"` | Atomic `.tmp` + `remove()` + `rename()` | `DoctorID\|Name\|Department\|Qualification\|Phone\|DailyCapacity\|ConsultationFee\|Available` |
| `appointments.txt` | `"r"` / `"w"` | Atomic `.tmp` + `remove()` + `rename()` | `AptID\|PatID\|DocID\|Dept\|Date\|Time\|Priority\|ConsultFee\|Status\|Notes` |
| `treatments.txt` | `"r"` / `"a"` | **Append-only** (never overwritten) | `TrtID\|AptID\|PatID\|DocID\|Dept\|Date\|Diagnosis\|Prescription\|TreatCharge` |
| `hospital_bills.txt` | `"r"` / `"a"` | **Append-only** (never overwritten) | `BillID\|AptID\|TrtID\|PatID\|PatCat\|DocID\|Dept\|Date\|Consult\|Treat\|Gross\|DiscRate\|DiscAmt\|Final` |

### 8.2 Why Atomic Writes for State Files and Append-Only for History Files?

1. **State Files (`patients.txt`, `doctors.txt`, `appointments.txt`):**
   Appointment records change state over their lifecycle (`SCHEDULED` → `COMPLETED` or `CANCELLED`, or rescheduled time slots), while still preserving completed and cancelled records in the file. Writing to a temporary file (`*.tmp`), checking `ferror(fp)`, closing, calling `remove(target)`, and calling `rename(tmp, target)` prevents file corruption on write errors and works reliably on Windows/MinGW (where `rename()` requires removing the existing target first).
2. **History Files (`treatments.txt`, `hospital_bills.txt`):**
   Medical treatment records and financial bills are permanent historical logs. `appendTreatmentRecord()` and `appendBillRecord()` always open their files in `"a"` (append) mode and automatically write the header line only if the file is new or empty. Exiting the program via `saveAllStateData()` deliberately **never** overwrites `treatments.txt` or `hospital_bills.txt`.

---

## Step 9: Appointment Lifecycle & The 10 Menu Operations (Lines 1480–2541)

### Appointment State Machine

```mermaid
stateDiagram-v2
    [*] --> SCHEDULED: Book Appointment (Slot Free / Emergency Preempts)
    [*] --> WAITLISTED: Book Appointment (Capacity Full & Joins Waitlist)
    SCHEDULED --> SCHEDULED: Reschedule or Emergency Time-Slot Shift
    SCHEDULED --> WAITLISTED: Preempted by Emergency (Capacity Full)
    WAITLISTED --> SCHEDULED: Priority Promotion on Cancel/Reschedule
    WAITLISTED --> CANCELLED: Cancel Appointment
    SCHEDULED --> CANCELLED: Cancel Appointment (+ Auto-Promote Waitlist)
    SCHEDULED --> COMPLETED: Complete Treatment (+ Append Treatment & Bill)
    CANCELLED --> [*]
    COMPLETED --> [*]
```

### Menu-by-Menu Walkthrough

1. **`1. Register Patient` (`registerPatient`, line 1485):**
   Accepts a custom unique Patient ID (or press Enter to auto-generate `P001`, `P002`, ...), validates name, age (`0–130`), gender, phone, and category (`Emergency`, `VIP`, `Staff`, `Regular`), and saves immediately to `patients.txt`.
2. **`2. Register Doctor` (`registerDoctor`, line 1557):**
   Accepts a unique Doctor ID (or Enter for `D001`, ...), name, department (`1–5`, automatically assigning the department's daily appointment capacity and consultation fee), qualification, and phone; saves immediately to `doctors.txt`.
3. **`3. View Doctors` (`viewDoctors`, line 1621):**
   Displays the hospital department configuration table, prompts for a target date (default: today) and optional department filter (`0 = All`, `1–5`), and shows each doctor's fee, live `Slots Used / Daily Capacity`, and status (`Available`, `Full`, or `Unavailable`).
4. **`4. Book Appointment` (`bookAppointment`, line 1678):**
   Verifies patient and doctor, displays the doctor's priority-sorted schedule for that date (`printDoctorScheduleForDate`), enforces patient conflict, doctor conflict, daily capacity, and Emergency priority preemption/waitlisting, and saves immediately to `appointments.txt`.
5. **`5. Cancel Appointment` (`cancelAppointment`, line 1882):**
   Allows cancelling `SCHEDULED` or `WAITLISTED` appointments (blocking cancellation of already `COMPLETED` or `CANCELLED` ones), records an optional reason, triggers `promoteWaitlistedAppointments()` if a scheduled slot was freed, and updates `appointments.txt`.
6. **`6. Reschedule Appointment` (`rescheduleAppointment`, line 1940):**
   Allows changing doctor, date, and/or time slot for any `SCHEDULED` or `WAITLISTED` appointment while re-validating all conflict, capacity, and Emergency priority rules. Promotes waitlisted appointments on the vacated doctor/date when applicable.
7. **`7. Complete Treatment` (`completeTreatment`, line 2091):**
   Lists currently `SCHEDULED` appointments, captures completion date, diagnosis, prescription, and additional treatment/lab charges, transitions the appointment to `COMPLETED`, and calculates the hospital bill:
   $$\text{Gross Total} = \text{Consultation Fee} + \text{Treatment Charge}$$
   $$\text{Discount Amount} = \text{Gross Total} \times \frac{\text{Discount \%}}{100}$$
   $$\text{Final Payable} = \text{Gross Total} - \text{Discount Amount}$$
   Appends records to `treatments.txt` and `hospital_bills.txt`, saves `appointments.txt`, and prints a formatted **Hospital Bill Receipt**.
8. **`8. Search Patient` (`searchPatientMenu`, line 2317):**
   Provides a 3-option sub-menu:
   - Search by Patient ID → full profile + all appointments + all treatment records + complete billing history & total billed (`displayPatientFullHistory`)
   - Search by Patient Name (case-insensitive substring search)
   - List All Registered Patients (`listAllPatients`)
9. **`9. View Statistics` (`viewStatistics`, line 2370):**
   Prompts for a date (default: today) and displays:
   - Total registered patients (with breakdown across `Emergency`, `VIP`, `Staff`, `Regular`)
   - Total registered doctors (available vs. unavailable)
   - Daily & overall appointment counts (`Scheduled`, `Completed`, `Cancelled`, `Waitlisted`)
   - Daily & all-time cancelled appointment counts
   - Total daily revenue & cumulative all-time revenue (consultation fees, treatment charges, discounts, net revenue)
   - Department-wise summary table (doctors, daily & all-time unique patient counts, appointments, daily & all-time revenue)
   - All-time revenue breakdown by patient category
10. **`10. Exit` (`main`, line 2576):**
    Calls `saveAllStateData()` to save `patients.txt`, `doctors.txt`, and `appointments.txt` while preserving append-only history in `treatments.txt` and `hospital_bills.txt`.

---

## Step 10: Program Entry Point (`main`, Lines 2546–2589)

```c
int main(void) {
    loadAllData();
    /* Print startup banner with restored record counts */
    ...
    do {
        displayMainMenu();
        choice = readIntInRange("\nEnter your choice (1-10): ", 1, 10);
        if (choice == -1) {
            saveAllStateData();
            break;
        }
        switch (choice) {
            /* Dispatch options 1..10 */
        }
    } while (choice != 10);
    return 0;
}
```

- Every mutating action saves immediately **and** Option 10 saves again at exit, protecting data against unexpected termination and ensuring clean shutdown persistence.
- Checking `choice == -1` ensures clean shutdown even when input is piped from a test file or terminated via `EOF`.

---

## Step 11: Compiling, Running, and End-to-End Testing

### 11.1 Compile with Strict Warnings (Windows PowerShell + MinGW GCC)

```powershell
cd "07-hospital-management"
gcc -Wall -Wextra -Werror -std=c11 -O2 hospital_management.c -o hospital_management.exe
```

Expected result: **0 warnings, 0 errors**.

### 11.2 Run the Application

```powershell
.\hospital_management.exe
```

### 11.3 Recommended End-to-End Test Walkthrough

Run through the following workflow to verify every scheduling, emergency preemption, billing, and persistence scenario:

1. **Patient & Doctor Registration (Options 1 & 2):**
   Register patients across all 4 tiers (`P001` Regular, `P002` VIP, `P003` Staff, `P004` Emergency) and doctors across departments (`D001` General Medicine, `D002` Pediatrics, `D003` Cardiology, `D004` Dental, `D005` Orthopedics). Also attempt a duplicate ID (`P001`) to demonstrate validation.
2. **View Available Doctors (Option 3):**
   Display all doctors for `2026-12-10` showing department daily capacities, consultation fees, and `Slots Used`.
3. **Appointment Conflict Prevention (Option 4):**
   - Book `P001` (Regular) with `D003` (Cardiology) at `09:00` → `APT0001`.
   - Attempt to book `P002` (VIP) with `D003` at `09:00` → capture the **`Doctor Conflict`** rejection.
   - Attempt to book `P001` with `D001` at `09:00` → capture the **`Patient Conflict`** rejection.
4. **Emergency Priority Booking (Option 4):**
   Book `P004` (Emergency) with `D003` at `09:00` → capture the **`[Emergency Priority]`** message showing `APT0001` automatically shifted to `09:30` and `APT0002` allocated `09:00`.
5. **Reschedule & Cancellation (Options 6 & 5):**
   Reschedule an appointment to a new time slot (Option 6), then cancel another appointment with a reason (Option 5).
6. **Treatment Completion & Billing Receipts (Option 7):**
   Complete treatments for Emergency (0%), VIP (20%), Staff (30%), and Regular (5%) appointments and capture the generated **Hospital Bill Receipts**.
7. **Patient History & Statistics (Options 8 & 9):**
   Search `P001` (Option 8) to show combined appointment, treatment, and billing history, then view statistics for `2026-12-10` (Option 9).
8. **Data Restoration After Restart (Option 10 → Restart):**
   Exit via Option 10, relaunch `.\hospital_management.exe`, and capture the startup banner (`Restored Data -> Patients: 4 | Doctors: 5 | Appointments: 5 | Treatments: 4 | Bills: 4`) together with Option 9 confirming all statistics and revenue were restored accurately.

---

## Step 12: Architecture & Design Q&A

| Design Question | Direct Answer from `hospital_management.c` |
| :--- | :--- |
| **Why use five separate structs and arrays?** | Each entity (`Patient`, `Doctor`, `Appointment`, `Treatment`, `HospitalBill`) has a distinct lifecycle and links cleanly by ID (`patientId`, `doctorId`, `appointmentId`), mirroring a normalized relational design in C. |
| **How do you prevent doctor and patient double-booking?** | Before confirming any booking or reschedule, `findPatientSlotConflict()` and `findDoctorSlotConflict()` check all active `SCHEDULED` appointments for matching `date` and `timeSlot` (ignoring the appointment itself during rescheduling via `ignoreAptIndex`). |
| **How is a doctor's daily appointment capacity enforced?** | `countDoctorDailyLoad()` counts both `SCHEDULED` and `COMPLETED` appointments for that doctor on that date. Bookings are rejected (or waitlisted) if `dailyUsed >= doctor.dailyCapacity`, so a doctor can never exceed their department's daily cap. |
| **How does Emergency priority work without violating capacity or double-booking rules?** | On a time-slot conflict with a lower-priority patient, `findNextAvailableSlotForShift()` shifts the displaced appointment to the next free 30-minute slot (or `WAITLISTED` if none exists). When daily capacity is full, `findLowestPriorityPreemptableAppointment()` moves the lowest-priority scheduled non-Emergency booking to `WAITLISTED`, keeping active load within `dailyCapacity`. |
| **Why use `splitPipeFields()` instead of `sscanf("%[^|]|...")` when loading files?** | `sscanf` with `%[^|]` stops matching if an optional field (such as `notes`) is empty between two pipes (`||`). `splitPipeFields()` splits strictly on `|` characters, safely supporting empty fields and embedded spaces. |
| **Why use `"a"` for `treatments.txt` and `hospital_bills.txt` but `.tmp` + `rename()` for `appointments.txt`?** | Treatments and bills are append-only historical records (`appendTreatmentRecord()` / `appendBillRecord()` use `"a"` mode so history is never erased). Appointments change status (`SCHEDULED` → `COMPLETED`/`CANCELLED`), so `saveAppointments()` writes atomically via `appointments.tmp` + `remove()` + `rename()`. |
| **How do you prevent `scanf` input bugs or file corruption from user text?** | All input goes through `fgets()` in `readLine()`, parsed via `strtol()`/`strtod()` with strict range checks. `readValidatedString()` rejects `|` so user input can never break the pipe-delimited text file format. |
| **What happens if the data files do not exist on first launch?** | Every loader checks `if (fp == NULL) return;`, initializing counts to `0` cleanly without crashing, and creates the files automatically as records are added. |
