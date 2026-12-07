# Hotel Reservation and Room Management System

> **Source:** [hotel_management.c](./hotel_management.c) (2,023 lines) · **Tutorial:** [TUTORIAL.md](./TUTORIAL.md) · **Monorepo Index:** [C-Lab](../README.md)

A standalone C11 console application for managing hotel room reservations, guest loyalty tiers, check-in/check-out workflows, VIP priority allocation with waitlist promotion, billing, revenue analytics, and multi-file text persistence.

---

## Scenario

A 100-room city hotel offers Standard, Deluxe, Executive, and Suite accommodations to four guest tiers—VIP, Corporate, Registered, and Guest. During peak travel seasons, rooms sell out quickly, requiring strict date-overlap checks, a cap of three active reservations per guest, priority allocation for VIP travelers, automated waitlist promotion when rooms free up, and a 24-hour late-cancellation fee policy. This application equips the hotel front desk with a complete reservation, check-in/check-out, invoicing, and revenue reporting workflow backed by durable text files.

---

## User Stories

- **As a Front-Desk Receptionist**, I want to check overlap-free room availability by category and date range and book specific or auto-assigned rooms, so that guests are never double-booked while same-day turnovers still succeed.
- **As a VIP Guest**, I want priority access to fully booked room categories (with displaced lower-priority bookings gracefully waitlisted) and my 25% loyalty discount applied automatically, so that my membership benefits are always honored.
- **As a Duty Manager**, I want cancellations within 24 hours of check-in (`14:00`) to calculate and log a 10% cancellation fee and immediately promote the highest-priority waitlisted booking, so that room utilization and revenue stay protected.
- **As a Hotel Accountant**, I want every check-out invoice and cancellation fee appended to an immutable payment ledger and summarized by room category and guest tier, so that financial reports remain auditable across restarts.

---

## System Configuration

### Room Categories & Nightly Rates (100 Total Rooms)

| Room Category | Room Numbers | Capacity | Rate per Night (Rs.) |
| :--- | :---: | :---: | :---: |
| Standard | `101–140` | 40 | 5,000.00 |
| Deluxe | `201–230` | 30 | 8,000.00 |
| Executive | `301–320` | 20 | 12,000.00 |
| Suite | `401–410` | 10 | 20,000.00 |

### Customer Categories, Priority & Discounts

Priority order: **`VIP > Corporate > Registered > Guest`**

| Customer Category | Priority Rank | Discount |
| :--- | :---: | :---: |
| VIP | 1 (Highest) | 25% |
| Corporate | 2 | 15% |
| Registered | 3 | 10% |
| Guest | 4 (Lowest) | 0% |

---

## Main Menu & Operations

```text
HOTEL MANAGEMENT SYSTEM
=======================

1. Register Customer
2. Check Room Availability
3. Make Reservation
4. Cancel Reservation
5. Check-in Customer
6. Check-out Customer
7. Search Reservation
8. View Room Statistics
9. View Revenue Report
10. Exit
```

- **Register Customer:** Creates a unique customer profile (`CustomerID`, name, phone, email, category) and persists immediately.
- **Check Room Availability:** Checks overlap-free rooms per category for any `YYYY-MM-DD` date range, with estimated base costs and optional room number listing.
- **Make Reservation:** Books a specific or auto-assigned room, enforces limits, supports VIP preemption or waitlisting when a category is full, and prints a confirmation slip.
- **Cancel Reservation:** Cancels `RESERVED` or `WAITLISTED` bookings, calculates the 10% cancellation fee if within 24 hours of check-in (`14:00`), logs fee payments, and promotes waitlisted bookings.
- **Check-in / Check-out:** Transitions `RESERVED -> CHECKED_IN -> CHECKED_OUT`, supports early/extended check-out date validation, generates a formatted final invoice, and appends payment records.
- **Search Reservation:** Sub-menu to look up by Reservation ID, view customer reservation history, list all reservations, or list all customers.
- **Statistics & Revenue Reports:** Live room occupancy metrics, category-wise breakdowns, reservation counts by status/tier, and all-time revenue & payment ledger summaries.

