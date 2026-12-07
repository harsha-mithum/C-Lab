# Step-by-Step Tutorial: Building the Vehicle Rental Management System in C

This tutorial walks step by step through [vehicle_rental.c](./vehicle_rental.c) — a standalone **Vehicle Rental Management System** in C.

> **Scenario:** A fleet rental operator managing motorcycles, cars, SUVs, vans, and buses needs a console system to track vehicle availability, prevent overlapping reservations, lock out vehicles undergoing maintenance, issue direct or reservation-backed rentals, compute hourly late-return penalties (`Rs. 500/hr`), and archive completed rental history.

By the end of this guide, you will understand how every part of the program works, why each design decision was made, and how to compile, test, and extend it cleanly.

---

## Architecture Overview

The program follows a clean, 12-section modular C architecture:

```mermaid
flowchart TD
    Startup["1. Startup: loadData()"] --> FilesIn["Reads vehicles.txt, customers.txt, rentals.txt,<br/>rental_history.txt, maintenance.txt"]
    FilesIn --> Memory["In-Memory Arrays of Structs<br/>vehicles[], customers[], activeRentals[],<br/>rentalHistory[], maintenanceLogs[]"]
    Memory --> Sync["syncAllVehicleStatuses()"]
    Sync --> Menu["Main Menu Loop (Options 1-10)"]
    Menu --> Ops["Business Operations<br/>Register / Availability / Reserve / Cancel /<br/>Rent / Return / Maintenance / Statistics"]
    Ops --> Rules["Business Rule Guards<br/>Type Capacity, Unique IDs/Plates, No Overlap,<br/>Rented Cannot Reserve, Maintenance Block, Rs. 500/hr Late Fee"]
    Rules --> StateSave["Atomic State Save (.tmp -> rename)<br/>vehicles.txt, customers.txt,<br/>rentals.txt, maintenance.txt"]
    Rules --> HistAppend["Append-Only Log ('a' mode)<br/>rental_history.txt"]
    Menu -->|Option 10: Exit| ExitSave["saveData() & Exit"]
```

### Section Map of `vehicle_rental.c`

| Section | Lines | Purpose |
| :--- | :---: | :--- |
| 1. Constants & Configuration | 46–87 | Fleet capacities, daily rates, discounts, Rs. 500/hr late fee, file names |
| 2. Enumerations & Structures | 88–174 | Domain models (`Vehicle`, `Customer`, `RentalRecord`, `MaintenanceRecord`) |
| 3. Global State Arrays | 175–198 | In-memory record arrays, counters, and auto-ID sequence trackers |
| 4. Function Declarations | 199–301 | Forward prototypes for all helper, file I/O, display, and menu functions |
| 5. Enum & Configuration Helpers | 302–425 | Bidirectional enum-to-string converters, capacities, fees, discounts |
| 6. String & Date/Time Utilities | 426–576 | Case-insensitive compare, calendar math, overlap check, rental days & late hours |
| 7. Safe Console Input Utilities | 577–762 | Buffer-safe line reading, range checks, optional IDs, flexible date/time input |
| 8. Lookup, Sequence & Business Rule Helpers | 763–953 | ID/plate lookup, overlap detection, status sync, charge computation |
| 9. File Handling & Persistence Functions | 954–1313 | Startup restore, atomic temp-file rewrites, append-only history logging |
| 10. Display Helpers | 1314–1466 | Formatted tables for vehicles, customers, active rentals, and payment receipts |
| 11. Main Functional Operations (Menu 1–9) | 1467–2435 | Registration, availability, reserve, cancel, rent, return, maintenance, statistics |
| 12. Main Menu & Entry Point | 2436–2502 | Menu dispatch loop, EOF-safe exit, startup data restoration |

---

## Step 1: Headers, Constants, and System Rules (Lines 40–87)

Every numeric business rule is centralized as a `#define` constant at the top of the file so there are **no magic numbers** hidden inside functions:

```c
#include <ctype.h>   /* isspace(), tolower() for trimming & case-insensitive IDs */
#include <stdio.h>   /* FILE, fopen, fgets, fprintf, sscanf, printf */
#include <stdlib.h>  /* strtol(), strtod() for safe numeric parsing */
#include <string.h>  /* strcmp, strncmp, strcpy, strlen, strchr, memmove, memset */
#include <time.h>    /* time(), localtime() for default current date/time */
```

