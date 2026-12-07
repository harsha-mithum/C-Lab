# Step-by-Step Tutorial: Building the Cinema Ticket Booking & Seat Management System in C

This tutorial walks step by step through [cinema_management.c](./cinema_management.c) — a standalone **Cinema Ticket Booking and Seat Management System** in C.

> **Scenario:** A four-hall multiplex cinema needs a box-office application to schedule movies across halls with tiered seating (Normal, Silver, Gold, Platinum), render live 2D seat maps (`A1–J10`), enforce a 5-seat-per-transaction cap and show start-time cutoffs, release seats immediately on cancellation, and track movie revenue and hall occupancy.

By the end of this guide, you will understand how every module works, how 2D row/column seat allocation and pricing are implemented, how all five business rules and six text files operate together, and how to compile and test every scenario.

---

## Architecture Overview

The program follows a clean, 12-section modular C architecture:

```mermaid
flowchart TD
    Startup["1. Startup: loadAllData()"] --> FilesIn["Reads halls.txt, movies.txt, customers.txt,<br/>shows.txt, bookings.txt, booking_history.txt"]
    FilesIn --> Rebuild["rebuildAllShowSeatMaps()<br/>Reconstructs 2D seatMap[] from active bookings"]
    Rebuild --> Memory["In-Memory Arrays of Structs<br/>halls[], movies[], customers[],<br/>shows[], activeBookings[], bookingHistory[]"]
    Memory --> Menu["Main Menu Loop (Options 1-10)"]
    Menu --> Ops["Core Operations<br/>Add Movie / Register Customer / Create Show /<br/>View Shows / Seat Map / Book / Cancel / Print & Search / Stats"]
    Ops --> Rules["Business Rule Guards<br/>No Double Seat Booking, Fixed Hall Capacity,<br/>Max 5 Seats/Transaction, No Past-Show Booking,<br/>Immediate Seat Release on Cancel, Hall Overlap Check"]
    Rules --> StateSave["Atomic State Save (.tmp -> remove -> rename)<br/>halls.txt, movies.txt, customers.txt,<br/>shows.txt, bookings.txt"]
    Rules --> HistAppend["Append-Only Log ('a' mode)<br/>booking_history.txt (BOOKED & CANCELLED)"]
    Menu -->|Option 10: Exit| ExitSave["saveAllStateData() & Exit"]
```

### Section Map of `cinema_management.c`

| Section | Lines | Purpose |
| :--- | :---: | :--- |
| 1. Constants & Configuration | 44–86 | Hall capacities, seat prices, discount rates, transaction cap, 6 file names |
| 2. Enumerations & Structures | 87–182 | Domain models (`Hall`, `Movie`, `Customer`, `Show`, `Booking`, `BookingHistoryRecord`) |
| 3. Global State Arrays | 183–210 | In-memory record arrays, counters, and auto-ID sequence generators |
| 4. Function Declarations | 211–312 | Forward prototypes for all utilities, persistence, display, and menu operations |
| 5. Conversion & Configuration Helpers | 313–383 | Enum-to-string converters, seat category prices, customer discount rates |
| 6. String, Seat Code, Date & Time Utilities | 384–696 | Case-insensitive search, pipe splitting, seat parsing (`A01`–`J10`), `isShowStarted()` |
| 7. Safe Console Input Utilities | 697–871 | `fgets()`-based line reader, numeric range checks, phone/date/time validators |
| 8. Lookup, Hall Init & Business Rule Helpers | 872–1054 | Default 4-hall initializer, ID lookups, hall overlap guard, seat-map rebuilder |
| 9. File Loading & Saving Functions | 1055–1596 | Startup restoration, atomic `.tmp` writes, append-only `booking_history.txt` |
| 10. Display & Visual Seat Map Helpers | 1597–1844 | ASCII 2D seat grid (`[A01]` / `[XX]`), formatted admission ticket printer |
| 11. Core Menu Operations | 1845–2905 | Options 1–9, booking search submenu, full revenue/occupancy statistics, menu |
| 12. Main Function | 2906–2956 | Startup restoration banner, EOF-safe menu loop, clean state save on exit |

---

## Step 1: Headers, Constants, and Cinema Configuration (Lines 38–86)

All cinema configuration values are centralized as named `#define` constants at the top of the file—avoiding scattered magic numbers:

