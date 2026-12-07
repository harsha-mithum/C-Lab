# Step-by-Step Tutorial: Building the Parking Lot & Vehicle Wash Management System in C

This tutorial walks step by step through [parking_wash_management.c](./parking_wash_management.c) — a standalone **Parking Lot and Vehicle Wash Management System** in C.

> **Scenario:** A busy vehicle service centre operates both a 170-slot multi-zone parking facility (with priority bays and tiered hourly billing across five vehicle classes) and a 3-bay vehicle washing station (offering four wash packages in hourly slots from 08:00 to 18:00). Management needs a unified console system to coordinate both operations, apply customer-tier discounts consistently, prevent duplicate parked plates or overbooked wash bays, and consolidate all payments and analytics.

Because this application combines **two interconnected subsystems** (Parking Lot Management and Vehicle Washing Service Management) inside a single menu-driven C program, this guide explains how both subsystems share domain configurations, enforce priority and capacity rules, persist active state versus append-only history, and produce unified payment reports and statistics.

---

## Architecture Overview

The program is organized into a clean, 12-section modular C architecture:

```mermaid
flowchart TD
    Startup["1. Startup: loadAllData()"] --> FilesIn["Reads parking.txt, parking_history.txt,<br/>washing.txt, washing_history.txt, payments.txt"]
    FilesIn --> Memory["In-Memory Arrays of Structs<br/>activeParkings[], parkingHistories[],<br/>washAppointments[], washHistories[], payments[]"]
    Memory --> Menu["Main Menu Loop (Options 1-10)"]
    Menu --> ParkOps["Parking Subsystem<br/>Enter / Exit / Availability / Layout & Search"]
    Menu --> WashOps["Washing Subsystem<br/>Register / Cancel / Complete (Auto-Fill if Parked)"]
    Menu --> Reports["Unified Reports<br/>Payment History & Integrated Statistics"]
    ParkOps --> Rules["Business Rule Guards<br/>No Duplicate Active Vehicle, 1 Slot/Vehicle,<br/>Per-Type Capacities, Priority Front Bays & Wash Bays"]
    WashOps --> Rules
    Rules --> StateSave["Atomic State Save (.tmp -> rename)<br/>parking.txt, washing.txt"]
    Rules --> HistAppend["Append-Only Logs ('a' mode)<br/>parking_history.txt, washing_history.txt, payments.txt"]
    Menu -->|Option 10: Exit| ExitSave["saveAllStateData() & Exit"]
```

### Section Map of `parking_wash_management.c`

| Section | Lines | Purpose |
| :--- | :---: | :--- |
| 1. Constants & Configuration | 47–116 | Capacities (170 slots), hourly rates, discounts, wash prices, bay limits, file names |
| 2. Enumerations & Structures | 118–240 | Domain models (`ActiveParking`, `ParkingHistory`, `WashAppointment`, `WashHistory`, `Payment`) |
| 3. Global State Arrays | 242–263 | In-memory record arrays, counters, and auto-ID sequences (`PK`, `WA`, `PAY`) |
| 4. Function Declarations | 265–375 | Forward prototypes for all utilities, persistence, display, and menu functions |
| 5. Conversion & Configuration Helpers | 377–604 | Enum-to-string converters, slot formatting (`C01`), rates, capacities, priorities |
| 6. String, Date & Time Utilities | 606–771 | Case-insensitive search, pipe splitting, Gregorian serial days, minute deltas |
| 7. Safe Console Input Utilities | 773–992 | `fgets()`-based validators for vehicle plates, phone numbers, dates, times, Y/N |
| 8. Lookup & Business Rule Helpers | 994–1216 | Priority slot allocation, time-based billing, 3-bay overlap checks & preemption |
| 9. File Loading & Saving Functions | 1218–1637 | Startup restoration, atomic `.tmp` saves, append-only history & payment logs |
| 10. Display & Receipt Helpers | 1639–1881 | Rate tables, parking & washing bill receipts, visual grid layout, unified search |
| 11. Core Menu Operations | 1883–2779 | All 10 menu features (parking, washing, payment history, integrated statistics) |
| 12. Main Function | 2781–2834 | Entry point, startup restoration banner, EOF-safe menu dispatch loop |

---

## Step 1: Headers, Constants, and System Configuration (Lines 41–116)

All parking and washing configuration values are centralized as named `#define` constants at the top of the file so there are **no magic numbers** hidden inside logic functions:

