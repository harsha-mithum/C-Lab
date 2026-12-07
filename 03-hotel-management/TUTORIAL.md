# Step-by-Step Tutorial: Building the Hotel Reservation & Room Management System in C

This tutorial walks step by step through [hotel_management.c](./hotel_management.c) — a standalone **Hotel Reservation and Room Management System** in C.

> **Scenario:** A 100-room full-service hotel needs a front-desk management system to handle guest registration across four loyalty tiers (VIP, Corporate, Registered, Guest), enforce date-overlap protection across four room categories, support VIP priority preemption and automated waitlist promotion, calculate 24-hour cancellation fees and check-out invoices, and preserve full payment history.

By the end of this guide, you will understand how every part of the program works, why each design decision was made, and how to compile, test, and extend it cleanly.

---

## Architecture Overview

The program follows a clean, 11-section modular C architecture:

```mermaid
flowchart TD
    Startup["1. Startup: loadAllData()"] --> FilesIn["Reads rooms.txt, customers.txt,<br/>reservations.txt, payments.txt"]
    FilesIn --> Memory["In-Memory Arrays of Structs<br/>rooms[], customers[], reservations[], payments[]"]
    Memory --> Menu["Main Menu Loop (Options 1-10)"]
    Menu --> Ops["Business Operations<br/>Register / Book / Cancel / Check-in / Check-out / Reports"]
    Ops --> Rules["Business Rule Guards<br/>Overlap, Max 3 Bookings, VIP Priority, 24h Fee"]
    Rules --> StateSave["Atomic State Save (.tmp -> rename)<br/>customers.txt, rooms.txt, reservations.txt"]
    Rules --> PayAppend["Append-Only Log ('a' mode)<br/>payments.txt"]
    Menu -->|Option 10: Exit| ExitSave["saveAllStateData() & Exit"]
```

### Section Map of `hotel_management.c`

| Section | Lines | Purpose |
| :--- | :---: | :--- |
| 1. Constants & Configuration | 27–60 | Capacities, room rates, discounts, file names |
| 2. Enumerations & Structures | 62–138 | Domain models (`Customer`, `Room`, `Reservation`, `Payment`) |
| 3. Global State Arrays | 139–157 | In-memory record arrays, counters, ID sequence trackers |
| 4. Function Declarations | 158–240 | Forward prototypes for all helper and menu functions |
| 5. Conversion & Helper Utilities | 242–352 | Enum-to-string conversions, rates, capacities, priority ranks |
| 6. Date & Time Utilities | 353–458 | Leap years, `YYYY-MM-DD` parsing, day counts, overlap math |
| 7. Safe Console Input Utilities | 459–603 | Buffer-safe line reading, range checks, date/time validation |
| 8. Lookup & Business Rule Helpers | 604–783 | ID search, overlap check, VIP preemption, waitlist promotion |
| 9. File Loading & Saving Functions | 784–1118 | Startup loading, atomic temp-file saves, append-only payments |
| 10. Core Menu Operations | 1119–1984 | All 10 menu features, billing, search, statistics, revenue report |
| 11. Main Function | 1985–2026 | Application entry point, startup restore, menu dispatch loop |

---

## Step 1: Headers, Constants, and System Rules (Lines 19–60)

Every business rule value is defined as a named `#define` constant at the top of the file so there are **no magic numbers** scattered across functions:

```c
#include <ctype.h>   /* isspace() for trimming strings */
#include <stdio.h>   /* FILE, fopen, fgets, fprintf, sscanf, printf */
#include <stdlib.h>  /* strtol() for safe integer parsing */
#include <string.h>  /* strcmp, strcpy, strlen, strchr, memmove */
#include <time.h>    /* time(), localtime() for default current date/time */
```

Key configuration constants:
- **Room Capacities (Total 100):** `STANDARD_ROOMS 40`, `DELUXE_ROOMS 30`, `EXECUTIVE_ROOMS 20`, `SUITE_ROOMS 10`
- **Nightly Rates (Rs.):** `RATE_STANDARD 5000.0`, `RATE_DELUXE 8000.0`, `RATE_EXECUTIVE 12000.0`, `RATE_SUITE 20000.0`
- **Customer Discounts (%):** `DISCOUNT_VIP 25.0`, `DISCOUNT_CORPORATE 15.0`, `DISCOUNT_REGISTERED 10.0`, `DISCOUNT_GUEST 0.0`
- **Policy Limits:** `MAX_ACTIVE_RESERVATIONS 3`, `CANCELLATION_FEE_RATE 10.0`, `CHECKIN_HOUR 14` (2:00 PM standard check-in)
- **Data Files:** `customers.txt`, `rooms.txt`, `reservations.txt`, `payments.txt`