Key configuration constants:
- **Vehicle Type Capacities (Total Fleet Cap = 135):**
  `CAP_MOTORCYCLE 30`, `CAP_CAR 50`, `CAP_SUV 25`, `CAP_VAN 20`, `CAP_BUS 10`
- **Daily Rental Fees (Rs.):**
  `FEE_MOTORCYCLE 2000.0`, `FEE_CAR 5000.0`, `FEE_SUV 8000.0`, `FEE_VAN 10000.0`, `FEE_BUS 15000.0`
- **Customer Discounts (%):**
  `DISCOUNT_PREMIUM 20.0`, `DISCOUNT_CORPORATE 15.0`, `DISCOUNT_REGISTERED 10.0`, `DISCOUNT_GUEST 0.0`
- **Late Return Penalty & Default Time:**
  `LATE_FEE_PER_HOUR 500.0`, `DEFAULT_HOUR 9`, `DEFAULT_MINUTE 0` (when a user enters date-only `YYYY-MM-DD`, it defaults to `09:00`)
- **Data Files:**
  `vehicles.txt`, `customers.txt`, `rentals.txt`, `rental_history.txt`, `maintenance.txt`

> **Why this matters:** If fleet pricing changes—such as adjusting the SUV daily fee or the Rs. 500/hr late penalty—you only edit a single `#define` line and recompile.

---

## Step 2: Modeling Entities with `enum` and `struct` (Lines 88–174)

### 2.1 Enumerations (`typedef enum`)

Using enums instead of raw strings or plain integers guarantees type safety and eliminates typos across comparisons and array indexing:

- **`VehicleType`** (`0..4`): `VEH_MOTORCYCLE`, `VEH_CAR`, `VEH_SUV`, `VEH_VAN`, `VEH_BUS` — directly usable as indices into vehicle-type statistics arrays!
- **`VehicleStatus`**: `VEH_STATUS_AVAILABLE`, `VEH_STATUS_RESERVED`, `VEH_STATUS_RENTED`, `VEH_STATUS_MAINTENANCE`
- **`CustomerType`** (`0..3`): `CUST_PREMIUM`, `CUST_CORPORATE`, `CUST_REGISTERED`, `CUST_GUEST` — directly usable as indices into customer-tier statistics arrays!
- **`RentalStatus`**: `RENTAL_RESERVED`, `RENTAL_RENTED`, `RENTAL_COMPLETED`, `RENTAL_CANCELLED`
- **`MaintenanceStatus`**: `MAINT_IN_PROGRESS`, `MAINT_COMPLETED`

### 2.2 Structures (`typedef struct`)

Four structures model the complete vehicle rental domain:

1. **`Vehicle`** — Stores `vehicleId`, `plateNumber`, `makeModel`, `year`, `type`, `dailyFee`, and current `status`.
2. **`Customer`** — Stores `customerId`, `name`, `phone`, `licenseNo`, `email`, and `type`.
3. **`RentalRecord`** — Used for both active bookings (`activeRentals[]`) and historical records (`rentalHistory[]`). Links `rentalId`, `vehicleId`, `customerId`, snapshots `vehicleType`, `customerType`, `dailyFee`, and `discountRate`, tracks `startDateTime`, `endDateTime`, `actualReturnDateTime`, `durationDays`, `baseCharge`, `discountAmount`, `lateHours`, `lateCharge`, `finalAmount`, and `status`.
4. **`MaintenanceRecord`** — Tracks `maintenanceId`, `vehicleId`, `description`, `startDate`, `endDate`, `cost`, and `status` (`IN_PROGRESS` or `COMPLETED`).

> **Why snapshot `dailyFee` and `discountRate` inside `RentalRecord`?** Historical bills remain permanently accurate even if rates or a customer's tier change later.

---

## Step 3: In-Memory State Arrays & ID Sequences (Lines 175–198)

```c
static Vehicle vehicles[MAX_VEHICLES];
static int vehicleCount = 0;

static Customer customers[MAX_CUSTOMERS];
static int customerCount = 0;

static RentalRecord activeRentals[MAX_ACTIVE_RENTALS];
static int activeRentalCount = 0;

static RentalRecord rentalHistory[MAX_RENTAL_HISTORY];
static int rentalHistoryCount = 0;

static MaintenanceRecord maintenanceLogs[MAX_MAINTENANCE];
static int maintenanceCount = 0;

static int nextVehicleSeq = 1;
static int nextCustomerSeq = 1;
static int nextRentalSeq = 1;
static int nextMaintenanceSeq = 1;
```

