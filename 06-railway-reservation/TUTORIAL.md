# Step-by-Step Tutorial: Building the Railway Ticket Reservation System in C

This tutorial walks step by step through [railway_reservation.c](./railway_reservation.c) — a standalone **Railway Ticket Reservation System** in C.

> **Scenario:** A national railway operator running five train classes (Express, Intercity, Normal, Night Mail, Luxury) needs a ticketing console system to manage routes and schedules, enforce dedicated 10% priority seating for Disabled passengers, prevent duplicate seat or journey bookings, maintain a priority-ordered waiting list with automatic promotion on cancellation, and report daily train-wise revenue.

By the end of this guide, you will understand how every module of the program works, why each design decision was made, how priority seating, waiting lists, duplicate prevention, and file persistence operate, and how to compile and test every scenario.

---

## Architecture Overview

The program follows a clean, 12-section modular C architecture:

```mermaid
flowchart TD
    Startup["1. Startup: loadAllData()"] --> FilesIn["Reads passengers.txt, trains.txt, schedules.txt,<br/>tickets.txt, ticket_history.txt"]
    FilesIn --> Memory["In-Memory Arrays of Structs<br/>passengers[], trains[], schedules[], tickets[], ticketHistory[]"]
    Memory --> Menu["Main Menu Loop (Options 1-10)"]
    Menu --> Ops["Core Operations<br/>Register / Add Train & Schedule / Search / Seat Map /<br/>Reserve / Cancel / View & Print / Waitlist / Statistics"]
    Ops --> Rules["Business Rule Guards<br/>Duplicate Seat Prevention, Duplicate Journey Block,<br/>Disabled Priority Zone, Priority Waiting List & Auto-Promotion"]
    Rules --> StateSave["Atomic State Save (.tmp -> rename)<br/>passengers.txt, trains.txt, schedules.txt, tickets.txt"]
    Rules --> HistAppend["Append-Only Log ('a' mode)<br/>ticket_history.txt (Cancelled & Completed)"]
    Menu -->|Option 10: Exit| ExitSave["saveAllStateData() & Exit"]
```

### Section Map of `railway_reservation.c`

| Section | Lines | Purpose |
| :--- | :---: | :--- |
| 1. Constants & Configuration | 45–91 | Train capacities, ticket prices, passenger discounts, priority zone %, file names |
| 2. Enumerations & Structures | 92–193 | Domain models (`Passenger`, `Train`, `Schedule`, `Ticket`, `TicketHistory`) |
| 3. Global State Arrays | 194–218 | In-memory record arrays, record counters, auto-ID & waitlist FIFO sequence counters |
| 4. Function Declarations | 219–329 | Forward prototypes for all helpers, persistence routines, and menu operations |
| 5. Conversion & Configuration Helpers | 330–567 | Enum-to-string converters, capacities, ticket prices, priority & discount lookups |
| 6. String, Date, Time & Parsing Utilities | 568–782 | Safe string copy, case-insensitive search, pipe splitting, `YYYY-MM-DD` & `HH:MM` validation |
| 7. Safe Console Input Utilities | 783–942 | `fgets()`-based input readers, integer range checks, phone/date/time validators |
| 8. Lookup & Business Rule Helpers | 943–1255 | Duplicate guards, priority seat zone allocation/relocation, priority waitlist promotion |
| 9. File Loading & Saving Functions | 1256–1671 | Startup restoration, atomic `.tmp` state saves, append-only `ticket_history.txt` |
| 10. Display Helpers | 1672–1874 | Config tables, schedule listings, visual seat map grid, formatted ticket receipts |
| 11. Core Menu Operations (Options 1–10) | 1875–3097 | All 10 menu options, journey completion archiving, revenue & train-wise statistics |
| 12. Main Function | 3098–3160 | Startup restore banner, EOF-safe menu dispatch loop, exit save |

---

## Step 1: Headers, Constants, and System Configuration (Lines 39–91)

All railway configuration parameters are centralized as `#define` constants at the top of the file—no magic numbers are scattered inside business logic:

```c
#include <ctype.h>   /* isspace(), isdigit(), tolower() for validation & matching */
#include <stdio.h>   /* FILE, fopen, fgets, fprintf, printf, remove, rename */
#include <stdlib.h>  /* strtol(), atoi(), atof() for safe numeric parsing */
#include <string.h>  /* strcmp, strlen, strchr, memmove, memcpy, memset */
#include <time.h>    /* time(), localtime() for default booking/archive dates */
```

### Train Categories, Capacities & Ticket Prices

| Train Type | Capacity Constant | Fixed Seats | Priority Zone (First 10%) | Price Constant | Ticket Price (Rs.) |
| :--- | :--- | :---: | :---: | :--- | :---: |
| Express | `CAP_EXPRESS` | 100 | Seats 1–10 | `PRICE_EXPRESS` | 1,500.00 |
| Intercity | `CAP_INTERCITY` | 150 | Seats 1–15 | `PRICE_INTERCITY` | 2,000.00 |
| Normal | `CAP_NORMAL` | 200 | Seats 1–20 | `PRICE_NORMAL` | 800.00 |
| Night Mail | `CAP_NIGHT_MAIL` | 120 | Seats 1–12 | `PRICE_NIGHT_MAIL` | 1,200.00 |
| Luxury | `CAP_LUXURY` | 80 | Seats 1–8 | `PRICE_LUXURY` | 3,000.00 |

### Passenger Categories, Priority Order & Discounts