> **Why this matters:** If hotel management changes the Suite rate or VIP discount policy, you only update one `#define` line instead of hunting through the entire file.

---

## Step 2: Modeling Entities with `enum` and `struct` (Lines 62–138)

### 2.1 Enumerations (`typedef enum`)

Using `enum` instead of raw strings or arbitrary integers prevents typos and enables fast comparisons:

```c
typedef enum {
    CUST_VIP = 0,        /* Highest priority (0), 25% discount */
    CUST_CORPORATE = 1,  /* Priority 1, 15% discount */
    CUST_REGISTERED = 2, /* Priority 2, 10% discount */
    CUST_GUEST = 3       /* Lowest priority (3), 0% discount */
} CustomerCategory;
```

Notice a clever design choice: the enum values `0, 1, 2, 3` directly encode the required priority order `VIP > Corporate > Registered > Guest` (smaller integer = higher priority). That lets us loop `for (int priority = 0; priority <= 3; priority++)` when promoting waitlisted reservations!

The other enums model:
- `RoomCategory`: `ROOM_STANDARD`, `ROOM_DELUXE`, `ROOM_EXECUTIVE`, `ROOM_SUITE`
- `RoomStatus`: `ROOM_STATUS_AVAILABLE`, `ROOM_STATUS_RESERVED`, `ROOM_STATUS_OCCUPIED`
- `ReservationStatus`: `RES_RESERVED`, `RES_CHECKED_IN`, `RES_CHECKED_OUT`, `RES_CANCELLED`, `RES_WAITLISTED`

### 2.2 Structures (`typedef struct`)

Four core structures represent the hotel's entities:

1. **`Customer`** — Stores `customerId`, `name`, `phone`, `email`, and `category`.
2. **`Room`** — Stores `roomNumber` (`101–140`, `201–230`, `301–320`, `401–410`), `category`, `ratePerNight`, and current `status`.
3. **`Reservation`** — Links `reservationId`, `customerId`, `roomNumber` (`0` when waitlisted), `roomCategory`, `checkInDate`, `checkOutDate`, `nights`, financial fields (`roomCharge`, `discountAmount`, `cancellationFee`, `finalAmount`), and `status`.
4. **`Payment`** — Immutable historical transaction record storing `paymentId`, `reservationId`, `customerId`, `customerCategory`, `roomCategory`, `paymentType` (`CHECKOUT` or `CANCELLATION_FEE`), `nights`, financial breakdown, and `paymentDate`.

---

## Step 3: In-Memory State Arrays & ID Sequences (Lines 139–157)

```c
static Customer customers[MAX_CUSTOMERS];
static int customerCount = 0;

static Room rooms[MAX_ROOMS];
static int roomCount = 0;

static Reservation reservations[MAX_RESERVATIONS];
static int reservationCount = 0;

static Payment payments[MAX_PAYMENTS];
static int paymentCount = 0;

static int nextReservationSeq = 1;
static int nextPaymentSeq = 1;
```

- Each entity array has a matching `*Count` variable tracking how many slots are currently occupied.
- `nextReservationSeq` and `nextPaymentSeq` track the next auto-generated ID (`RES0001`, `PAY0001`, etc.). When loading files at startup, the program scans all existing IDs and advances these counters past the highest existing number so restarting the program never creates duplicate IDs.

---

## Step 4: Conversion & Lookup Utilities (Lines 242–352)

Text files store readable names like `Deluxe`, `VIP`, or `CHECKED_IN`, whereas the C program works with enums internally. Section 5 provides bidirectional converters:
- `roomCategoryToStr()` / `strToRoomCategory()`
- `customerCategoryToStr()` / `strToCustomerCategory()`
- `roomStatusToStr()` / `strToRoomStatus()`
- `reservationStatusToStr()` / `strToReservationStatus()`
- `getRoomCategoryRate()`, `getRoomCategoryCapacity()`, `getCustomerDiscountRate()`, `getCustomerPriorityRank()`