- Active records (`RESERVED` / `RENTED`) live in `activeRentals[]` and persist in `rentals.txt`, while completed and cancelled records move to `rentalHistory[]` and append to `rental_history.txt`.
- Sequence counters (`VEH001`, `CUST001`, `RNT0001`, `MNT0001`) are automatically advanced by `updateSeqFromId()` while loading **both** active and historical files at startup, ensuring restarted sessions never collide with previously issued IDs.

---

## Step 4: Conversion & Configuration Utilities (Lines 302–425)

Text files store human-readable labels like `SUV`, `Premium`, `MAINTENANCE`, and `COMPLETED`, while the C code works with enums. Section 5 provides bidirectional converters:
- `vehicleTypeToStr()` / `strToVehicleType()`, `getVehicleTypeCapacity()`, `getVehicleTypeDailyFee()`
- `vehicleStatusToStr()` / `strToVehicleStatus()`
- `customerTypeToStr()` / `strToCustomerType()`, `getCustomerDiscountRate()`
- `rentalStatusToStr()` / `strToRentalStatus()`
- `maintenanceStatusToStr()` / `strToMaintenanceStatus()`

All string parsers use `strCaseEqual()` and return `1` on valid tokens or `0` on invalid tokens, protecting the file loader against malformed or corrupted lines.

---

## Step 5: Pure-C Calendar Date/Time Engine (Lines 426–576)

Date/time arithmetic in C is notoriously error-prone when relying on OS-specific functions (`strptime` is missing on Windows MinGW) or DST-sensitive `mktime()`. Section 6 implements all calendar and minute-level math in pure ISO C11:

1. **Strict Calendar Validation (`isLeapYear`, `daysInMonth`, `parseDate`, `parseDateTime`):**
   - Validates exact `YYYY-MM-DD` and `YYYY-MM-DD HH:MM` formats, rejects trailing garbage via `%c`, checks leap years (rejecting `2026-02-29` while accepting `2028-02-29`), and enforces `00:00`–`23:59`.
2. **Monotonic Minute Conversion (`dateToSerialDay`, `dateTimeToMinutes`):**
   - Converts any timestamp to a single `long long` minute value:
     $$\text{totalMinutes} = \text{serialDay}(y, m, d) \times 1440 + \text{hour} \times 60 + \text{minute}$$
3. **Half-Open Overlap Detection (`intervalsOverlap`):**
   ```c
   return (start1 < end2) && (start2 < end1);
   ```
   - Checks intervals `[s1, e1)` and `[s2, e2)`.
   - Back-to-back bookings such as `Dec 10 09:00 -> Dec 12 09:00` and `Dec 12 09:00 -> Dec 14 09:00` are allowed (no overlap), while any shared minute is blocked!
4. **Rental Duration in Days (`calculateRentalDays`):**
   - Uses ceiling division on 24-hour (`1440`-minute) blocks:
     $$\text{days} = \left\lceil \frac{\text{endMin} - \text{startMin}}{1440} \right\rceil = \frac{(\text{endMin} - \text{startMin}) + 1439}{1440}$$
   - Returns `0` if `endMin <= startMin` so invalid periods are immediately rejected.
5. **Late Return Hours (`calculateLateHours`):**
   - If `actualReturnMin <= scheduledEndMin`, returns `0` (on-time or early return).
   - Otherwise rounds up any started overdue hour using ceiling division on `60`-minute blocks:
     $$\text{lateHours} = \left\lceil \frac{\text{actualMin} - \text{schedEndMin}}{60} \right\rceil = \frac{(\text{actualMin} - \text{schedEndMin}) + 59}{60}$$
   - Example: Returning 3 hours 15 minutes late (`195` minutes) yields `(195 + 59) / 60 = 4` late hours -> `4 x Rs. 500 = Rs. 2,000.00`.

---

## Step 6: Bulletproof Console Input Handling (Lines 577–762)

Raw `scanf()` leaves trailing newlines and breaks into infinite loops on non-numeric input. Section 7 reads **every** input line safely via `fgets()`:

- **`readLine()`:** Reads a line, trims `\r\n`, and flushes excess characters when input exceeds the buffer.
- **`readIntInRange()` / `readDoubleInRange()`:** Parses with `strtol()` / `strtod()`, verifies no trailing junk characters (`*endPtr == '\0'`), checks bounds, and tracks `eofReached` so redirected/piped test scripts exit cleanly without hanging.
- **`readValidatedString()`:** Rejects empty strings, rejects the `|` delimiter (preventing corruption of pipe-delimited `.txt` files), enforces maximum length, and optionally disallows spaces.
- **`readOptionalId()`:** Lets the user type a custom unique ID or simply press Enter to auto-generate one (`VEH001`, `CUST001`).
- **`readValidDateOrDateTime()`:** Accepts **both** `YYYY-MM-DD` (automatically appending `09:00`) and full `YYYY-MM-DD HH:MM`, plus optional Enter-for-now default—making interactive testing fast while keeping hour-accurate late-fee billing.

---

## Step 7: Business Rules Engine & Status Sync (Lines 763–953)

All core vehicle rental business rules are enforced through dedicated helper functions:

1. **Unique IDs & Plate Numbers (Case-Insensitive):**
   - `findVehicleIndexById()`, `findVehicleIndexByPlate()`, `findCustomerIndexById()`, `findActiveRentalIndexById()`, `findMaintenanceIndexById()` use `strCaseEqual()` so `veh001` and `VEH001` are recognized as duplicates.
2. **Per-Type Fleet Capacity Guard (`countVehiclesByType`):**
   - Prevents registering more than 30 Motorcycles, 50 Cars, 25 SUVs, 20 Vans, or 10 Buses.
3. **Rented Vehicles Cannot Be Reserved (`hasActiveRentedRecord`):**
   - Checked explicitly in `reserveVehicle()` before prompting for dates.
4. **Vehicles Under Maintenance Cannot Be Rented or Reserved (`hasActiveMaintenance`):**
   - Checked in `reserveVehicle()`, `rentVehicle()` (both reservation pickup and direct walk-in), and `isVehicleAvailableForPeriod()`.
   - Conversely, `registerMaintenance()` refuses to place a currently `RENTED` or `RESERVED` vehicle into maintenance until it is returned or cancelled.
5. **No Overlapping Reservations or Rentals (`findOverlappingActiveRental`):**
   - Scans `activeRentals[]` for any `RENTAL_RESERVED` or `RENTAL_RENTED` record on the same vehicle whose time interval overlaps `[startDT, endDT)`, reporting the exact conflicting Rental ID and period.
6. **Single Source of Truth for Vehicle Status (`syncAllVehicleStatuses`):**
   - Recomputes every vehicle's status in priority order:
     `MAINTENANCE` (if active maintenance) → `RENTED` (if active rental) → `RESERVED` (if active reservation) → `AVAILABLE`.
   - Guarantees `vehicles.txt` can never drift out of sync with `rentals.txt` or `maintenance.txt`.

---

## Step 8: Text File Persistence Layer (Lines 954–1313)

### 8.1 Pipe-Delimited (`|`) File Formats

Every file starts with a `#` header line (skipped on load) and uses `|` as a field separator so descriptions and vehicle names containing spaces (e.g., `Toyota Land Cruiser`, `Brake pad replacement`) parse cleanly:

| File | Mode | Update Strategy | Record Format |
| :--- | :---: | :--- | :--- |
| `vehicles.txt` | `"r"` / `"w"` | Atomic `.tmp` + `remove()` + `rename()` | `VehicleID\|PlateNumber\|MakeModel\|Year\|Type\|DailyFee\|Status` |
| `customers.txt` | `"r"` / `"w"` | Atomic `.tmp` + `remove()` + `rename()` | `CustomerID\|Name\|Phone\|LicenseNo\|Email\|Type` |
| `rentals.txt` | `"r"` / `"w"` | Atomic `.tmp` + `remove()` + `rename()` | `RentalID\|VehID\|CustID\|VehType\|CustType\|StartDT\|EndDT\|Days\|DailyFee\|Base\|DiscRate\|DiscAmt\|Status` |
| `rental_history.txt` | `"r"` / `"a"` | **Append-only** (never overwritten!) | `RentalID\|VehID\|CustID\|VehType\|CustType\|StartDT\|EndDT\|ActualRetDT\|Days\|DailyFee\|Base\|DiscRate\|DiscAmt\|LateHrs\|LateFee\|FinalAmt\|Status` |
| `maintenance.txt` | `"r"` / `"w"` | Atomic `.tmp` + `remove()` + `rename()` | `MaintenanceID\|VehicleID\|Description\|StartDate\|EndDate\|Cost\|Status` |

