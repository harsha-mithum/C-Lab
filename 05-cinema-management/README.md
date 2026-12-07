# Cinema Ticket Booking and Seat Management System

> **Source:** [cinema_management.c](./cinema_management.c) (2,956 lines) · **Tutorial:** [TUTORIAL.md](./TUTORIAL.md) · **Monorepo Index:** [C-Lab](../README.md)

A standalone C11 console application for managing cinema movies, four multi-tier halls, showtime scheduling, visual 2D seat maps (`A1`–`J10`), multi-seat ticket bookings (up to 5 seats per transaction), cancellations, ticket printing, movie/hall occupancy analytics, and text file persistence.

---

## Scenario

A four-screen multiplex cinema schedules multiple movies per day across halls of different capacities (100, 80, 60, and 50 seats), each divided into Normal, Silver, Gold, and Platinum row tiers. Box-office staff need an interactive visual seat map to let moviegoers pick up to five seats per transaction, block bookings once a show has started, prevent double-booked seats, apply VIP and Student discounts accurately, immediately release cancelled seats, and report movie revenue and hall occupancy percentages to cinema management.

---

## User Stories

- **As a Cinema Scheduler**, I want to register movies and assign them to Halls 1–4 while automatically preventing hall time overlaps, so that two films are never scheduled in the same hall simultaneously.
- **As a Box-Office Cashier**, I want to display a live 2D seat map (`[A1]` free vs. `[XX]` booked) and book 1 to 5 seats across any seat tier in a single transaction, so that customers can choose their preferred seats quickly without double-booking.
- **As a Moviegoer**, I want my VIP (20%) or Student (15%) discount applied automatically and a formatted ticket printed or reprinted anytime by Booking ID, so that entry to the hall is smooth.
- **As a Cinema Manager**, I want cancellations to free seats immediately while logging every booking and cancellation event in history, and I want revenue-per-movie, most-popular-movie, and hall-occupancy analytics, so that I can optimize showtime programming.

---

## System Configuration

### Cinema Halls & Row Layouts (10 Seats per Row)

| Hall | Total Capacity | Rows × Cols | Normal Rows | Silver Rows | Gold Rows | Platinum Rows |
| :--- | :---: | :---: | :---: | :---: | :---: | :---: |
| Hall 1 | 100 | 10 × 10 (`A–J`) | 3 (`A–C`) | 3 (`D–F`) | 2 (`G–H`) | 2 (`I–J`) |
| Hall 2 | 80 | 8 × 10 (`A–H`) | 2 (`A–B`) | 2 (`C–D`) | 2 (`E–F`) | 2 (`G–H`) |
| Hall 3 | 60 | 6 × 10 (`A–F`) | 2 (`A–B`) | 2 (`C–D`) | 1 (`E`) | 1 (`F`) |
| Hall 4 | 50 | 5 × 10 (`A–E`) | 2 (`A–B`) | 1 (`C`) | 1 (`D`) | 1 (`E`) |

### Seat Categories & Ticket Prices

| Seat Category | Ticket Price (Rs.) |
| :--- | :---: |
| Platinum | 2,000.00 |
| Gold | 1,500.00 |
| Silver | 1,000.00 |
| Normal | 700.00 |

### Customer Categories & Discounts

| Customer Category | Discount |
| :--- | :---: |
| VIP | 20% |
| Student | 15% |
| Regular | 0% |

- **Booking Limit:** Maximum **5 seats per transaction** (`MAX_SEATS_PER_BOOKING = 5`)

---

## Main Menu & Operations

```text
CINEMA MANAGEMENT SYSTEM
========================

1. Add Movie
2. Register Customer
3. Create Show
4. View Available Shows
5. Check Seat Availability
6. Book Tickets
7. Cancel Booking
8. Print Ticket
9. View Statistics
10. Exit
```