Each `strTo*()` function returns `1` on success and `0` on unrecognized text, protecting the loader against corrupted file entries.

---

## Step 5: Pure-C Calendar Date & Time Engine (Lines 353–458)

Date bugs are one of the most common pitfalls in portable C applications (for example, relying on POSIX-only `strptime()` which does not exist on Windows MinGW, or timezone/DST issues in `mktime()`). Section 6 solves this cleanly in pure standard C:

1. **Calendar Validation (`isLeapYear`, `daysInMonth`, `parseDate`):**
   - Validates exact `YYYY-MM-DD` format (length 10, dashes at index 4 and 7, no trailing junk via `%c`).
   - Rejects impossible dates like `2026-02-30` or `2026-13-01` while allowing `2028-02-29`.
2. **Serial Day Number (`dateToSerialDay`):**
   - Converts any Gregorian date into a single monotonically increasing integer day number.
   - `daysBetweenDates(start, end)` becomes a single subtraction: `serial(end) - serial(start)`.
3. **Exact Hotel Overlap Check (`datesOverlap`):**
   ```c
   return (start1 < end2) && (start2 < end1);
   ```
   - Hotel stays use half-open intervals `[checkIn, checkOut)`.
   - Example: Guest A stays `Dec 10` to `Dec 12` (`[10, 12)`) and Guest B stays `Dec 12` to `Dec 14` (`[12, 14)`). Here `10 < 14` is true, but `12 < 12` is **false** — so same-day turnover is correctly allowed!
   - Example: Guest A stays `Dec 10` to `Dec 12` and Guest C tries `Dec 11` to `Dec 14`. Both `10 < 14` and `11 < 12` are **true** — overlap detected and blocked!
4. **24-Hour Cancellation Math:**
   - Converts both the cancellation timestamp (`YYYY-MM-DD HH:MM`) and the scheduled check-in timestamp (`checkInDate` at `14:00`) into total minutes (`serialDay * 1440 + hour * 60 + minute`).
   - If `checkInMinutes - cancelMinutes <= 24 * 60`, the 10% cancellation fee applies.

---

## Step 6: Bulletproof Console Input Handling (Lines 459–603)

Standard `scanf("%d", &choice)` breaks easily when a user types `abc` (leaving bad characters in `stdin` and causing an infinite loop) or leaves a stray `\n` before a string prompt.

Section 7 eliminates every `scanf` bug by reading **every** user input with `fgets()`:
- **`readLine()`:** Reads a full line safely, strips `\r\n`, and flushes any extra characters if the user typed beyond the buffer limit.
- **`trimString()`:** Removes leading and trailing whitespace.
- **`readIntInRange()`:** Uses `strtol()` and verifies `*endPtr == '\0'` (rejects partial numbers like `12abc`) and `minVal <= val <= maxVal`.
- **`readValidatedString()`:** Rejects empty strings, rejects the `|` delimiter (so user text can never corrupt our pipe-delimited `.txt` files!), and optionally forbids spaces (for IDs, phone numbers, and emails).
- **`readValidDate()` / `readValidDateTimeOrNow()`:** Loops until a valid calendar date or `YYYY-MM-DD HH:MM` timestamp is provided, with optional Enter-for-default support.

---

## Step 7: Business Rules Engine & Helpers (Lines 604–783)

All four core hotel business rules are encapsulated as reusable functions:

1. **Duplicate Prevention & Lookups:**
   - `findCustomerIndexById()`, `findRoomIndexByNumber()`, `findReservationIndexById()` perform linear search across the struct arrays using `strcmp()`.
2. **Maximum 3 Active Reservations per Customer (`countActiveReservationsForCustomer`):**
   - Counts all reservations for a `customerId` whose status is `RES_RESERVED`, `RES_CHECKED_IN`, or `RES_WAITLISTED`.
   - `makeReservation()` rejects any booking if `activeCount >= 3`.