- `DISCOUNT_DISABLED 50.0` (50% — Priority #1)
- `DISCOUNT_VIP 25.0` (25% — Priority #2)
- `DISCOUNT_SENIOR_CITIZEN 20.0` (20% — Priority #3)
- `DISCOUNT_REGULAR 0.0` (0% — Priority #4)
- `DISCOUNT_STUDENT 10.0` (10% — Priority #5)

### Data File Constants

- `passengers.txt`, `trains.txt`, `schedules.txt`, `tickets.txt`, `ticket_history.txt`

> **Why this matters:** If railway fare policy changes—such as updating Luxury ticket pricing or expanding the Disabled priority zone from 10% (`PRIORITY_SEAT_PERCENT`) to 15%—only a single `#define` needs changing.

---

## Step 2: Modeling Entities with `enum` and `struct` (Lines 92–193)

### 2.1 Enumerations (`typedef enum`)

```c
typedef enum {
    PASS_DISABLED = 0,       /* Priority 0 (Highest), 50% discount */
    PASS_VIP = 1,            /* Priority 1,           25% discount */
    PASS_SENIOR_CITIZEN = 2, /* Priority 2,           20% discount */
    PASS_REGULAR = 3,        /* Priority 3,            0% discount */
    PASS_STUDENT = 4         /* Priority 4 (Lowest),  10% discount */
} PassengerCategory;
```

Because the enum integers `0..4` directly encode the passenger priority hierarchy **`Disabled > VIP > Senior Citizen > Regular > Student`** (smaller integer = higher priority), both waiting-list sorting and automatic seat promotion compare `priorityRank` directly without brittle string comparisons.

Additional enums model:
- `TrainType`: `TRAIN_EXPRESS`, `TRAIN_INTERCITY`, `TRAIN_NORMAL`, `TRAIN_NIGHT_MAIL`, `TRAIN_LUXURY`
- `ScheduleStatus`: `SCHED_ACTIVE`, `SCHED_COMPLETED`
- `TicketStatus`: `TKT_CONFIRMED`, `TKT_WAITLISTED`, `TKT_CANCELLED`, `TKT_COMPLETED`
- `SeatZone`: `ZONE_NONE`, `ZONE_PRIORITY`, `ZONE_GENERAL`

### 2.2 Structures (`typedef struct`)

Five structures map directly to the five persistent text files:

1. **`Passenger`** — `passengerId`, `name`, `age`, `phone`, `category`.
2. **`Train`** — `trainId`, `trainName`, `type`, `seatCapacity`, `ticketPrice`.
3. **`Schedule`** — `scheduleId`, `trainId`, `source`, `destination`, `travelDate` (`YYYY-MM-DD`), `departureTime` (`HH:MM`), `arrivalTime` (`HH:MM`), `status`.
4. **`Ticket`** (Active reservations in `tickets.txt`) — `ticketId`, `scheduleId`, `trainId`, `passengerId`, `passengerCategory`, `priorityRank`, `seatNumber` (`1..seatCapacity` or `0` if waitlisted), `seatZone`, `bookingDate`, `basePrice`, `discountRate`, `discountAmount`, `finalAmount`, `status` (`CONFIRMED` or `WAITLISTED`), and `waitlistOrder` (monotonic FIFO tie-breaker).
5. **`TicketHistory`** (Archived tickets in `ticket_history.txt`) — preserves every field of a cancelled or completed ticket plus `archiveDate`, `finalStatus` (`CANCELLED` or `COMPLETED`), and `remarks`.

---

## Step 3: In-Memory State Arrays & Sequence Counters (Lines 194–218)

```c
static Passenger passengers[MAX_PASSENGERS];
static int passengerCount = 0;

static Train trains[MAX_TRAINS];
static int trainCount = 0;

static Schedule schedules[MAX_SCHEDULES];
static int scheduleCount = 0;

static Ticket tickets[MAX_TICKETS];
static int ticketCount = 0;

static TicketHistory ticketHistory[MAX_HISTORY];
static int historyCount = 0;

static int nextPassengerSeq = 1;
static int nextTrainSeq = 1;
static int nextScheduleSeq = 1;
static int nextTicketSeq = 1;
static int nextWaitlistSeq = 1;
```

- Every array is paired with a live `*Count` tracker.
- Auto-ID counters generate `P001`, `TR001`, `SCH001`, `TKT0001`.
- **Crucial detail:** On startup, `nextTicketSeq` is updated by scanning **both** `tickets.txt` and `ticket_history.txt`. That way, even if `TKT0005` was cancelled and moved to history, restarting the program will never reuse `TKT0005`.
- Likewise, `nextWaitlistSeq` restores the highest existing `waitlistOrder` from `tickets.txt` so FIFO ordering among same-priority waitlisted passengers survives restarts.

---

## Step 4: Conversion, String, Date/Time & Console Input Utilities (Lines 330–942)

1. **Bidirectional Enum Converters (Lines 330–567):**
   Text files store readable names (`Night Mail`, `Senior Citizen`, `CONFIRMED`, `PRIORITY`), while memory uses enums. Every `strTo*()` function matches case-insensitively and returns `1` on valid data or `0` on unrecognized tokens.
2. **Safe Pipe Splitting & String Copy (Lines 568–677):**
   - `safeCopyStr()` copies bounded null-terminated strings cleanly without triggering GCC truncation warnings.
   - `splitPipeFields()` splits each file record strictly at `|` delimiters so optional fields like `remarks` can be empty (`||`) without breaking `sscanf()`.
   - `equalsIgnoreCase()` and `containsIgnoreCase()` allow case-insensitive ID lookups (`p001` = `P001`) and partial station searches (`colombo` matches `Colombo Fort`).
3. **Pure-C Date & Time Validation (Lines 679–782):**
   - `parseDate()` enforces strict `YYYY-MM-DD` with leap-year validation (`isLeapYear()`, `daysInMonth()`).
   - `parseTimeSlot()` validates 24-hour `HH:MM` (`00:00`–`23:59`). Overnight trains (such as a `Night Mail` departing `20:00` and arriving `06:30`) are explicitly supported and labeled `(Next Day)` in the seat map header.
4. **Bulletproof `fgets()` Console Input (Lines 783–942):**
   - `readLine()` trims whitespace and flushes any line-overflow characters from `stdin`.
   - `readIntInRange()` uses `strtol()` with strict `*endPtr == '\0'` validation (rejecting partial numbers like `5abc`) and returns `-1` on `EOF`.
   - `readValidatedString()` rejects `|` so user input can never corrupt the pipe-delimited text files.
   - `readValidatedPhone()` checks for 7–15 digits allowing `+`, `-`, and spaces.

---

## Step 5: Business Rules Engine — Seat Allocation, Priority Seating & Waiting List (Lines 943–1255)

All six core railway business rules are enforced by dedicated, reusable helper functions:

1. **Duplicate Journey Prevention (`findPassengerTicketOnSchedule`, line 993):**
   Scans active `CONFIRMED` and `WAITLISTED` tickets for a matching `(passengerId, scheduleId)` pair. If found, booking is immediately blocked with the existing Ticket ID.
2. **Duplicate Seat Prevention (`findTicketBySeat`, line 1006):**
   Checks all `CONFIRMED` tickets on the target schedule for `seatNumber`. Manual requests for an already booked seat fail with a clear **`Duplicate Seat Prevented`** error.
3. **Fixed Train Seat Capacity (`countConfirmedSeats`, line 1020):**
   Compares occupied seats against `train->seatCapacity` (Express 100, Intercity 150, Normal 200, Night Mail 120, Luxury 80). No schedule can ever exceed its train's fixed seat capacity.
4. **Disabled Priority Seating (`allocateSeatForPassenger`, line 1121 & `relocateNonDisabledFromPrioritySeat`, line 1080):**
   - Every train designates its first 10% of seats (`1..prioCap`, e.g., Seats `1–10` on Express, `1–8` on Luxury) as the **Priority Accessible Zone**.
   - **Disabled passengers** auto-allocate into `1..prioCap` first. If all Priority seats are temporarily held by non-Disabled passengers (which only happens when the General Zone fills up) and a General seat later becomes free, `relocateNonDisabledFromPrioritySeat()` shifts the lowest-priority non-Disabled passenger to the free General seat so the Disabled passenger receives a Priority Accessible seat.
   - **Non-Disabled passengers** auto-allocate into the General Zone (`prioCap + 1 .. seatCapacity`) first. Manual selection of a Priority seat by a non-Disabled passenger is blocked while General seats remain free.
5. **Priority Waiting List (`reserveTicket`, line 2394 & `viewWaitingList`, line 2814):**
   When `occupied >= train->seatCapacity`, new bookings are offered entry onto the **Priority Waiting List** (`status = TKT_WAITLISTED`, `seatNumber = 0`, `waitlistOrder = nextWaitlistSeq++`).
6. **Cancellation Seat Release & Automatic Priority Promotion (`promoteHighestPriorityWaitlist`, line 1204):**
   When a `CONFIRMED` ticket is cancelled:
   - The ticket is archived to `ticket_history.txt` as `CANCELLED` and removed from `tickets.txt`.
   - `promoteHighestPriorityWaitlist()` scans all `WAITLISTED` tickets on that schedule, picking the lowest `priorityRank` (`Disabled = 0 < VIP = 1 < Senior Citizen = 2 < Regular = 3 < Student = 4`) and breaking ties by lowest `waitlistOrder` (FIFO).
   - That passenger is automatically promoted to `CONFIRMED` and assigned the freed seat (or a Priority Zone seat via relocation if the promoted passenger is `Disabled`). If no one is waitlisted, the seat immediately becomes available for normal booking.

---

## Step 6: Text File Persistence Layer (Lines 1256–1671)

### Pipe-Delimited (`|`) File Schemas

Every file starts with a `#` header comment (skipped during loading) and uses `|` as its delimiter:

| File | Mode | Update Strategy | Record Format |
| :--- | :---: | :--- | :--- |
| `passengers.txt` | `"r"` / `"w"` | Atomic `.tmp` + `remove()` + `rename()` | `PassengerID\|Name\|Age\|Phone\|Category` |
| `trains.txt` | `"r"` / `"w"` | Atomic `.tmp` + `remove()` + `rename()` | `TrainID\|TrainName\|TrainType\|SeatCapacity\|TicketPrice` |
| `schedules.txt` | `"r"` / `"w"` | Atomic `.tmp` + `remove()` + `rename()` | `ScheduleID\|TrainID\|Source\|Destination\|TravelDate\|DepartureTime\|ArrivalTime\|Status` |
| `tickets.txt` | `"r"` / `"w"` | Atomic `.tmp` + `remove()` + `rename()` | `TicketID\|ScheduleID\|TrainID\|PassengerID\|PassengerCategory\|PriorityRank\|SeatNumber\|SeatZone\|BookingDate\|BasePrice\|DiscountRate\|DiscountAmount\|FinalAmount\|Status\|WaitlistOrder` |
| `ticket_history.txt` | `"r"` / `"a"` | **Append-only** (never overwritten) | `TicketID\|ScheduleID\|TrainID\|PassengerID\|PassengerCategory\|PriorityRank\|SeatNumber\|SeatZone\|BookingDate\|ArchiveDate\|BasePrice\|DiscountRate\|DiscountAmount\|FinalAmount\|FinalStatus\|Remarks` |

### Why Separate State Files from `ticket_history.txt`?

1. **Active State Files (`passengers.txt`, `trains.txt`, `schedules.txt`, `tickets.txt`):**
   Active reservations change when seats are relocated, waitlisted passengers are promoted to `CONFIRMED`, or cancelled tickets are removed. Writing to a temporary file (`*.tmp`), verifying `ferror(fp)`, closing, calling `remove(target)`, and calling `rename(tmp, target)` guarantees crash-safe updates on Windows/MinGW.
2. **Append-Only Historical Log (`ticket_history.txt`):**
   Cancelled and completed tickets are permanent audit records. `appendTicketHistory()` always opens `ticket_history.txt` in `"a"` (append) mode and writes the header only if the file is new or empty (`writeFileHeaderIfEmpty()`). `saveAllStateData()` at exit intentionally **never** overwrites `ticket_history.txt`.

---

## Step 7: Ticket Lifecycle & The 10 Menu Operations (Lines 1875–3097)

### Ticket State Machine

```mermaid
stateDiagram-v2
    [*] --> CONFIRMED: Reserve Ticket (Seat Available)
    [*] --> WAITLISTED: Reserve Ticket (Train Full -> Joins Waitlist)
    WAITLISTED --> CONFIRMED: Highest-Priority Auto-Promotion on Cancellation
    CONFIRMED --> CANCELLED: Cancel Ticket (Append to ticket_history.txt & Release Seat)
    WAITLISTED --> CANCELLED: Cancel Waitlisted Ticket (Append to ticket_history.txt)
    CONFIRMED --> COMPLETED: Complete Schedule (Archive to ticket_history.txt)
    WAITLISTED --> CANCELLED: Complete Schedule (Departed While Waitlisted)
    CANCELLED --> [*]
    COMPLETED --> [*]
```

### Fare Calculation Formula

For every ticket reservation, Section 11 computes:

$$\text{Discount Amount} = \text{Base Ticket Price} \times \frac{\text{Category Discount \%}}{100}$$

$$\text{Final Payable Amount} = \text{Base Ticket Price} - \text{Discount Amount}$$

For example, a **Disabled** passenger (50% discount) booking an **Express** train (Rs. 1,500.00) pays Rs. 750.00; a **VIP** passenger (25% discount) on the same train pays Rs. 1,125.00.

### Menu-by-Menu Walkthrough

1. **`1. Register Passenger` (`registerPassenger`, line 1880):**
   Accepts a custom unique Passenger ID (or Enter to auto-generate `P001`, `P002`, ...), validates name, age (`1–120`), phone, and passenger category (`1–5`), and saves immediately to `passengers.txt`.
2. **`2. Add Train` (`addTrainAndScheduleMenu`, line 2164):**
   Provides a clean sub-menu to:
   - Register a new train (`addNewTrain`, line 1951), automatically applying fixed seat capacity & ticket price from the train type configuration table, with an optional prompt to create its first journey schedule immediately.
   - Add a journey schedule to an existing train (`addNewSchedule`, line 2017), validating source != destination, calendar dates, 24-hour times, and preventing duplicate schedules for the same train/date/departure.
   - View all registered trains and schedules (`listAllTrainsAndSchedules`, line 2146).
3. **`3. Search Trains` (`searchTrains`, line 2190):**
   Searches active schedules by source and destination (case-insensitive substring match) with an optional travel date filter, or lists all active schedules with live seat availability and waiting-list counts.
4. **`4. Check Seat Availability` (`checkSeatAvailability`, line 2278):**
   Displays a detailed availability summary and a visual 10-column ASCII seat map (`displaySeatMap`, line 1737) showing `[P]` Free Priority, `[.]` Free General, `[D]` Disabled Occupied, and `[X]` Occupied seats.
5. **`5. Reserve Ticket` (`reserveTicket`, line 2310):**
   Validates passenger and active schedule, enforces duplicate-journey prevention, supports auto-allocation (`0`) or manual seat picking (`1..seatCapacity`), enforces duplicate-seat prevention and Disabled priority seating, places bookings on the Priority Waiting List when full, prints a formatted **Railway Ticket Receipt**, and saves to `tickets.txt`.
6. **`6. Cancel Ticket` (`cancelTicket`, line 2472):**
   Displays the ticket, confirms cancellation with a reason, appends the cancelled record to `ticket_history.txt`, removes it from `tickets.txt`, releases the seat, and automatically promotes the highest-priority waitlisted passenger on that schedule.
7. **`7. View Ticket` (`viewTicketMenu`, line 2671):**
   Sub-menu supporting:
   - Print ticket receipt by Ticket ID (searches both active `tickets[]` and archived `ticketHistory[]`)
   - Search all active & historical reservations by Passenger ID
   - Search all active reservations by Schedule ID
   - List all active reservations
   - View archived `ticket_history.txt` records (Cancelled & Completed)
   - Complete a journey schedule (`completeScheduleJourney`, line 2582), archiving confirmed tickets as `COMPLETED` in `ticket_history.txt`
8. **`8. View Waiting List` (`viewWaitingList`, line 2814):**
   Displays waitlisted passengers (for one schedule or all schedules) sorted strictly in priority order **`Disabled > VIP > Senior Citizen > Regular > Student`** with FIFO tie-breaking.
9. **`9. View Revenue Statistics` (`viewRevenueStatistics`, line 2894):**
   Prompts for a date (default: today) and prints:
   - System & Seat Summary (passengers, trains, active/completed schedules, total capacity, occupied seats, available seats, waiting-list count, confirmed/completed/cancelled tickets)
   - Daily & All-Time Revenue Report (Gross ticket charges, total discounts granted, net revenue across confirmed + completed tickets)
   - Train-Wise Passenger & Revenue Statistics table
   - Passenger Category Breakdown table
10. **`10. Exit` (`main`, line 3150):**
    Calls `saveAllStateData()` to save `passengers.txt`, `trains.txt`, `schedules.txt`, and `tickets.txt` while keeping `ticket_history.txt` intact.

---

## Step 8: Program Entry Point (`main`, Lines 3102–3160)

```c
int main(void) {
    loadAllData();
    printf(" Restored Data -> Passengers: %d | Trains: %d | Schedules: %d | Active Tickets: %d | History: %d\n",
           passengerCount, trainCount, scheduleCount, ticketCount, historyCount);
    do {
        displayMainMenu();
        choice = readIntInRange("\nEnter your choice (1-10): ", 1, 10);
        if (choice == -1) {
            saveAllStateData();
            break;
        }
        /* Dispatch options 1..10 */
    } while (choice != 10);
    return 0;
}
```

- Every mutating action persists immediately **and** Option 10 saves again on exit, protecting data against unexpected crashes while ensuring clean shutdown persistence.
- Checking `choice == -1` guarantees a clean save and exit even if input comes from a piped test script.

---

## Step 9: Compiling, Running, and End-to-End Testing

### 9.1 Compile with Strict Warnings (Windows PowerShell + MinGW GCC)

```powershell
cd "06-railway-reservation"
gcc -Wall -Wextra -Werror -std=c11 -O2 railway_reservation.c -o railway_reservation.exe
```

Expected output: **0 warnings, 0 errors**.

### 9.2 Run the Application

```powershell
.\railway_reservation.exe
```

### 9.3 Recommended End-to-End Test Walkthrough

Run through the following steps to verify every ticketing, priority, waitlist, and persistence rule:

1. **Passenger & Train/Schedule Setup (Options 1 & 2):**
   Register passengers across all 5 categories (`P001` Disabled, `P002` VIP, `P003` Senior Citizen, `P004` Regular, `P005` Student) and add trains & schedules (e.g., `TR001` Express `Colombo Fort -> Kandy`, `TR005` Luxury `Colombo Fort -> Ella`).
2. **Search Trains & Visual Seat Availability (Options 3 & 4):**
   Search `Colombo` → `Kandy` (Option 3), then inspect `SCH001` (Option 4) showing Priority Zone (`1–10`) and General Zone (`11–100`).
3. **Priority Seating & Duplicate-Seat Prevention (Option 5):**
   - Attempt to book Seat `#1` for `P004` (Regular) → capture the **`Priority Seating Rule`** block, then reserve Seat `#11`.
   - Attempt to book Seat `#11` for `P002` (VIP) → capture the **`Duplicate Seat Prevented`** error, then auto-allocate (`0`) to Seat `#12`.
   - Auto-allocate (`0`) for `P001` (Disabled) → capture **Priority Seat `#1 (PRIORITY) [ACCESSIBLE]`** and the **50% discount** receipt.
   - Attempt to book `SCH001` a second time for `P004` → capture **`[Blocked - Duplicate Journey]`**.
4. **Ticket Printing, Cancellation & Waiting-List Promotion (Options 6, 7, 8):**
   - Print a ticket receipt (Option 7 → 1).
   - Cancel a ticket (Option 6) to show it appended to `ticket_history.txt` and its seat released (or automatically promoted to the highest-priority waitlisted passenger when a train is full).
   - View the priority-sorted Waiting List (Option 8).
5. **Revenue & Train-Wise Statistics (Option 9):**
   Capture the daily/all-time revenue report, train-wise table, and passenger-category breakdown.
6. **Data Restoration After Restart (Option 10 → Restart):**
   Exit via Option 10, relaunch `.\railway_reservation.exe`, and capture the startup banner (`Restored Data -> Passengers: ... | Trains: ... | Schedules: ... | Active Tickets: ... | History: ...`) followed by Option 9 confirming all active reservations, historical cancellations, and revenue figures survived intact.

---

## Step 10: Architecture & Design Q&A

| Design Question | Direct Answer from `railway_reservation.c` |
| :--- | :--- |
| **Why separate `trains.txt` and `schedules.txt`?** | One physical train (`TR001`, Express, 100 seats, Rs. 1,500) can operate multiple dated journeys (`SCH001` on Dec 15, `SCH002` on Dec 16). Separating them avoids repeating train configuration data and keeps each journey's seat map independent. |
| **How do you prevent double-booking a seat or booking the same journey twice?** | `findTicketBySeat()` checks all `CONFIRMED` tickets for `(scheduleId, seatNumber)` before allocation, and `findPassengerTicketOnSchedule()` blocks any passenger who already has a `CONFIRMED` or `WAITLISTED` ticket on that `scheduleId`. |
| **How is Disabled priority seating implemented?** | Each train reserves its first 10% of seats (`getPrioritySeatCount()`, Seats `1..prioCap`) as the Priority Accessible Zone. Non-Disabled passengers cannot select Priority seats while General seats remain free, and `relocateNonDisabledFromPrioritySeat()` relocates any non-Disabled occupant in the Priority Zone to a free General seat whenever a Disabled passenger needs an accessible seat. |
| **How does the waiting list enforce `Disabled > VIP > Senior Citizen > Regular > Student`?** | The `PassengerCategory` enum assigns `0..4` in exact priority order (`priorityRank`). When a confirmed seat is cancelled, `promoteHighestPriorityWaitlist()` selects the waitlisted ticket on that schedule with the smallest `priorityRank`, breaking ties by smallest `waitlistOrder` (FIFO). |
| **Why use `"a"` mode for `ticket_history.txt` and `.tmp` + `rename()` for `tickets.txt`?** | `ticket_history.txt` is an immutable log of cancelled and completed tickets—opening with `"w"` would erase past records, so `appendTicketHistory()` always uses `"a"`. `tickets.txt` changes as tickets are cancelled or promoted, so `saveTickets()` writes to `tickets.tmp`, checks `ferror()`, removes the old file, and renames atomically. |
| **How do you prevent ID collisions after restarting the program?** | `loadTickets()` and `loadTicketHistory()` both inspect every loaded `TKTxxxx` ID via `extractSequenceNumber()` and advance `nextTicketSeq` past the maximum seen ID, so archived ticket IDs are never reused. |
| **Why use `splitPipeFields()` instead of `sscanf("%[^|]|...")`?** | `%[^|]` stops matching if an optional field (such as `Remarks` in `ticket_history.txt`) is empty between two pipes (`||`). `splitPipeFields()` splits strictly on `|`, safely handling empty fields and spaces inside names or station titles. |
| **How do you protect against invalid console input?** | Every prompt uses `fgets()` via `readLine()` instead of raw `scanf()`, parses numbers with `strtol()` checking `*endPtr == '\0'`, validates calendar dates/times, and rejects `|` so user input cannot corrupt data files. |
