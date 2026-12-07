# Railway Ticket Reservation System

> **Source:** [railway_reservation.c](./railway_reservation.c) (3,160 lines) · **Tutorial:** [TUTORIAL.md](./TUTORIAL.md) · **Monorepo Index:** [C-Lab](../README.md)

A standalone C11 console application for managing railway trains, journey schedules, passenger registrations, seat allocation with dedicated priority seating for Disabled passengers, priority-ordered waiting lists with automatic promotion on cancellation, ticketing, revenue analytics, and text file persistence.

---

## Scenario

A national railway operator dispatches five classes of passenger trains—Express, Intercity, Normal, Night Mail, and Luxury—across daily inter-city routes. High passenger demand requires strict seat-capacity enforcement, guaranteed priority seating (`10%` of each train's seats) for Disabled passengers, fare discounts across five passenger categories, prevention of duplicate bookings per passenger per journey, and an automated priority waiting list that promotes the highest-priority waiting passenger (`Disabled > VIP > Senior Citizen > Regular > Student`) the moment a confirmed ticket is cancelled.

---

## User Stories

- **As a Station Master**, I want to register trains with type-based capacities and fares and schedule routes by source, destination, date, and departure/arrival times, so that ticketing counters always sell against accurate timetables.
- **As a Disabled Passenger**, I want priority access to the train's dedicated priority seat zone (`10%` of capacity) and my 50% concession discount applied automatically, so that accessible seating is reliably reserved for me.
- **As a Ticket Counter Agent**, I want the system to block duplicate seat assignments and duplicate passenger bookings on the same journey, and automatically place overflow passengers onto a priority-ordered waiting list, so that sold-out trains stay fair and organized.
- **As a Railway Operations Analyst**, I want cancellations to immediately promote the highest-priority waitlisted passenger into the freed seat, archive cancelled records into `ticket_history.txt`, and display daily revenue and train-wise passenger statistics, so that occupancy and revenue stay maximized.

---

## System Configuration

### Train Categories, Capacities & Ticket Prices

| Train Type | Seat Capacity | Base Ticket Price (Rs.) | Priority Seats (10%) |
| :--- | :---: | :---: | :---: |
| Express | 100 | 1,500.00 | Seats `1–10` |
| Intercity | 150 | 2,000.00 | Seats `1–15` |
| Normal | 200 | 800.00 | Seats `1–20` |
| Night Mail | 120 | 1,200.00 | Seats `1–12` |
| Luxury | 80 | 3,000.00 | Seats `1–8` |

### Passenger Categories, Priority & Discounts

Priority order: **`Disabled > VIP > Senior Citizen > Regular > Student`**

| Passenger Category | Priority Rank | Discount |
| :--- | :---: | :---: |
| Disabled | 1 (Highest) | 50% |
| VIP | 2 | 25% |
| Senior Citizen | 3 | 20% |
| Regular | 4 | 0% |
| Student | 5 (Lowest) | 10% |

---

## Main Menu & Operations

```text
RAILWAY RESERVATION SYSTEM
==========================

1. Register Passenger
2. Add Train
3. Search Trains
4. Check Seat Availability
5. Reserve Ticket
6. Cancel Ticket
7. View Ticket
8. View Waiting List
9. View Revenue Statistics
10. Exit
```

- **Register Passenger:** Creates passenger records (`PassengerID`, name, age, phone, category) with duplicate ID checks.
- **Add Train:** Registers trains (with type-driven capacity and base fare) and journey schedules (`ScheduleID`, source, destination, travel date, departure/arrival times).
- **Search Trains:** Finds active train schedules matching source and destination stations (case-insensitive).
- **Check Seat Availability:** Displays total, occupied, available, priority-zone, and waitlisted seat counts for a selected schedule.
- **Reserve Ticket:** Prevents duplicate passenger bookings on the same journey, assigns priority-zone seats (`PRIORITY_SEAT_PERCENT = 10%`) to Disabled passengers, prevents double-booked seats, places passengers on a priority waiting list when full, calculates discounts, and prints a formatted railway ticket.
- **Cancel Ticket:** Releases the cancelled seat, archives the cancelled ticket to `ticket_history.txt`, and automatically promotes the highest-priority waitlisted passenger (`Disabled > VIP > Senior Citizen > Regular > Student`, FIFO within same priority) into the freed seat.
- **View Ticket:** Searches reservations by Ticket ID or Passenger ID and prints full ticket details.
- **View Waiting List:** Displays all waitlisted passengers per schedule sorted by priority order.
- **View Revenue Statistics:** Reports daily and all-time ticket revenue, discounts granted, confirmed vs. waitlisted vs. cancelled counts, and train-wise passenger statistics.

---

## Business Rules & Fare Calculation

- **No Double-Booked Seats:** A seat number cannot be assigned twice on the same train schedule.
- **No Duplicate Journey Booking:** A passenger cannot hold two active (`CONFIRMED` or `WAITLISTED`) tickets for the same schedule.
- **Disabled Priority Seating:** Top `10%` of each train's seats (`PRIORITY` zone) are prioritized for Disabled passengers.
- **Priority Waitlist Promotion:** When a confirmed ticket is cancelled, the freed seat is automatically allocated to the highest-priority waitlisted passenger on that schedule.
- **Ticket Fare:**
  - `Discount = Base Ticket Price * (Discount % / 100)`
  - `Final Payable = Base Ticket Price - Discount`

---

## Data Models

- **Enums:** `TrainType`, `PassengerCategory`, `ScheduleStatus`, `TicketStatus`, `SeatZone`
- **Structs:** `Passenger`, `Train`, `Schedule`, `Ticket`, `TicketHistory`

---

## Data Persistence & File Formats

| File | Update Strategy | Record Schema |
| :--- | :--- | :--- |
| `passengers.txt` | Atomic rewrite (`.tmp` → `rename`) | `PassengerID\|Name\|Age\|Phone\|Category` |
| `trains.txt` | Atomic rewrite (`.tmp` → `rename`) | `TrainID\|TrainName\|TrainType\|SeatCapacity\|TicketPrice` |
| `schedules.txt` | Atomic rewrite (`.tmp` → `rename`) | `ScheduleID\|TrainID\|Source\|Destination\|TravelDate\|DepartureTime\|ArrivalTime\|Status` |
| `tickets.txt` | Atomic rewrite (`.tmp` → `rename`) | `TicketID\|ScheduleID\|TrainID\|PassengerID\|PassengerCategory\|PriorityRank\|SeatNumber\|SeatZone\|BookingDate\|BasePrice\|DiscountRate\|DiscountAmount\|FinalAmount\|Status\|WaitlistOrder` |
| `ticket_history.txt` | **Append-only** (`"a"` mode) | `TicketID\|ScheduleID\|TrainID\|PassengerID\|PassengerCategory\|PriorityRank\|SeatNumber\|SeatZone\|BookingDate\|ArchiveDate\|BasePrice\|DiscountRate\|DiscountAmount\|FinalAmount\|FinalStatus\|Remarks` |

---

## Build & Run

### Windows (PowerShell + MinGW GCC)

```powershell
cd 06-railway-reservation
gcc -Wall -Wextra -Wpedantic -std=c11 -o railway_reservation.exe railway_reservation.c
.\railway_reservation.exe
```

### Linux / macOS (GCC)

```bash
cd 06-railway-reservation
gcc -Wall -Wextra -Wpedantic -std=c11 -o railway_reservation railway_reservation.c
./railway_reservation
```

---

## Verification Checklist

1. Register passengers across all 5 categories, add a train and schedule, and search by source/destination.
2. Reserve a ticket for a Disabled passenger to verify Priority Zone seating and 50% discount.
3. Attempt to book the same passenger twice on the same schedule or pick an occupied seat to verify rejection.
4. Fill remaining seats to trigger the waiting list, cancel a confirmed ticket, and verify automatic priority waitlist promotion and archival to `ticket_history.txt`.
5. Restart the program and confirm schedules, seats, waiting lists, and history restore accurately.

---

## Further Reading

- **[TUTORIAL.md](./TUTORIAL.md)** — Full step-by-step guide covering priority seat allocation, waitlist promotion, and design Q&A.
- **[PRACTICE_GUIDE.md](../PRACTICE_GUIDE.md)** — Shared C architecture patterns and file-handling reference across the monorepo.