3. **No Double-Booking on Overlapping Dates (`isRoomAvailableForDates`):**
   - Checks every `RES_RESERVED` and `RES_CHECKED_IN` reservation on a given `roomNumber`.
   - Accepts an `ignoreResIndex` parameter so we can also check whether extending a current guest's stay during check-out would collide with another booking (without colliding with itself!).
4. **VIP Priority When Rooms Are Limited (`findPreemptableReservation` & `promoteWaitlistedReservations`):**
   - If all rooms in a category are booked for the requested dates and the requester is **VIP**, `findPreemptableReservation()` searches for the **lowest-priority** (`Guest` first, then `Registered`, then `Corporate`) un-checked-in (`RES_RESERVED`) overlapping booking whose room would otherwise be free for the VIP's dates.
   - Checked-in guests (`RES_CHECKED_IN`) and other VIPs are **never** preempted.
   - The preempted booking is moved to `RES_WAITLISTED` (`roomNumber = 0`) and the VIP receives the room.
   - Whenever any reservation is cancelled or checked out, `promoteWaitlistedReservations()` scans waitlisted bookings in strict priority order (`VIP -> Corporate -> Registered -> Guest`) and automatically assigns any newly freed room!
5. **Room Status Synchronization (`syncAllRoomStatuses`):**
   - Recomputes every room's status from live reservations (`OCCUPIED` if any reservation on it is `CHECKED_IN`, else `RESERVED` if any is `RESERVED`, else `AVAILABLE`), ensuring `rooms.txt` never drifts out of sync with `reservations.txt`.

---

## Step 8: Text File Persistence Layer (Lines 784–1118)

### 8.1 Pipe-Delimited (`|`) File Formats

Each file begins with a `#` header comment (skipped on load) and uses `|` as a field separator so names with spaces (`Nimal Perera`) parse cleanly via `sscanf("%59[^|]|...")`:

| File | Mode | Update Strategy | Record Format |
| :--- | :---: | :--- | :--- |
| `customers.txt` | `"r"` / `"w"` | Atomic `.tmp` + `remove()` + `rename()` | `CustomerID\|Name\|Phone\|Email\|Category` |
| `rooms.txt` | `"r"` / `"w"` | Atomic `.tmp` + `remove()` + `rename()` | `RoomNumber\|Category\|RatePerNight\|Status` |
| `reservations.txt` | `"r"` / `"w"` | Atomic `.tmp` + `remove()` + `rename()` | `ResID\|CustID\|Room\|Cat\|In\|Out\|Nights\|Charge\|Disc\|CancelFee\|Final\|Status` |
| `payments.txt` | `"r"` / `"a"` | **Append-only** (never overwritten!) | `PayID\|ResID\|CustID\|CustCat\|RoomCat\|Type\|Nights\|Gross\|Disc\|CancelFee\|Paid\|Date` |

### 8.2 Why Two Different Save Strategies?

1. **State Files (`customers.txt`, `rooms.txt`, `reservations.txt`):**
   Records change over time (e.g., a reservation transitions from `RESERVED` to `CHECKED_IN` to `CHECKED_OUT`). We write the updated array to a temporary file (`reservations.tmp`), verify `ferror(fp) == 0`, close it, delete the old file with `remove()`, and atomically swap the temp file into place with `rename()`. If a write fails partway, the original file remains intact!
2. **History File (`payments.txt`):**
   Payment history is an audit log. Using `"w"` would erase prior payment history! Instead, `appendPaymentRecord()` opens `payments.txt` in `"a"` (append) mode whenever a check-out or chargeable cancellation occurs, and `saveAllStateData()` on exit deliberately **never** overwrites `payments.txt`.

### 8.3 First-Run Safety

If `rooms.txt` does not exist on the very first run, `loadRooms()` automatically calls `initializeDefaultRooms()` to create all 100 rooms (`101–140`, `201–230`, `301–320`, `401–410`) and saves `rooms.txt`. Missing `customers.txt`, `reservations.txt`, or `payments.txt` files are treated gracefully as 0 records instead of crashing.

---

## Step 9: The 10 Menu Operations & Reservation Lifecycle (Lines 1119–1984)

### Reservation State Machine