```c
#include <ctype.h>   /* isalnum(), isdigit(), isspace(), toupper(), tolower() */
#include <stdio.h>   /* FILE, fopen, fgets, fprintf, sscanf, printf */
#include <stdlib.h>  /* strtol(), atoi(), atof() */
#include <string.h>  /* strcmp, strcpy, strlen, strchr, memmove, memset */
#include <time.h>    /* time(), localtime() for default current date & time */
```

### Parking Capacities & Hourly Rates (Total = 170 Slots)

| Vehicle Type | Slot Prefix | Capacity | Priority Front Bays | First Hour (Rs.) | Additional Hr (Rs.) |
| :--- | :---: | :---: | :---: | :---: | :---: |
| Motorcycle | `M` (`M01`–`M50`) | 50 | 10 (`M01`–`M10`) | 20.00 | 30.00 |
| Three-wheeler | `T` (`T01`–`T30`) | 30 | 6 (`T01`–`T06`) | 30.00 | 40.00 |
| Car | `C` (`C01`–`C60`) | 60 | 12 (`C01`–`C12`) | 40.00 | 50.00 |
| Van | `V` (`V01`–`V20`) | 20 | 4 (`V01`–`V04`) | 50.00 | 60.00 |
| Bus | `B` (`B01`–`B10`) | 10 | 2 (`B01`–`B02`) | 80.00 | 100.00 |

### Customer Categories, Priority & Discounts

- **Priority Order:** `Disabled (0) > VIP (1) > Staff (2) > Registered (3) > Guest (4)`
- **Discounts:**
  - `DISCOUNT_DISABLED` = `60.0%`
  - `DISCOUNT_VIP` = `50.0%`
  - `DISCOUNT_STAFF` = `30.0%`
  - `DISCOUNT_REGISTERED` = `10.0%`
  - `DISCOUNT_GUEST` = `0.0%`

### Washing Services & Bay Configuration

| Washing Service | Constant | Price (Rs.) |
| :--- | :--- | :---: |
| Basic Wash | `PRICE_BASIC_WASH` | 500.00 |
| Full Wash | `PRICE_FULL_WASH` | 1,000.00 |
| Premium Wash | `PRICE_PREMIUM_WASH` | 1,500.00 |
| Interior Cleaning | `PRICE_INTERIOR_CLEANING` | 2,000.00 |

- **Washing Service Bays:** `NUM_WASH_BAYS = 3` concurrent bays operating from `08:00` to `18:00` (`WASH_SLOT_DURATION_MINUTES = 60`).

> **Why this matters:** If service centre operations expand—such as increasing Bus capacity from 10 to 15, adding a 4th wash bay, or adjusting VIP discount from 50% to 40%—only a single `#define` needs updating.

---

## Step 2: Modeling Entities with `enum` and `struct` (Lines 118–240)

### 2.1 Enumerations (`typedef enum`)

Five enumerations give compile-time safety across both subsystems:

```c
typedef enum {
    CUST_DISABLED = 0,   /* Priority 0 (Highest), 60% discount */
    CUST_VIP = 1,        /* Priority 1,           50% discount */
    CUST_STAFF = 2,      /* Priority 2,           30% discount */
    CUST_REGISTERED = 3, /* Priority 3,           10% discount */
    CUST_GUEST = 4       /* Priority 4 (Lowest),   0% discount */
} CustomerCategory;
```

Because `0, 1, 2, 3, 4` directly match the priority hierarchy `Disabled > VIP > Staff > Registered > Guest` (smaller integer = higher priority), sorting tables by priority and comparing preemption rights become one-line comparisons (`rank > requesterPriority`).

The remaining enums model:
- `VehicleType`: `VEH_MOTORCYCLE`, `VEH_THREE_WHEELER`, `VEH_CAR`, `VEH_VAN`, `VEH_BUS`
- `WashServiceType`: `WASH_BASIC`, `WASH_FULL`, `WASH_PREMIUM`, `WASH_INTERIOR`
- `WashStatus`: `WASH_STATUS_SCHEDULED`, `WASH_STATUS_CANCELLED`
- `ServiceCategory`: `SERVICE_PARKING`, `SERVICE_WASHING` (tags unified records in `payments.txt`)

### 2.2 Structures (`typedef struct`)

Five structures map directly 1-to-1 with the system's five persistent text files:

1. **`ActiveParking`** (`parking.txt`) — Currently parked vehicle: `ticketId`, `vehicleNumber`, `vehicleType`, `slotCode`, `slotNumber`, `ownerName`, `phone`, `customerCategory`, `entryDate`, `entryTime`.
2. **`ParkingHistory`** (`parking_history.txt`) — Completed stay: adds `exitDate`, `exitTime`, `durationMinutes`, `billableHours`, `baseCharge`, `discountRate`, `discountAmount`, `finalAmount`, `paymentId`.
3. **`WashAppointment`** (`washing.txt`) — Scheduled/cancelled washing booking: `appointmentId`, `vehicleNumber`, `vehicleType`, `ownerName`, `phone`, `customerCategory`, `washType`, `date`, `timeSlot`, `bayNumber`, `servicePrice`, `status`, `notes`.
4. **`WashHistory`** (`washing_history.txt`) — Completed wash record: stores `appointmentDate`, `timeSlot`, `bayNumber`, `completionDate`, `completionTime`, `basePrice`, `discountRate`, `discountAmount`, `finalAmount`, `paymentId`.
5. **`Payment`** (`payments.txt`) — Unified ledger record tagging `serviceCategory` (`PARKING` or `WASHING`), `referenceId` (`PK0001` or `WA0001`), `vehicleNumber`, `serviceDetail`, `paymentDate`, `paymentTime`, and full financial breakdown.

---

## Step 3: Global State Arrays & Auto-ID Sequences (Lines 242–263)

```c
static ActiveParking activeParkings[MAX_PARKING_SLOTS];
static int activeParkingCount = 0;

static ParkingHistory parkingHistories[MAX_PARKING_HISTORY];
static int parkingHistoryCount = 0;

static WashAppointment washAppointments[MAX_WASH_APPOINTMENTS];
static int washAppointmentCount = 0;

static WashHistory washHistories[MAX_WASH_HISTORY];
static int washHistoryCount = 0;

static Payment payments[MAX_PAYMENTS];
static int paymentCount = 0;

static int nextParkingSeq = 1;  /* PK0001, PK0002, ... */
static int nextWashSeq = 1;     /* WA0001, WA0002, ... */
static int nextPaymentSeq = 1;  /* PAY0001, PAY0002, ... */
```

On startup, every file loader inspects existing IDs via `extractNumericSuffix()` and advances `nextParkingSeq`, `nextWashSeq`, and `nextPaymentSeq` past the highest stored number across both active and historical files so restarting the application never generates duplicate IDs.

---

## Step 4: Conversion & Configuration Helpers (Lines 377–604)

Data files store human-readable strings (`Three-wheeler`, `Disabled`, `Interior Cleaning`, `PARKING`), while C code uses enums in memory. Section 5 provides safe case-insensitive bidirectional helpers (`vehicleTypeToStr` / `strToVehicleType`, `customerCategoryToStr` / `strToCustomerCategory`, `washServiceToStr` / `strToWashService`, etc.) plus `formatSlotCode()` which formats slot identifiers cleanly (`C01`, `M12`, `B01`).

---

## Step 5: Pure-C Date, Time & Duration Engine (Lines 606–771)

Parking billing requires accurate multi-hour (and even overnight/multi-day) time calculation without relying on POSIX-only `strptime()` (which is unavailable on Windows MinGW):

1. **`parseDate()` & `daysInMonth()`:** Enforces exact `YYYY-MM-DD` syntax with Gregorian leap-year validation (`isLeapYear()`).
2. **`dateToSerialDay()`:** Converts any valid date to an exact monotonically increasing integer day count using Howard Hinnant's civil-date algorithm.
3. **`minutesBetweenDateTimes()`:** Computes exact elapsed minutes between `(entryDate, entryTime)` and `(exitDate, exitTime)`:
   $$\text{Elapsed Minutes} = (\text{serialDay}(\text{exitDate}) - \text{serialDay}(\text{entryDate})) \times 1440 + (\text{exitMin} - \text{entryMin})$$
   - Returns negative if exit is earlier than entry, which `exitVehicle()` catches and rejects immediately.
4. **`splitPipeFields()`:** Splits pipe-delimited text file lines in place, safely handling optional empty fields like `notes` (`||`) and spaces inside names or service names (`Interior Cleaning`).

---

## Step 6: Bulletproof Console Input Utilities (Lines 773–992)

Every user prompt uses `fgets()` inside `readLine()` rather than raw `scanf()`, eliminating leftover newline and infinite-loop bugs:

- **`readIntInRange()`:** Parses integers via `strtol()`, rejecting partial garbage like `3abc` and out-of-range numbers; returns `-1` cleanly on `EOF`.
- **`readValidatedVehicleNumber()`:** Validates length and allowed characters (letters, digits, spaces, hyphens), normalizes plates to uppercase (`cab-1234` → `CAB-1234`), and prevents duplicate-case bypasses.
- **`readValidatedString()`:** Blocks the `|` delimiter so user text can never corrupt pipe-delimited `.txt` files.
- **`readValidatedPhone()`:** Ensures 7–15 numeric digits with optional `+`, `-`, or spaces.
- **`readValidDate()` / `readValidTime()`:** Supports pressing Enter to accept the current system date/time while strictly validating custom inputs.

---

## Step 7: Business Rules Engine & Priority Allocation (Lines 994–1216)

All five core business rules plus customer priority ordering are enforced via dedicated helpers:

1. **No Duplicate Active Vehicle / One Slot Per Vehicle (`findActiveParkingByVehicle`, `findActiveParkingBySlot`):**
   - `enterVehicle()` checks `findActiveParkingByVehicle()` case-insensitively before admitting any vehicle.
   - `loadActiveParkings()` also re-checks both uniqueness constraints on startup so manually edited or corrupted files cannot violate invariants.
2. **Capacity Never Exceeded (`countActiveParkingByType`, `allocateParkingSlot`):**
   - Verifies `used < getVehicleCapacity(vt)` before slot assignment (`50/30/60/20/10`, total `170`).
3. **Priority-Aware Parking Slot Allocation (`allocateParkingSlot`):**
   - High-priority customers (`Disabled`, `VIP`, `Staff`) are assigned the **closest available slot to the entrance** starting from Slot 1 (Priority Front Bays `01..prioBays`).
   - `Registered` and `Guest` customers are assigned General Bays first (`prioBays+1..capacity`), falling back to remaining front bays only if all general bays are full so full lot capacity remains usable.
4. **Time-Based Parking Fee Calculation (`calculateParkingBaseCharge`):**
   - Minimum billable duration is **1 hour** (for `0..60` minutes).
   - Beyond 60 minutes, partial hours round up using integer ceiling division:
     $$\text{Billable Hours} = \left\lceil \frac{\text{Duration Minutes}}{60} \right\rceil = \frac{\text{Duration Minutes} + 59}{60}$$
   - Base parking charge and final payable amount:
     $$\text{Base Charge} = \text{FirstHourFee} + (\text{BillableHours} - 1) \times \text{AdditionalHourFee}$$
     $$\text{Discount} = \text{Base Charge} \times \frac{\text{Discount \%}}{100}, \qquad \text{Final Payable} = \text{Base Charge} - \text{Discount}$$
5. **Washing Bay Slot Availability & Priority Preemption (`findAvailableWashBay`, `findVehicleWashConflict`, `findLowestPriorityPreemptableWash`, `findNextWashSlotForShift`):**
   - Prevents the same vehicle from booking two overlapping washing slots on the same date (`washTimesOverlap` checks `|startA - startB| < 60`).
   - Searches Bays `1..3` for a non-overlapping bay.
   - If all 3 bays are occupied at the requested time:
     - If the requester has strictly higher priority (`Disabled > VIP > Staff > Registered > Guest`) than an existing scheduled booking in that slot, `findLowestPriorityPreemptableWash()` selects the lowest-priority booking and `findNextWashSlotForShift()` shifts it forward to the next open 60-minute slot (`<= 18:00`) so the higher-priority vehicle takes the requested bay.
     - Otherwise, the booking is rejected cleanly with `[Error] No washing service slot available` and reports the next open slot and bay.

---

## Step 8: Text File Persistence Layer (Lines 1218–1637)

Every file starts with a `#` header line (ignored on load) and uses `|` as its field delimiter:

| File | Mode | Update Strategy | Record Format |
| :--- | :---: | :--- | :--- |
| `parking.txt` | `"r"` / `"w"` | Atomic `parking.tmp` + `remove()` + `rename()` | `TicketID\|VehicleNumber\|VehicleType\|SlotCode\|SlotNumber\|OwnerName\|Phone\|CustomerCategory\|EntryDate\|EntryTime` |
| `parking_history.txt` | `"r"` / `"a"` | **Append-only** (never overwritten) | `TicketID\|VehicleNumber\|VehicleType\|SlotCode\|OwnerName\|Phone\|CustomerCategory\|EntryDate\|EntryTime\|ExitDate\|ExitTime\|DurationMin\|BillableHours\|BaseCharge\|DiscountRate\|DiscountAmount\|FinalAmount\|PaymentID` |
| `washing.txt` | `"r"` / `"w"` | Atomic `washing.tmp` + `remove()` + `rename()` | `AppointmentID\|VehicleNumber\|VehicleType\|OwnerName\|Phone\|CustomerCategory\|WashService\|Date\|TimeSlot\|BayNumber\|ServicePrice\|Status\|Notes` |
| `washing_history.txt` | `"r"` / `"a"` | **Append-only** (never overwritten) | `AppointmentID\|VehicleNumber\|VehicleType\|OwnerName\|Phone\|CustomerCategory\|WashService\|ApptDate\|TimeSlot\|BayNumber\|CompletionDate\|CompletionTime\|BasePrice\|DiscountRate\|DiscountAmount\|FinalAmount\|PaymentID` |
| `payments.txt` | `"r"` / `"a"` | **Append-only** (never overwritten) | `PaymentID\|ServiceCategory\|ReferenceID\|VehicleNumber\|VehicleType\|OwnerName\|CustomerCategory\|ServiceDetail\|PaymentDate\|PaymentTime\|BaseAmount\|DiscountRate\|DiscountAmount\|FinalAmount` |

- **Why two write strategies?**
  - `parking.txt` and `washing.txt` hold **mutable active state** (vehicles leave slots; appointments get cancelled, shifted, or completed), so atomic `.tmp` + `remove()` + `rename()` prevents partial-write corruption on Windows/MinGW.
  - `parking_history.txt`, `washing_history.txt`, and `payments.txt` are **permanent audit logs**. They are always opened in `"a"` (append) mode and are **never** overwritten by `saveAllStateData()` on exit.

---

## Step 9: Subsystem Lifecycles & The 10 Menu Operations (Lines 1883–2779)

### Dual-Subsystem Lifecycle Diagram

```mermaid
stateDiagram-v2
    state "Parking Subsystem" as Park {
        [*] --> Parked: 1. Enter Vehicle (parking.txt)
        Parked --> Exited: 2. Exit Vehicle (Bill + parking_history.txt + payments.txt)
        Exited --> [*]
    }
    state "Washing Subsystem" as Wash {
        [*] --> Scheduled: 5. Register Appointment (washing.txt)
        Scheduled --> Scheduled: Priority Bay Shift
        Scheduled --> Cancelled: 6. Cancel Appointment (Bay Freed)
        Scheduled --> Completed: 7. Complete Service (Bill + washing_history.txt + payments.txt)
        Cancelled --> [*]
        Completed --> [*]
    }
```

### Menu-by-Menu Walkthrough

1. **`1. Enter Vehicle` (`enterVehicle`, line 1887):**
   Validates vehicle plate, rejects duplicate active vehicles, displays capacities/rates, checks per-type capacity, allocates a priority-aware slot (`C01`, `M01`, `B01`, etc.), captures entry date/time, and saves immediately to `parking.txt`.
2. **`2. Exit Vehicle` (`exitVehicle`, line 1985):**
   Lists currently parked vehicles sorted by priority, accepts Vehicle Number or Ticket ID, validates `exit >= entry`, calculates billable hours, base charge, category discount, and final payable amount, frees the slot in `parking.txt`, appends to `parking_history.txt` and `payments.txt`, and prints a formatted **Parking Bill Receipt**.
3. **`3. Check Parking Availability` (`checkParkingAvailability`, line 2113):**
   Prints a live breakdown table across all 5 vehicle types showing capacity, allocated slots, available slots, occupancy percentage, and hourly rates plus the grand total out of 170 slots.
4. **`4. View Parking Layout` (`viewParkingLayoutMenu`, line 2144):**
   Provides a 3-option lookup hub:
   - **Visual Parking Grid:** Displays all zones or a selected vehicle zone with legend (`[--]` free general, `[P ]` free priority front bay, `[D*/V*/S*/R*/G*]` occupied by tier).
   - **Search Vehicle:** Unified cross-subsystem lookup by vehicle number, ticket ID, or slot code showing active parking, past parking history, scheduled/cancelled wash appointments, and completed wash history.
   - **List Currently Parked Vehicles:** Displays all active vehicles sorted by customer priority (`Disabled → VIP → Staff → Registered → Guest`).