```c
#include <ctype.h>   /* isspace(), isdigit(), isalpha(), toupper(), tolower() */
#include <stdio.h>   /* FILE, fopen, fgets, fprintf, sscanf, snprintf, printf */
#include <stdlib.h>  /* strtol(), strtod(), atoi() for safe numeric parsing */
#include <string.h>  /* strcmp, strcpy, strlen, strchr, memmove, memset */
#include <time.h>    /* time(), localtime() for real-time show start checks */
```

### Cinema Halls & 2D Row/Column Layout

Because all four hall capacities (`100`, `80`, `60`, `50`) are exact multiples of `SEATS_PER_ROW` (`10`), every hall maps cleanly to a 10-column 2D grid (`A01`–`J10`), arranged from front (closest to the screen) to rear (premium seating):

| Hall | Capacity | Grid (`Rows × Cols`) | Normal (`Rs. 700`) | Silver (`Rs. 1,000`) | Gold (`Rs. 1,500`) | Platinum (`Rs. 2,000`) |
| :--- | :---: | :---: | :---: | :---: | :---: | :---: |
| **Hall 1** | 100 | `10 × 10` (Rows A–J) | Rows A–C (30) | Rows D–F (30) | Rows G–H (20) | Rows I–J (20) |
| **Hall 2** | 80 | `8 × 10` (Rows A–H) | Rows A–B (20) | Rows C–D (20) | Rows E–F (20) | Rows G–H (20) |
| **Hall 3** | 60 | `6 × 10` (Rows A–F) | Rows A–B (20) | Rows C–D (20) | Row E (10) | Row F (10) |
| **Hall 4** | 50 | `5 × 10` (Rows A–E) | Rows A–B (20) | Row C (10) | Row D (10) | Row E (10) |

### Seat Prices, Customer Discounts, and Transaction Limits

- **Seat Pricing Constants:**
  - `PRICE_PLATINUM` = `2000.0` (Rs. 2,000)
  - `PRICE_GOLD` = `1500.0` (Rs. 1,500)
  - `PRICE_SILVER` = `1000.0` (Rs. 1,000)
  - `PRICE_NORMAL` = `700.0` (Rs. 700)
- **Customer Discount Constants:**
  - `DISCOUNT_VIP` = `20.0` (20%)
  - `DISCOUNT_STUDENT` = `15.0` (15%)
  - `DISCOUNT_REGULAR` = `0.0` (0%)
- **Transaction & Scheduling Constants:**
  - `MAX_SEATS_PER_BOOKING` = `5` (enforces the max 5 seats per transaction rule)
  - `SHOW_TURNOVER_BUFFER_MIN` = `15` (15-minute cleaning gap between shows in the same hall)
- **Text File Constants:**
  - `movies.txt`, `halls.txt`, `shows.txt`, `customers.txt`, `bookings.txt`, `booking_history.txt`

> **Why this matters:** If cinema management updates the Platinum price, Student discount, or max seats per transaction, you update a single `#define` line and recompile.

---

## Step 2: Modeling Entities with `enum` and `struct` (Lines 87–182)

### 2.1 Enumerations (`typedef enum`)

Three enumerations replace fragile raw integers or strings:
- **`SeatCategory`:** `SEAT_PLATINUM`, `SEAT_GOLD`, `SEAT_SILVER`, `SEAT_NORMAL`
- **`CustomerCategory`:** `CUST_VIP`, `CUST_STUDENT`, `CUST_REGULAR`
- **`BookingStatus`:** `BOOKING_ACTIVE`, `BOOKING_CANCELLED`

### 2.2 Structures (`typedef struct`)

Six structures model the cinema's entities:

1. **`Hall`** — `hallId`, `name`, `capacity`, `rows`, `cols`, and category row counts (`normalRows`, `silverRows`, `goldRows`, `platinumRows`).
2. **`Movie`** — `movieId`, `title`, `genre`, `language`, `durationMinutes`, `rating`.
3. **`Customer`** — `customerId`, `name`, `phone`, `email`, `category`.
4. **`Show`** — `showId`, `movieId`, `hallId`, `showDate` (`YYYY-MM-DD`), `startTime` (`HH:MM`), `capacity`, `bookedSeatsCount`, and an in-memory seat occupancy array `unsigned char seatMap[MAX_HALL_CAPACITY]` (`0` = Available, `1` = Booked).
5. **`Booking`** — Active booking record storing `bookingId`, `showId`, `customerId`, `customerCategory`, `seatCount` (`1..5`), `seats[MAX_SEATS_PER_BOOKING][8]` (e.g., `"I01"`, `"I02"`), `subtotal`, `discountRate`, `discountAmount`, `finalAmount`, `bookingTimestamp`, and `status`.
6. **`BookingHistoryRecord`** — Immutable audit record appended to `booking_history.txt` on every `BOOKED` and `CANCELLED` event, storing `historyId`, `bookingId`, `eventType`, `showId`, `movieId`, `hallId`, `customerId`, `customerCategory`, `seatCount`, comma-separated `seatsList`, pricing fields, `eventTimestamp`, and `notes`.