```mermaid
stateDiagram-v2
    [*] --> RESERVED: Make Reservation (Room Available / VIP Preempts)
    [*] --> WAITLISTED: Make Reservation (Category Full & User Joins Waitlist)
    RESERVED --> WAITLISTED: Preempted by VIP Customer
    WAITLISTED --> RESERVED: Priority Promotion on Cancel/Check-out
    WAITLISTED --> CANCELLED: Cancel Reservation (Rs. 0 fee)
    RESERVED --> CANCELLED: Cancel Reservation (10% fee if <= 24h)
    RESERVED --> CHECKED_IN: Check-in Customer (Room -> OCCUPIED)
    CHECKED_IN --> CHECKED_OUT: Check-out Customer (Invoice + Append Payment)
    CANCELLED --> [*]
    CHECKED_OUT --> [*]
```

### Menu-by-Menu Walkthrough

1. **`1. Register Customer` (`registerCustomer`, line 1123):**
   Prompts for a unique Customer ID, Name, Phone, Email, and Category (`1–4`), saves immediately to `customers.txt`.
2. **`2. Check Room Availability` (`checkRoomAvailability`, line 1167):**
   Prompts for check-in/check-out dates, computes overlap-free room counts per category, displays nightly rate and estimated base cost, and optionally lists exact available room numbers for any category.
3. **`3. Make Reservation` (`makeReservation`, line 1234):**
   Verifies customer exists, enforces the 3-active-reservation cap, checks date availability, allows auto-assign or specific room selection, triggers VIP preemption or waitlist if full, computes estimated bill, saves `reservations.txt` and `rooms.txt`, and prints a confirmation slip.
4. **`4. Cancel Reservation` (`cancelReservation`, line 1396):**
   Only allows cancelling `RESERVED` or `WAITLISTED` bookings. Checks hours remaining before `checkInDate 14:00`:
   $$\text{Net Booking} = \text{Room Charge} - \text{Discount}$$
   $$\text{Cancellation Fee} = \begin{cases} 0.10 \times \text{Net Booking} & \text{if } \le 24\text{ hours before check-in} \\ 0 & \text{if } > 24\text{ hours before check-in} \end{cases}$$
   If a fee applies, appends a `CANCELLATION_FEE` payment record to `payments.txt`, updates status to `CANCELLED`, and promotes waitlisted bookings in priority order.
5. **`5. Check-in Customer` (`checkInCustomer`, line 1504):**
   Verifies reservation is `RESERVED` and the room is not currently `OCCUPIED`, transitions reservation to `CHECKED_IN` and room to `OCCUPIED`, and persists both files.
6. **`6. Check-out Customer` (`checkOutCustomer`, line 1551):**
   Verifies reservation is `CHECKED_IN`, accepts scheduled or actual check-out date (checking for overlaps if extended, charging a minimum of 1 night for same-day checkout), computes:
   $$\text{Room Charge} = \text{Nights Stayed} \times \text{Rate per Night}$$
   $$\text{Discount} = \text{Room Charge} \times \frac{\text{Discount \%}}{100}$$
   $$\text{Final Payable} = \text{Room Charge} - \text{Discount}$$
   Prints the formatted **Final Hotel Invoice**, appends a `CHECKOUT` record to `payments.txt`, frees/re-syncs the room, promotes waitlisted guests if applicable, and saves state files.
7. **`7. Search Reservation` (`searchReservationMenu`, line 1792):**
   Sub-menu offering:
   - Search by Reservation ID (`searchByReservationId`)
   - Display Customer Reservation History (`displayCustomerReservationHistory`)
   - List All Reservations (`displayAllReservations`)
   - List All Registered Customers (`displayAllCustomers`)
8. **`8. View Room Statistics` (`viewRoomStatistics`, line 1812):**
   Displays total/occupied/reserved/available rooms with percentages, category-wise room breakdown table, reservation counts by status, and reservation counts by customer tier.
9. **`9. View Revenue Report` (`viewRevenueReport`, line 1887):**
   Aggregates all records in `payments[]` to show all-time total revenue, checkout vs. cancellation fee split, total discounts granted, nights sold, revenue by customer tier, revenue by room category, and the full `payments.txt` transaction table.
10. **`10. Exit` (`main`, line 2015):**
    Calls `saveAllStateData()` (preserving append-only `payments.txt`) and exits cleanly.

---

## Step 10: Program Entry Point (`main`, Lines 1989–2026)