### 8.2 Why Atomic Rewrites + Append-Only History?

1. **State Files (`vehicles.txt`, `customers.txt`, `rentals.txt`, `maintenance.txt`):**
   Records mutate over their lifecycle (e.g., a vehicle changes from `AVAILABLE` to `RENTED`, an active rental moves from `RESERVED` to `RENTED` and is removed upon return, and a maintenance job transitions from `IN_PROGRESS` to `COMPLETED` while keeping all historical maintenance rows). Writing to a `.tmp` file, checking `ferror(fp)`, closing, and calling `replaceFileAtomically()` prevents partial-write corruption.
2. **Historical Audit Log (`rental_history.txt`):**
   Completed returns and cancelled reservations are written by `appendRentalHistoryToFile()` using `"a"` mode so previous transactions can **never** be erased. `saveData()` on exit intentionally does not overwrite `rental_history.txt`.
3. **First-Run Safety:**
   If any `.txt` file does not exist on the first run, `fopen(..., "r")` returns `NULL` and the corresponding loader initializes cleanly with count `0` without crashing.

---

## Step 9: The 10 Menu Operations & Rental Lifecycle (Lines 1467–2435)

### Vehicle & Rental State Machine

```mermaid
stateDiagram-v2
    [*] --> AVAILABLE: Register Vehicle
    AVAILABLE --> RESERVED: Reserve Vehicle (Option 4)
    RESERVED --> AVAILABLE: Cancel Reservation (Option 5)
    RESERVED --> RENTED: Pickup Reservation (Option 6 -> 1)
    AVAILABLE --> RENTED: Direct Walk-in Rental (Option 6 -> 2)
    RENTED --> AVAILABLE: Return Vehicle & Pay (Option 7)
    RENTED --> RESERVED: Return Vehicle (if another future reservation exists)
    AVAILABLE --> MAINTENANCE: Register Maintenance (Option 8 -> 1)
    MAINTENANCE --> AVAILABLE: Complete Maintenance (Option 8 -> 2)
```

### Billing Formulas (`computeRentalCharges`, Line 945)

$$\text{Base Charge} = \text{Duration Days} \times \text{Daily Fee}$$

$$\text{Discount Amount} = \text{Base Charge} \times \frac{\text{Customer Discount \%}}{100}$$

$$\text{Late Charge} = \text{Late Hours} \times \text{Rs. } 500.00$$

$$\text{Final Payable} = (\text{Base Charge} - \text{Discount Amount}) + \text{Late Charge}$$

*(Customer discounts apply to the base rental charge; the Rs. 500/hour late return penalty is added in full without discount.)*

### Menu-by-Menu Walkthrough

1. **`1. Register Vehicle` (`registerVehicle`, line 1472):**
   Displays all 5 vehicle types with current `Registered / Capacity` counts and daily fees, enforces category capacity, accepts custom or auto-generated Vehicle ID (`VEH001`), rejects duplicate IDs and plate numbers, validates manufacture year (`1990–2030`), and saves to `vehicles.txt`.
2. **`2. Register Customer` (`registerCustomer`, line 1552):**
   Accepts custom or auto-generated Customer ID (`CUST001`), Name, Phone, Driving License/NIC, Email, and Customer Type (`Premium`, `Corporate`, `Registered`, `Guest`), and saves to `customers.txt`.
3. **`3. Check Availability` (`checkAvailability`, line 1610):**
   Sub-menu offering:
   - Current fleet availability summary table (Capacity, Registered, Available, Reserved, Rented, Maintenance, Daily Fee) + filtered vehicle list.
   - Period-based availability search (`YYYY-MM-DD` or `YYYY-MM-DD HH:MM`) excluding vehicles under maintenance, currently rented, or with overlapping reservations.
   - Registered customer directory.
4. **`4. Reserve Vehicle` (`reserveVehicle`, line 1711):**
   Verifies customer and vehicle exist, blocks if vehicle is `RENTED` or `MAINTENANCE`, validates `end > start`, blocks overlapping reservations/rentals, computes estimated base charge and discount, saves to `rentals.txt` and `vehicles.txt`.