---

## Step 3: In-Memory State Arrays & ID Sequences (Lines 183–210)

```c
static Hall halls[NUM_HALLS];
static Movie movies[MAX_MOVIES];
static Customer customers[MAX_CUSTOMERS];
static Show shows[MAX_SHOWS];
static Booking activeBookings[MAX_BOOKINGS];
static BookingHistoryRecord bookingHistory[MAX_HISTORY];
```

- Each array is paired with a live counter (`hallCount`, `movieCount`, `customerCount`, `showCount`, `activeBookingCount`, `historyCount`).
- Five auto-incrementing sequence counters generate clean IDs: `M001`, `C001`, `S001`, `B0001`, `H0001`.
- **Anti-Collision Detail:** `loadBookingHistory()` advances `nextBookingSeq` past the highest `Bxxxx` ID found in `booking_history.txt` *as well as* `bookings.txt`. Even if booking `B0002` is cancelled and removed from `bookings.txt`, restarting the program will never reuse `B0002`.

---

## Step 4: Conversion & Configuration Helpers (Lines 313–383)

Files store human-readable labels (`VIP`, `Student`, `Regular`, `ACTIVE`), while in-memory logic operates on type-safe enums. Section 5 provides bidirectional converters (`seatCategoryToStr` / `strToSeatCategory`, `customerCategoryToStr` / `strToCustomerCategory`, `bookingStatusToStr` / `strToBookingStatus`) plus `getSeatCategoryPrice()` and `getCustomerDiscountRate()`. Every `strTo*()` helper performs case-insensitive matching and returns `0` on invalid text so malformed lines are safely skipped.

---

## Step 5: 2D Seat Indexing, Normalization & Show Start-Time Checks (Lines 384–696)

1. **Flexible Seat Code Parsing (`parseSeatCodeForHall`, line 614):**
   Converts user input such as `a1`, `A1`, `A01`, or `j10` into:
   - 0-based row index (`row = toupper(ch) - 'A'`)
   - 1-based column number (`1..10`)
   - Flat index into `show.seatMap[]`:
     $$\text{seatIndex} = \text{row} \times \text{cols} + (\text{col} - 1)$$
   - Normalized 3-character code (`"A01"`, `"I02"`, `"J10"`).
   - Rejects out-of-bounds rows/columns for that specific hall (e.g., Row `F` is valid in Hall 3, but rejected in Hall 4 which only has Rows `A–E`).
2. **Row-to-Category Pricing (`getSeatCategoryForRow`, line 682):**
   Deterministically maps any row index to `SEAT_NORMAL`, `SEAT_SILVER`, `SEAT_GOLD`, or `SEAT_PLATINUM` using the hall's row-band counts.
3. **Real-Time Show Start Enforcement (`isShowStarted`, line 585):**
   Reads the live system clock via `time(NULL)` and `localtime()`, then compares `(showDate, startTime)` lexicographically/numerically against `(currentDate, currentTime)`. If the show's start timestamp is at or before the current clock time, `isShowStarted()` returns `1` and blocks new ticket bookings.
4. **Safe Pipe & CSV Parsing (`splitPipeFields`, `parseSeatListString`, `formatSeatListString`):**
   `splitPipeFields()` splits lines strictly on `|` without breaking on spaces inside movie titles/customer names or empty optional fields. `parseSeatListString()` and `formatSeatListString()` serialize multi-seat arrays (`{"I01", "I02", "G05"}` ↔ `"I01,I02,G05"`).

---

## Step 6: Bulletproof Console Input Utilities (Lines 697–871)

All console input avoids raw `scanf()` (which leaves stray `\n` or non-numeric characters in `stdin`). Section 7 implements `fgets()`-based helpers:

- **`readLine()`:** Reads safely into a fixed buffer, strips `\n`, flushes excess characters, and trims surrounding whitespace.
- **`readIntInRange()`:** Uses `strtol()` and checks `*endPtr == '\0'` so inputs like `3abc` are rejected. Returns `-1` cleanly on `EOF`.
- **`readValidatedString()`:** Blocks empty strings (when required), rejects the `|` delimiter so user text cannot corrupt pipe-delimited files, and enforces buffer limits.
- **`readValidatedPhone()`:** Validates 7–15 digits with optional `+`, `-`, and spaces.
- **`readValidDate()` & `readValidTimeSlot()`:** Enforce strict `YYYY-MM-DD` (including leap-year calendar validation via `isLeapYear()` / `daysInMonth()`) and 24-hour `HH:MM` (`00:00`–`23:59`).
- **`readYesNo()`:** Accepts `Y`/`YES`/`N`/`NO` case-insensitively.

---

## Step 7: Business Rules Engine & Seat Map Reconstruction (Lines 872–1054)

All five core cinema business rules (plus hall schedule conflict protection) are strictly enforced:

1. **No Duplicate Seat Booking (`bookTickets`, lines 2274–2287):**
   Checks both `shows[sIdx].seatMap[seatIdx] != 0` (already booked in another booking) **and** the current transaction's `selectedIndices[]` array (so entering `I01` and `i1` within the same booking is also caught).
2. **Fixed Show Capacity (`bookTickets`, lines 2205–2210 & 2236–2240):**
   Every show inherits its hall's fixed capacity (`100`, `80`, `60`, or `50`). Booking is blocked when `availSeats <= 0` or `numSeats > availSeats`.
3. **Maximum 5 Seats per Transaction (`bookTickets`, lines 2221–2243):**
   If the user enters more than `MAX_SEATS_PER_BOOKING` (`5`), the system prints `[Rule Violation] A customer can book a maximum of 5 seats per transaction.` and re-prompts.
4. **No Booking After Show Start Time (`bookTickets`, lines 2195–2202):**
   Calls `isShowStarted(&shows[sIdx])`. If the show has started (or is in the past), booking is immediately rejected before seat selection.
5. **Cancelled Seats Immediately Become Available (`cancelBooking`, lines 2443–2459):**
   Sets `shows[sIdx].seatMap[seatIdx] = 0` for every seat in the cancelled booking, decrements `shows[sIdx].bookedSeatsCount`, removes the record from `activeBookings[]`, saves `bookings.txt` and `shows.txt`, and appends a `CANCELLED` entry to `booking_history.txt`.
6. **Hall Schedule Overlap Guard (`findHallShowOverlap`, line 976):**
   Prevents scheduling two overlapping movies in the same hall on the same date, automatically accounting for movie duration plus a 15-minute cleaning buffer (`SHOW_TURNOVER_BUFFER_MIN`).
7. **Zero-Drift Seat Restoration (`rebuildAllShowSeatMaps`, line 1005):**
   On startup, `loadAllData()` clears every show's `seatMap[]` and rebuilds it directly from `activeBookings[]`. This guarantees that `shows[].seatMap`, `shows[].bookedSeatsCount`, and `bookings.txt` can never fall out of sync after a restart.

---

## Step 8: Text File Persistence Layer (Lines 1055–1596)

### 8.1 Pipe-Delimited (`|`) File Schemas

Every file begins with a `#` comment header (automatically skipped on load):

| File | Mode | Update Strategy | Record Format |
| :--- | :---: | :--- | :--- |
| `halls.txt` | `"r"` / `"w"` | Atomic `.tmp` + `remove()` + `rename()` | `HallID\|Name\|Capacity\|Rows\|Cols\|NormalRows\|SilverRows\|GoldRows\|PlatinumRows` |
| `movies.txt` | `"r"` / `"w"` | Atomic `.tmp` + `remove()` + `rename()` | `MovieID\|Title\|Genre\|Language\|DurationMin\|Rating` |
| `customers.txt` | `"r"` / `"w"` | Atomic `.tmp` + `remove()` + `rename()` | `CustomerID\|Name\|Phone\|Email\|Category` |
| `shows.txt` | `"r"` / `"w"` | Atomic `.tmp` + `remove()` + `rename()` | `ShowID\|MovieID\|HallID\|ShowDate\|StartTime\|Capacity\|BookedSeats` |
| `bookings.txt` | `"r"` / `"w"` | Atomic `.tmp` + `remove()` + `rename()` | `BookingID\|ShowID\|CustomerID\|Category\|SeatCount\|Seats\|Subtotal\|DiscRate\|DiscAmt\|Final\|Timestamp\|Status` |
| `booking_history.txt` | `"r"` / `"a"` | **Append-only** (never overwritten) | `HistID\|BookingID\|EventType\|ShowID\|MovieID\|HallID\|CustID\|Cat\|SeatCount\|Seats\|Sub\|DiscRate\|DiscAmt\|Final\|Timestamp\|Notes` |