---

## Business Rules & Billing Formulas

- **No Double-Booking:** Room stays use half-open intervals `[checkIn, checkOut)` so same-day turnover is permitted while overlapping dates are blocked.
- **Active Reservation Cap:** A customer may hold at most **3 active reservations** (`RESERVED`, `CHECKED_IN`, or `WAITLISTED`).
- **VIP Priority & Waitlist Promotion:** When a category is fully booked, a VIP customer can preempt the lowest-priority un-checked-in (`RESERVED`) reservation (moving it to `WAITLISTED`); cancellations and check-outs automatically promote waitlisted bookings in `VIP > Corporate > Registered > Guest` order.
- **24-Hour Cancellation Policy:** Cancelling a `RESERVED` booking within 24 hours of scheduled check-in (`checkInDate 14:00`) incurs a **10%** fee on the net booking amount; waitlisted bookings cancel free of charge.
- **Check-out Billing:**
  - `Room Charge = Nights Stayed * Rate per Night` (minimum 1 night for same-day check-out)
  - `Discount = Room Charge * (Discount % / 100)`
  - `Final Payable = Room Charge - Discount`

---

## Data Models

- **Enums:** `RoomCategory`, `CustomerCategory`, `RoomStatus`, `ReservationStatus`
- **Structs:** `Customer`, `Room`, `Reservation`, `Payment`

---

## Data Persistence & File Formats

| File | Update Strategy | Record Schema |
| :--- | :--- | :--- |
| `customers.txt` | Atomic rewrite (`.tmp` → `rename`) | `CustomerID\|Name\|Phone\|Email\|Category` |
| `rooms.txt` | Atomic rewrite (`.tmp` → `rename`) | `RoomNumber\|Category\|RatePerNight\|Status` |
| `reservations.txt` | Atomic rewrite (`.tmp` → `rename`) | `ReservationID\|CustomerID\|RoomNumber\|RoomCategory\|CheckInDate\|CheckOutDate\|Nights\|RoomCharge\|Discount\|CancellationFee\|FinalAmount\|Status` |
| `payments.txt` | **Append-only** (`"a"` mode) | `PaymentID\|ReservationID\|CustomerID\|CustomerCategory\|RoomCategory\|PaymentType\|Nights\|GrossCharge\|Discount\|CancellationFee\|AmountPaid\|PaymentDate` |

If `rooms.txt` is missing on first run, all 100 hotel rooms are initialized automatically.

---

## Build & Run

### Windows (PowerShell + MinGW GCC)

```powershell
cd 03-hotel-management
gcc -Wall -Wextra -Wpedantic -std=c11 -o hotel_management.exe hotel_management.c
.\hotel_management.exe
```

### Linux / macOS (GCC)

```bash
cd 03-hotel-management
gcc -Wall -Wextra -Wpedantic -std=c11 -o hotel_management hotel_management.c
./hotel_management
```

---

## Verification Checklist

1. Register customers across all four tiers and confirm duplicate ID rejection.
2. Check availability for a date range and create overlapping vs. back-to-back reservations.
3. Verify the 3-active-reservation cap and VIP preemption / waitlist promotion flow.
4. Cancel a booking within 24 hours of check-in to confirm the 10% fee is logged in `payments.txt`.
5. Complete check-in and check-out to generate the final invoice, then restart the program and confirm full state and payment history restoration.

---

## Further Reading

- **[TUTORIAL.md](./TUTORIAL.md)** — Full step-by-step architecture guide, Mermaid state machine, and design Q&A.
- **[PRACTICE_GUIDE.md](../PRACTICE_GUIDE.md)** — Shared C architecture patterns and file-handling reference across the monorepo.