5. **`5. Cancel Reservation` (`cancelReservation`, line 1824):**
   Lists active `RESERVED` bookings, prevents cancelling already-rented vehicles, logs the `CANCELLED` record to `rental_history.txt` via `"a"` mode, removes it from `rentals.txt`, and resyncs vehicle status.
6. **`6. Rent Vehicle` (`rentVehicle`, line 1885):**
   Supports two modes:
   - **Pickup Existing Reservation (`1`):** Converts a `RESERVED` record to `RENTED` (after verifying vehicle is neither under maintenance nor already rented).
   - **Direct Walk-in Rental (`2`):** Creates an immediate `RENTED` record after enforcing maintenance, rented, valid-period, and overlap rules.
7. **`7. Return Vehicle` (`returnVehicle`, line 2059):**
   Lists currently `RENTED` vehicles, accepts actual return date/time (validating `actualReturn >= startDateTime`), computes late hours and Rs. 500/hr penalty, prints a formatted **Vehicle Rental Payment Receipt**, appends the `COMPLETED` record to `rental_history.txt`, removes it from `rentals.txt`, and updates `vehicles.txt`.
8. **`8. Register Maintenance` (`registerMaintenance`, line 2142):**
   Sub-menu offering:
   - **Register Maintenance (`1`):** Places an available vehicle into `MAINTENANCE` (blocking if currently rented, reserved, or already in maintenance) and records `MNTxxxx` in `maintenance.txt`.
   - **Complete Maintenance (`2`):** Records completion date (`>= startDate`) and final cost, marks status `COMPLETED`, and returns the vehicle to `AVAILABLE`.
   - **View Maintenance History (`3`):** Displays all active and completed maintenance records.
9. **`9. View Statistics` (`viewStatistics`, line 2307):**
   Prints the complete operational and financial dashboard:
   - Fleet Status Summary (Available, Reserved, Rented, Under Maintenance)
   - Vehicle-Type-Wise Rental & Revenue Table (Motorcycle, Car, SUV, Van, Bus)
   - Customer-Type-Wise Registration, Completed Rentals & Revenue Table
   - Operational counts + Financial Totals (Base Charges, Discounts, Late Fees, Total Rental Revenue, Maintenance Cost)
10. **`10. Exit` (`mainMenu`, line 2475):**
    Calls `saveData()`, displays record counts for all 5 files, and exits cleanly.

---

## Step 10: Program Entry Point (`mainMenu` & `main`, Lines 2440–2502)

```c
int main(void) {
    printf("============================================================\n");
    printf("             VEHICLE RENTAL MANAGEMENT SYSTEM               \n");
    printf("============================================================\n");

    loadData();
    printf("[Startup] Data restored: %d vehicle(s), %d customer(s), "
           "%d active rental(s), %d historical record(s), %d maintenance record(s).\n",
           vehicleCount, customerCount, activeRentalCount,
           rentalHistoryCount, maintenanceCount);

    mainMenu();
    return 0;
}
```

Every write operation persists immediately to disk **and** exiting (via Option 10 or `EOF`) performs a final `saveData()` call—safeguarding against accidental termination and ensuring clean shutdown persistence.

---

## Step 11: Compiling, Running, and End-to-End Testing

### 11.1 Compile with Strict Warnings (Windows PowerShell + MinGW GCC)

```powershell
cd "04-vehicle-rental-management"
gcc -Wall -Wextra -Wpedantic -std=c11 -O2 -o vehicle_rental.exe vehicle_rental.c
```

Expected output: **0 warnings, 0 errors**.

### 11.2 Run the Application

```powershell
.\vehicle_rental.exe
```

### 11.3 Recommended End-to-End Test Walkthrough

Run these steps in order to test every operational workflow and persistence guarantee:

1. **Vehicle & Customer Registration (Options 1 & 2):**
   Register vehicles across types (e.g., `VEH001` Motorcycle, `VEH002` Car, `VEH003` SUV, `VEH004` Van, `VEH005` Bus) and customers across tiers (`CUST001` Premium 20%, `CUST002` Corporate 15%, `CUST003` Registered 10%, `CUST004` Guest 0%).