- **Add Movie / Register Customer:** Adds movies (`MovieID`, title, genre, language, duration, rating) and customers (`CustomerID`, name, phone, email, category).
- **Create Show:** Schedules a movie in one of the 4 halls on a `YYYY-MM-DD` date and `HH:MM` start time, checking for hall time conflicts.
- **View Available Shows:** Lists all scheduled shows with movie metadata, hall assignment, date/time, and remaining seat counts.
- **Check Seat Availability:** Renders a visual 2D seat map (`[A1]` available vs. `[XX]` booked) grouped by Normal/Silver/Gold/Platinum tiers.
- **Book Tickets:** Validates show start time has not passed, enforces the 5-seat transaction limit and per-seat uniqueness, supports mixing seat tiers in one transaction, computes discounts, updates `shows.txt` and `bookings.txt`, logs a `BOOKED` event to `booking_history.txt`, and prints the ticket.
- **Cancel Booking:** Releases all seats held by the booking back to available status, logs a `CANCELLED` event to `booking_history.txt`, and persists updates.
- **Print Ticket:** Searches booking records by Booking ID, Customer ID, or Show ID and prints formatted cinema tickets.
- **View Statistics:** Computes total tickets sold, available seats, active bookings, cancelled tickets, revenue per movie, most popular movie, and hall-wise occupancy percentage.

---

## Business Rules & Pricing

- **No Double-Booked Seats:** Every seat code (`A1`–`J10`) on a show can be booked at most once among active bookings.
- **Show Start-Time Guard:** Shows cannot be booked once their scheduled date and start time have passed.
- **5-Seat Transaction Cap:** A single booking transaction accepts between `1` and `5` unique seats.
- **Immediate Seat Release:** Cancelling a booking immediately frees all its seats on the show's seat map.
- **Ticket Pricing:**
  - `Subtotal = Sum(Seat Category Price for each selected seat)`
  - `Discount = Subtotal * (Customer Discount % / 100)`
  - `Final Payable = Subtotal - Discount`

---

## Data Models

- **Enums:** `SeatCategory`, `CustomerCategory`, `BookingStatus`
- **Structs:** `Hall`, `Movie`, `Customer`, `Show`, `Booking`, `BookingHistoryRecord`

---

## Data Persistence & File Formats

| File | Update Strategy | Record Schema |
| :--- | :--- | :--- |
| `movies.txt` | Atomic rewrite (`.tmp` → `rename`) | `MovieID\|Title\|Genre\|Language\|DurationMin\|Rating` |
| `halls.txt` | Atomic rewrite (`.tmp` → `rename`) | `HallID\|Name\|Capacity\|Rows\|Cols\|NormalRows\|SilverRows\|GoldRows\|PlatinumRows` |
| `shows.txt` | Atomic rewrite (`.tmp` → `rename`) | `ShowID\|MovieID\|HallID\|ShowDate\|StartTime\|Capacity\|BookedSeats` |
| `customers.txt` | Atomic rewrite (`.tmp` → `rename`) | `CustomerID\|Name\|Phone\|Email\|Category` |
| `bookings.txt` | Atomic rewrite (`.tmp` → `rename`) | `BookingID\|ShowID\|CustomerID\|CustomerCategory\|SeatCount\|Seats\|Subtotal\|DiscountRate\|DiscountAmount\|FinalAmount\|Timestamp\|Status` |
| `booking_history.txt` | **Append-only** (`"a"` mode) | `HistoryID\|BookingID\|EventType\|ShowID\|MovieID\|HallID\|CustomerID\|CustomerCategory\|SeatCount\|Seats\|Subtotal\|DiscountRate\|DiscountAmount\|FinalAmount\|Timestamp\|Notes` |

If `halls.txt` is missing on first run, all 4 cinema halls are initialized automatically.

---

## Build & Run

### Windows (PowerShell + MinGW GCC)

```powershell
cd 05-cinema-management
gcc -Wall -Wextra -Wpedantic -std=c11 -o cinema_management.exe cinema_management.c
.\cinema_management.exe
```

### Linux / macOS (GCC)

```bash
cd 05-cinema-management
gcc -Wall -Wextra -Wpedantic -std=c11 -o cinema_management cinema_management.c
./cinema_management
```

---

## Verification Checklist

1. Add a movie, register VIP/Student/Regular customers, and schedule a future show in Hall 1–4.
2. View the 2D seat map (`Option 5`) and book up to 5 seats across multiple tiers.
3. Attempt to re-book an already taken seat, book 6 seats in one transaction, or book a past showtime to verify all business rule guards.
4. Cancel a booking and confirm its seats reappear as available on the seat map and a `CANCELLED` audit row is appended to `booking_history.txt`.
5. Restart the program and verify shows, seat maps, bookings, and statistics restore cleanly.

---

## Further Reading

- **[TUTORIAL.md](./TUTORIAL.md)** — Full step-by-step guide covering 2D seat grid indexing, hall tier math, and design Q&A.
- **[PRACTICE_GUIDE.md](../PRACTICE_GUIDE.md)** — Shared C architecture patterns and file-handling reference across the monorepo.