```c
int main(void) {
    loadAllData();
    /* Print restored record counts banner */
    ...
    do {
        displayMainMenu();
        choice = readIntInRange("\nEnter your choice (1-10): ", 1, 10);
        switch (choice) {
            /* Dispatch options 1..10 */
        }
    } while (choice != 10);
    return 0;
}
```

Every operation saves immediately after modifying data **and** Option 10 performs a final state save on exit—protecting against unexpected crashes while ensuring a clean shutdown.

---

## Step 11: Compiling, Running, and End-to-End Testing

### 11.1 Compile with Strict Warnings (Windows PowerShell + MinGW GCC)

```powershell
cd "03-hotel-management"
gcc -Wall -Wextra -Wpedantic -std=c11 -o hotel_management.exe hotel_management.c
```

Expected result: **0 warnings, 0 errors**.

### 11.2 Run the Application

```powershell
.\hotel_management.exe
```

### 11.3 Recommended End-to-End Test Walkthrough

Run through these actions in order to validate every core feature and persistence guarantee:
1. **Customer Registration (Option 1):** Register `C001` (VIP), `C002` (Corporate), `C003` (Registered), `C004` (Guest). Optionally try registering `C001` again to demonstrate duplicate ID rejection.
2. **Room Availability (Option 2):** Check `2026-12-10` to `2026-12-13` to display all 4 room categories, capacities, and nightly rates.
3. **Make Reservation (Option 3):** Book `C001` into a Deluxe room (`2026-12-10` to `2026-12-13`) showing the 25% VIP discount confirmation slip.
4. **Cancellation Fee Rule (Option 4):** Cancel a reservation within 24 hours of check-in (`14:00`) to show the 10% cancellation fee calculation.
5. **Check-in & Check-out Invoice (Options 5 & 6):** Check in `RES0001`, then check out `RES0001` to capture the full **Final Hotel Invoice**.
6. **Statistics & Revenue Reports (Options 8 & 9):** Capture both Room/Booking Statistics and Revenue & Payment History.
7. **Persistence Proof (Option 10 → Restart):** Exit via Option 10, run `.\hotel_management.exe` again, and capture the startup banner (`Restored Data -> Rooms: 100 | Customers: ...`) along with Option 8 & 9 showing all records and revenue preserved.

---

## Step 12: Architecture & Design Q&A

| Design Question | Direct Answer from `hotel_management.c` |
| :--- | :--- |
| **Why use arrays of structs?** | Each entity (`Customer`, `Room`, `Reservation`, `Payment`) groups heterogeneous fields into one logical record, and arrays allow indexed storage, linear search, and report aggregation in memory. |
| **Why `"a"` for `payments.txt` but `"w"` via `.tmp` for `reservations.txt`?** | `payments.txt` is historical transaction data — `"w"` would erase past logs, so `appendPaymentRecord()` always uses `"a"`. `reservations.txt` updates statuses in place, so `saveReservations()` writes to `reservations.tmp` and swaps via `remove()` + `rename()`. |
| **How do you prevent duplicate IDs?** | `registerCustomer()` checks `findCustomerIndexById()` before accepting an ID. Reservation/payment IDs use `generateNextReservationId()` / `generateNextPaymentId()` with sequence numbers restored from saved files at startup. |
| **How do you check date overlaps?** | `datesOverlap()` converts dates to Gregorian serial day numbers using `dateToSerialDay()` and checks `(start1 < end2) && (start2 < end1)`. |
| **How do you handle bad user input like letters for a menu choice?** | `readLine()` reads whole lines with `fgets()` (flushing extra characters) and `readIntInRange()` parses with `strtol()` checking that no trailing non-numeric characters remain and the value is in range. |
| **What happens if a file does not exist at startup?** | `fopen(..., "r")` returns `NULL`. Loaders safely return with count `0` (and `loadRooms()` automatically initializes all 100 hotel rooms and writes `rooms.txt`). |
| **How does VIP priority work?** | `findPreemptableReservation()` lets a VIP customer claim a room from the lowest-priority un-checked-in booking when a category is full, moving that booking to `WAITLISTED`; `promoteWaitlistedReservations()` later promotes waitlisted bookings in `VIP > Corporate > Registered > Guest` order. |