2. **Reservation & Overlap Prevention (Option 4):**
   Reserve `VEH002` (Car) for `CUST001` (`2026-12-10 09:00` to `2026-12-13 09:00`). Then attempt an overlapping reservation on `VEH002` (`2026-12-12` to `2026-12-15`) to demonstrate overlap rejection.
3. **Rental Pickup & "Rented Cannot Be Reserved" Rule (Options 6 & 4):**
   Convert `RNT0001` into an active rental (Option 6 → 1), then attempt to reserve `VEH002` (Option 4) to show the business rule rejection.
4. **Maintenance Restriction (Options 8, 6 & 4):**
   Register `VEH004` (Van) for maintenance (Option 8 → 1). Attempt to rent `VEH004` (Option 6 → 2) and reserve `VEH004` (Option 4) to capture the maintenance block error.
5. **On-Time & Late Return Billing (Option 7):**
   - Return `RNT0001` (Car, 3 days, Premium 20%) on time (`2026-12-13 09:00`) → `Rs. 15,000 - Rs. 3,000 = Rs. 12,000.00`.
   - Rent `VEH003` (SUV, 2 days, Corporate 15%) and return 3h 15m late (`2026-12-12 12:15`) → `Rs. 16,000 - Rs. 2,400 + Rs. 2,000 (4 hrs x Rs. 500) = Rs. 15,600.00`.
6. **Statistics Report (Option 9):**
   Capture the full fleet summary, vehicle-type-wise revenue table, customer-tier table, late fees, and total revenue.
7. **Data Persistence Across Restart (Option 10 → Reopen):**
   Exit via Option 10, restart `.\vehicle_rental.exe`, and capture the `[Startup] Data restored: ...` banner plus Option 9 verifying all vehicles, customers, active bookings, maintenance logs, and revenue history survived intact.

---

## Step 12: Architecture & Design Q&A

| Design Question | Direct Answer from `vehicle_rental.c` |
| :--- | :--- |
| **Why use arrays of structs?** | `Vehicle`, `Customer`, `RentalRecord`, and `MaintenanceRecord` group related heterogeneous fields into single logical records; arrays allow fast indexed iteration for searches, business-rule checks, and statistics. |
| **Why `"a"` for `rental_history.txt` vs. `.tmp` + `rename()` for `rentals.txt`?** | `rental_history.txt` is an append-only audit log — opening it with `"w"` would erase prior completed rentals, so `appendRentalHistoryToFile()` always uses `"a"`. `rentals.txt` stores active bookings whose statuses change or are removed upon return, so `saveActiveRentals()` writes `rentals.tmp` and swaps via `remove()` + `rename()`. |
| **How do you prevent a vehicle under maintenance from being rented?** | `hasActiveMaintenance()` scans `maintenanceLogs[]` for any `MAINT_IN_PROGRESS` record on that vehicle, and `syncAllVehicleStatuses()` sets the vehicle's status to `VEH_STATUS_MAINTENANCE`. Both `rentVehicle()` and `reserveVehicle()` reject any vehicle with that status. |
| **How do you prevent overlapping reservations?** | `intervalsOverlap()` converts `YYYY-MM-DD HH:MM` timestamps to monotonic integer minutes (`dateTimeToMinutes`) and tests `(start1 < end2) && (start2 < end1)` across all active `RESERVED` and `RENTED` bookings for that vehicle. |
| **How is the Rs. 500/hour late fee calculated?** | `calculateLateHours()` compares `actualReturnDateTime` against `endDateTime` in minutes. If overdue, `(overdueMin + 59) / 60` rounds up any partial hour to the next full hour and multiplies by `LATE_FEE_PER_HOUR` (`500.0`). |
| **How do you prevent duplicate IDs after restarting the program?** | Every loader (`loadVehicles`, `loadCustomers`, `loadActiveRentals`, `loadRentalHistory`, `loadMaintenance`) calls `updateSeqFromId()` so `nextVehicleSeq`, `nextCustomerSeq`, `nextRentalSeq`, and `nextMaintenanceSeq` always resume above the highest saved ID, and custom IDs are checked case-insensitively with `strCaseEqual()`. |
| **How do you prevent input buffer bugs?** | All console input goes through `readLine()` using `fgets()` (never raw `scanf()`), stripping `\r\n`, flushing excess characters, and validating integers/decimals with `strtol()`/`strtod()`. |