### 8.2 Atomic State Saves vs. Append-Only History

- **State Files (`halls.txt`, `movies.txt`, `customers.txt`, `shows.txt`, `bookings.txt`):**
  Records can be added, updated (`bookedSeatsCount`), or removed (when an active booking is cancelled). Each saver writes to `*.tmp`, checks `ferror(fp)`, closes the file, removes the old target, and calls `rename()`—preventing partial-write corruption and working cleanly on Windows/MinGW.
- **History File (`booking_history.txt`):**
  `appendBookingHistoryRecord()` always opens `booking_history.txt` in `"a"` (append) mode and writes the `#` header only when the file is missing or empty (`fileIsMissingOrEmpty()`). Calling `saveAllStateData()` at exit deliberately **never** overwrites `booking_history.txt`, preserving every `BOOKED` and `CANCELLED` transaction permanently.

---

## Step 9: Booking Lifecycle & The 10 Menu Operations (Lines 1845–2905)

### Booking Lifecycle State Machine

```mermaid
stateDiagram-v2
    [*] --> ACTIVE: Book Tickets (Validates Show Time, Capacity, Max 5 Seats, Free Seats)
    ACTIVE --> ACTIVE: Print Ticket / Search Active Bookings
    ACTIVE --> CANCELLED: Cancel Booking (Frees SeatMap Slots & Appends CANCELLED History)
    CANCELLED --> [*]: Preserved Permanently in booking_history.txt
```

### Menu-by-Menu Walkthrough

1. **`1. Add Movie` (`addMovie`, line 1850):**
   Accepts a unique Movie ID (or press Enter for auto-generated `M001`, `M002`, ...), title, genre, language, duration (`30–360` minutes), and age rating; saves immediately to `movies.txt`.
2. **`2. Register Customer` (`registerCustomer`, line 1904):**
   Accepts a unique Customer ID (or Enter for `C001`, ...), name, validated phone, optional email, and tier (`1=VIP 20%`, `2=Student 15%`, `3=Regular 0%`); saves immediately to `customers.txt`.
3. **`3. Create Show` (`createShow`, line 1964):**
   Links a registered movie to one of the 4 halls (`1–4`), assigns a unique Show ID (`S001`, ...), validates `YYYY-MM-DD` date and `HH:MM` start time, checks hall schedule overlap (including 15-minute turnover), warns if the time is already in the past, and saves to `shows.txt`.
4. **`4. View Available Shows` (`viewAvailableShows`, line 2075):**
   Displays current system time and lets the user view either **Open & Bookable Shows Only** or **All Scheduled Shows** (tagged `OPEN`, `SOLD OUT`, or `STARTED`).
5. **`5. Check Seat Availability` (`checkSeatAvailability`, line 2116):**
   Calls `displaySeatMapForShow()` to draw the full 2D auditorium layout (`[  S C R E E N  ]`, row-by-row category & price labels, `[A01]` available vs. `[XX]` booked) plus per-category remaining counts.
6. **`6. Book Tickets` (`bookTickets`, line 2149):**
   Validates customer, show, start-time rule, capacity rule, max 5 seats rule, and per-seat availability/duplication, then computes the final ticket price:
   $$\text{Subtotal} = \sum_{k=1}^{n} \text{SeatPrice}(\text{seat}_k)$$
   $$\text{Discount Amount} = \text{Subtotal} \times \frac{\text{Discount \%}}{100}$$
   $$\text{Final Payable} = \text{Subtotal} - \text{Discount Amount}$$
   On confirmation, marks seats in `seatMap[]`, updates `shows.txt` and `bookings.txt`, appends a `BOOKED` record to `booking_history.txt`, and prints the formatted **Cinema Admission Ticket**.