5. **`5. Register Washing Appointment` (`registerWashingAppointment`, line 2183):**
   Demonstrates **subsystem interconnection**: if the entered vehicle is currently parked in the lot, it detects the active parking ticket and offers one-key auto-fill (`Y/N`) of Vehicle Type, Owner Name, Phone, and Customer Category. Displays the 4 wash services and live 3-bay hourly availability table (`08:00`–`18:00`), enforces bay availability and priority shifting, and saves to `washing.txt`.
6. **`6. Cancel Washing Appointment` (`cancelWashingAppointment`, line 2379):**
   Displays priority-ordered scheduled appointments, marks the chosen appointment `CANCELLED` with an optional reason, frees its wash bay immediately, and updates `washing.txt`.
7. **`7. Complete Washing Service` (`completeWashingService`, line 2425):**
   Captures completion date/time, applies customer category discount to the washing service price, removes the completed booking from active `washing.txt`, appends permanent records to `washing_history.txt` and `payments.txt`, and prints a formatted **Washing Bill Receipt**.
8. **`8. View Payment History` (`viewPaymentHistory`, line 2538):**
   Displays unified payments from `payments.txt` with 4 filter modes (`All Payments`, `Parking Only`, `Washing Only`, or `Search by Vehicle / Payment ID`) plus gross, discount, and net collected totals.
9. **`9. View Statistics` (`viewStatistics`, line 2602):**
   Computes and displays every operational and revenue metric in real time:
   - Allocated & available parking slots (overall + occupancy %)
   - Vehicle-type statistics (capacity, parked, available, past parking, completed washes, combined revenue)
   - Customer-type statistics across all 5 tiers (parked, past parking, completed washes, discounts granted, net revenue)
   - Washing service breakdown + **Most Frequently Used Washing Service** (handles ties gracefully)
   - Financial summary (**Total Parking Income**, **Total Washing Income**, total discounts, and **Grand Total Income**)
10. **`10. Exit` (`main`, line 2822):**
    Calls `saveAllStateData()` to save `parking.txt` and `washing.txt` while preserving all append-only logs.

---

## Step 10: Compiling, Running, and End-to-End Testing

### 10.1 Compile with Strict Warnings (Windows PowerShell + MinGW GCC)

```powershell
cd "09-parking-and-wash-management"
gcc -Wall -Wextra -Werror -std=c11 -O2 parking_wash_management.c -o parking_wash_management.exe
```

Expected result: **0 warnings, 0 errors**.

### 10.2 Run the Application

```powershell
.\parking_wash_management.exe
```

### 10.3 Recommended End-to-End Test Walkthrough

Run through this end-to-end flow to verify both parking and washing workflows plus persistence:

1. **Parking Allocation & Duplicate Prevention (Option 1):**
   - Admit `CAB-1234` (Car, Disabled → Priority Front Bay `C01`, `09:00`), `WP-KX-5500` (Car, Guest → General Bay `C13`, `09:15`), `BJA-7788` (Motorcycle, VIP → `M01`, `08:30`), `NA-9901` (Bus, Staff → `B01`, `10:00`), and `ABH-3311` (Three-wheeler, Registered → `T07`, `10:30`).
   - Attempt to re-enter `cab-1234` → capture the duplicate active vehicle error.
2. **Availability & Visual Parking Layout (Options 3 & 4):**
   - Capture Option 3 showing 5 allocated / 165 available out of 170 slots.
   - Capture Option 4 → `1` → `3` (Car Zone grid) showing `[C01:D*]` and `[C13:G*]`.
3. **Vehicle Exit & Time-Based Billing (Option 2):**
   - Exit `CAB-1234` at `11:30` (2h 30m → 3 billable hours: Rs. 40 + 2 × Rs. 50 = Rs. 140.00, 60% Disabled discount = Rs. 84.00, **Final = Rs. 56.00**).
   - Exit `BJA-7788` at `09:15` (45 min → 1 billable hour: Rs. 20.00, 50% VIP discount = Rs. 10.00, **Final = Rs. 10.00**).