7. **`7. Cancel Booking` (`cancelBooking`, line 2384):**
   Displays active bookings, confirms cancellation with an optional reason, frees all booked seats back to `0` in `seatMap[]`, removes the booking from `activeBookings[]`, updates `bookings.txt` & `shows.txt`, and appends a `CANCELLED` entry to `booking_history.txt`.
8. **`8. Print Ticket` (`printTicketAndSearchMenu`, line 2628 & `searchBookingsSubmenu`, line 2505):**
   Provides a 5-option submenu covering both ticket printing and booking search:
   - Print formatted admission ticket by Booking ID
   - Search booking records (by Booking ID, Customer ID/Name substring, or Show ID across active and historical logs)
   - View all active bookings
   - View complete append-only booking history log
9. **`9. View Statistics` (`viewStatistics`, line 2698):**
   Calculates and displays every operational and revenue metric:
   - Total bookings (all-time, active, cancelled)
   - Total tickets sold (active) and cancelled tickets (with cancelled value)
   - Total available seats across all scheduled shows
   - Gross sales, total discounts, and net revenue
   - **Revenue per movie** table & **Most Popular Movie** (ranked by active tickets sold, tie-broken by net revenue)
   - **Hall-wise occupancy percentage** table:
     $$\text{Occupancy \%} = \frac{\text{Seats Sold in Hall}}{\text{Total Offered Seats in Hall}} \times 100$$
   - Revenue & ticket breakdowns by customer category (`VIP`, `Student`, `Regular`) and seat category (`Platinum`, `Gold`, `Silver`, `Normal`)
10. **`10. Exit` (`main`, line 2943):**
    Calls `saveAllStateData()` to flush all five state files while leaving append-only `booking_history.txt` untouched.

---

## Step 10: Program Entry Point (`main`, Lines 2910–2956)

```c
int main(void) {
    int choice;
    loadAllData();
    /* Print startup banner showing restored counts across all 6 data files */
    ...
    do {
        displayMainMenu();
        choice = readIntInRange("\nEnter your choice (1-10): ", 1, 10);
        if (choice == -1) {
            saveAllStateData();
            break;
        }
        switch (choice) {
            /* Dispatch menu options 1..10 */
        }
    } while (choice != 10);
    return 0;
}
```

- Every write operation persists immediately **and** Option 10 saves again at exit, protecting data against unexpected crashes while ensuring a clean shutdown.
- Handling `choice == -1` guarantees graceful exit on `EOF` or piped automated test scripts.

---

## Step 11: Compiling, Running, and End-to-End Testing

### 11.1 Compile with Strict Warnings (Windows PowerShell + MinGW GCC)

```powershell
cd "05-cinema-management"
gcc -Wall -Wextra -Werror -std=c11 -O2 cinema_management.c -o cinema_management.exe
```

Expected result: **0 warnings, 0 errors**.

### 11.2 Run the Application

```powershell
.\cinema_management.exe
```

### 11.3 Recommended End-to-End Test Walkthrough

Run the following test flow to verify every cinema workflow and persistence guarantee:

1. **Movie & Customer Registration (Options 1 & 2):**
   - Register 3 movies (`M001` Interstellar, `M002` Inception, `M003` The Dark Knight). Attempt a duplicate ID (`M001`) to capture uniqueness validation.
   - Register customers across all 3 tiers (`C001` VIP – 20%, `C002` Student – 15%, `C003` Regular – 0%).
2. **Show Creation & Overlap Protection (Option 3):**
   - Create `S001` (`M001`, Hall 1 – 100 seats, future date `2026-12-20`, `18:30`).
   - Attempt an overlapping show in Hall 1 at `20:00` → capture the **Schedule Conflict** rejection.
   - Create `S002` (`M002`, Hall 4 – 50 seats, `2026-12-20`, `19:00`) and a past show `S003` (`M003`, Hall 2, `2026-12-01`, `10:00`) to test the start-time rule.
3. **View Shows & 2D Seat Availability Map (Options 4 & 5):**
   - View open shows (Option 4) and display the 100-seat Hall 1 visual map for `S001` (Option 5).