4. **Washing Appointment, Auto-Fill & Priority Bay Allocation (Option 5):**
   - Book `WP-KX-5500` (auto-fill `Y`, Full Wash), `ABH-3311` (auto-fill `Y`, Basic Wash), and `NA-9901` (auto-fill `Y`, Premium Wash) at `10:00` (filling Bays 1, 2, 3).
   - Book `CAB-1234` (Disabled, Full Wash) at `10:00` → capture **`[Priority Allocation]`** shifting Guest `WA0001` to `11:00` Bay 1.
   - Attempt to book Guest `VAN-8800` at `10:00` → capture the full-slot rejection with next available slot suggestion, then book at `12:00`.
5. **Washing Cancellation & Service Completion (Options 6 & 7):**
   - Cancel `WA0002` (Option 6), freeing Bay 2 at `10:00`.
   - Complete `WA0004` (Rs. 400.00), `WA0001` (Rs. 1,000.00), and `WA0003` (Rs. 1,050.00) via Option 7 and capture the **Washing Bill Receipts**.
6. **Payment History & Integrated Statistics (Options 8 & 9):**
   - Capture Option 8 (all 5 payments: Parking Rs. 66.00 + Washing Rs. 2,450.00 = Rs. 2,516.00).
   - Capture Option 9 showing slot stats, vehicle/customer breakdowns, `Most Frequently Used Washing Service: Full Wash (2 completed services)`, and financial summary.
7. **Data Restoration After Restart (Option 10 → Relaunch):**
   - Exit via Option 10, relaunch `.\parking_wash_management.exe`, and capture the startup banner (`Restored Data -> Parked: 3/170 | Park History: 2 | Wash Appts: 1 | Wash History: 3 | Payments: 5`) plus Option 4 → `2` searching `CAB-1234` and Option 9 confirming all statistics survive intact.

---

## Step 11: Architecture & Design Q&A

| Design Question | Direct Answer from `parking_wash_management.c` |
| :--- | :--- |
| **How are the Parking and Washing subsystems integrated?** | Both share vehicle types, customer priority/discount rules, a unified `payments.txt` ledger (`PARKING` vs `WASHING`), cross-subsystem vehicle search (`searchVehicleRecords`), integrated revenue statistics (`viewStatistics`), and automatic detail pre-fill when a currently parked vehicle books a wash (`registerWashingAppointment`). |
| **How do you prevent duplicate active vehicles or one vehicle occupying two slots?** | `enterVehicle()` normalizes vehicle plates to uppercase and checks `findActiveParkingByVehicle()` before allocating a slot. `allocateParkingSlot()` only selects slots where `findActiveParkingBySlot()` returns `-1`, and `loadActiveParkings()` re-validates both rules on startup. |
| **How are time-based parking fees calculated?** | `minutesBetweenDateTimes()` computes exact elapsed minutes across dates/times using Gregorian serial days. `calculateParkingBaseCharge()` charges at least 1 hour, rounds partial hours above 60 minutes upward (`(mins + 59) / 60`), computes `FirstHourFee + (Hours - 1) * AdditionalHourFee`, and applies the customer tier's discount percentage. |
| **How is customer priority (`Disabled > VIP > Staff > Registered > Guest`) enforced?** | Enum values `0..4` directly represent priority rank. In parking, `Disabled`/`VIP`/`Staff` receive front bays closest to the entrance (`01..prioBays`). In washing, if all 3 bays for a time slot are full, a strictly higher-priority customer shifts the lowest-priority booking to the next available 60-minute slot. |
| **Why use `"a"` for `parking_history.txt`, `washing_history.txt`, and `payments.txt` but `.tmp` + `rename()` for `parking.txt` and `washing.txt`?** | Active parked vehicles and active wash appointments change or get removed over time, so atomic `.tmp` + `remove()` + `rename()` updates them safely without corruption. Completed parking, completed washing, and payment logs are permanent audit histories, so append mode (`"a"`) guarantees past transactions are never erased. |
| **How do you determine the most frequently used washing service?** | `viewStatistics()` tallies `washUsage[4]` across all records in `washHistories[]`, finds `maxWashCount`, and prints every service matching `maxWashCount` (so ties are reported accurately rather than silently picking only the first). |
| **How do you prevent invalid inputs or pipe characters from breaking file storage?** | All input flows through `fgets()` in `readLine()`, validated with `strtol()`, calendar/time parsers, and `readValidatedString()`, which explicitly rejects `|` characters. |
| **What happens on first launch when no `.txt` files exist yet?** | Each loader checks `if (!fp) return;`, leaving counts at `0` without crashing, and creates the files automatically with header lines on the first save or append. |