4. **Booking, Discounts & Business Rule Violations (Option 6):**
   - Attempt to book past show `S003` → capture the **`[Rule Violation] ... has already started`** message.
   - Book `C001` (VIP) on `S001`: try requesting `6` seats (capture the **max 5 seats** violation), then book `3` seats (`I01`, `I02`, `G05`) → capture Rs. 5,500 subtotal − 20% VIP discount = **Rs. 4,400.00** and the printed ticket (`B0001`).
   - Book `C002` (Student) on `S001`: attempt `I01` first → capture the **duplicate seat prevention** error, then book `D04` & `A01` → **Rs. 1,445.00** (`B0002`).
   - Book `C003` (Regular) on `S002` (Hall 4): book `E01` & `D01` → **Rs. 3,500.00** (`B0003`).
5. **Cancellation & Freed-Seat Verification (Option 7 → Option 5 / Option 6):**
   - Cancel `B0002` with reason `"Change of plans"`.
   - Re-book freed seat `D04` for `C002` (`B0004`, **Rs. 850.00**) to prove cancelled seats immediately become available again.
6. **Print Ticket, Search Records & Statistics (Options 8 & 9):**
   - Reprint ticket `B0001`, search `B0002` in booking history (showing both `BOOKED` and `CANCELLED` entries), and capture the full **Cinema Statistics** report (Option 9) showing revenue per movie, most popular movie (`Interstellar`), and hall-wise occupancy percentages.
7. **Data Restoration After Restart (Option 10 → Restart):**
   - Exit via Option 10, relaunch `.\cinema_management.exe`, capture the startup banner (`Halls: 4 | Movies: 3 | Customers: 3 | Shows: 3 | Active Bookings: 3 | History Events: 5`), inspect `S001`'s seat map (`[XX]` at `D04`, `G05`, `I01`, `I02`), and confirm Option 9 statistics match identically.

---

## Step 12: Architecture & Design Q&A

| Design Question | Direct Answer from `cinema_management.c` |
| :--- | :--- |
| **How are seats represented and mapped to prices?** | Each `Hall` defines `rows × cols` (`10` seats/row) and row bands (`normalRows`, `silverRows`, `goldRows`, `platinumRows`). Each `Show` keeps a flat `unsigned char seatMap[100]` indexed by `row * cols + (col - 1)`, and `getSeatCategoryForIndex()` computes the seat's price tier automatically. |
| **How do you prevent double-booking of a seat (including across restarts)?** | During booking, `bookTickets()` checks both `shows[sIdx].seatMap[seatIdx] != 0` and the current transaction's `selectedIndices[]`. On startup, `rebuildAllShowSeatMaps()` reconstructs every show's `seatMap[]` from `bookings.txt`, so previously booked seats stay locked after restarts. |
| **How is the "no booking after show start time" rule enforced?** | `isShowStarted()` reads the real system clock via `time(NULL)` and `localtime()` and compares the show's `YYYY-MM-DD` and `HH:MM` against current date/time before allowing seat selection. |
| **How do you enforce the maximum of 5 seats per transaction?** | `MAX_SEATS_PER_BOOKING` is defined as `5`, and `bookTickets()` explicitly rejects any seat quantity `> 5` (as well as any quantity exceeding remaining show capacity). |
| **What happens to files when a booking is cancelled?** | `cancelBooking()` clears those seats to `0` in `seatMap[]`, decrements `bookedSeatsCount`, removes the record from `activeBookings[]`, atomically rewrites `bookings.txt` and `shows.txt`, and appends a `CANCELLED` event to `booking_history.txt` in `"a"` mode. |
| **Why separate `bookings.txt` from `booking_history.txt`?** | `bookings.txt` stores only active bookings (mutable state rewritten safely via `.tmp` + `rename()`), while `booking_history.txt` is an append-only audit log (`fopen(..., "a")`) that preserves every booking and cancellation permanently for history searches and cancelled-ticket statistics. |
| **Why does `loadBookingHistory()` also update `nextBookingSeq`?** | If the latest booking is cancelled and removed from `bookings.txt`, reading `booking_history.txt` ensures the program still knows that ID was used and never assigns a duplicate `Bxxxx` ID after restarting. |
| **How is hall-wise occupancy percentage calculated?** | For each hall, `viewStatistics()` sums `shows[j].capacity` (offered seats) and `shows[j].bookedSeatsCount` (sold seats) across all shows scheduled in that hall, computing `(sold / offered) * 100.0` (safely guarding against division by zero when a hall has `0` shows). |
