# Vehicle Rental Management System

> **Source:** [vehicle_rental.c](./vehicle_rental.c) (2,502 lines) · **Tutorial:** [TUTORIAL.md](./TUTORIAL.md) · **Monorepo Index:** [C-Lab](../README.md)

A standalone C11 console application for managing a multi-category rental vehicle fleet, customer profiles, date/time reservations with overlap detection, direct or reserved rentals, vehicle returns with hourly late-fee billing, maintenance scheduling, fleet statistics, and text file persistence.

---

## Scenario

A regional vehicle rental company operates a fleet of up to 135 vehicles across five categories—Motorcycles, Cars, SUVs, Vans, and Buses—serving Premium, Corporate, Registered, and Guest renters. Coordinating advance reservations, walk-in handovers, late returns, and workshop maintenance manually leads to scheduling clashes and lost late-fee revenue. This application centralizes fleet status tracking, blocks overlapping reservations and rentals on vehicles under maintenance, automatically calculates discounts and hourly late fees (`Rs. 500/hr`), and archives completed rentals and maintenance logs permanently.

---

## User Stories

- **As a Rental Desk Agent**, I want to check vehicle availability for a specific `YYYY-MM-DD HH:MM` window and reserve or rent out vehicles without date overlaps, so that customers always receive their promised vehicle on time.
- **As a Fleet Coordinator**, I want to place vehicles into `UNDER_MAINTENANCE` status with cost tracking and automatically block them from being reserved or rented until servicing finishes, so that unsafe vehicles are never dispatched.
- **As a Return Inspector**, I want to record the actual return timestamp and automatically compute hourly late charges (`Rs. 500/hr`) alongside the customer's tier discount, so that final bills are transparent and consistent.
- **As an Operations Manager**, I want real-time fleet status counts and vehicle-type-wise rental and revenue statistics, so that I can identify high-demand vehicle categories and plan fleet expansion.

---

## System Configuration

### Vehicle Types, Capacities & Daily Fees (135 Max Fleet Capacity)

| Vehicle Type | Fleet Capacity | Daily Fee (Rs.) |
| :--- | :---: | :---: |
| Motorcycle | 30 | 2,000.00 |
| Car | 50 | 5,000.00 |
| SUV | 25 | 8,000.00 |
| Van | 20 | 10,000.00 |
| Bus | 10 | 15,000.00 |

### Customer Types & Discounts

| Customer Type | Discount |
| :--- | :---: |
| Premium | 20% |
| Corporate | 15% |
| Registered | 10% |
| Guest | 0% |

- **Late Return Penalty:** **Rs. 500.00 per late hour** (`LATE_FEE_PER_HOUR = 500.0`, rounded up for any partial late hour)

---

## Main Menu & Operations

```text
VEHICLE RENTAL SYSTEM
=====================

1. Register Vehicle
2. Register Customer
3. Check Availability
4. Reserve Vehicle
5. Cancel Reservation
6. Rent Vehicle
7. Return Vehicle
8. Register Maintenance
9. View Statistics
10. Exit
```

- **Register Vehicle / Register Customer:** Registers fleet vehicles (`VehicleID`, plate number, make/model, year, type) within per-type capacity caps, and customer profiles (`CustomerID`, name, phone, license number, email, tier).
- **Check Availability:** Queries available vehicles by type and date/time period (`YYYY-MM-DD HH:MM`), checking active rentals, reservations, and maintenance status.
- **Reserve Vehicle / Cancel Reservation:** Reserves an available vehicle for a valid non-overlapping period or cancels an existing reservation (archiving the cancelled record to `rental_history.txt`).
- **Rent Vehicle:** Converts a reservation into an active rental or creates a direct walk-in rental, marking the vehicle `RENTED`.
- **Return Vehicle:** Accepts the actual return timestamp, calculates late hours and late fees (`Rs. 500/hr`), prints the final rental receipt, archives the completed record to `rental_history.txt`, and restores vehicle status.
- **Register Maintenance:** Places a vehicle `UNDER_MAINTENANCE` (blocking rentals) or completes ongoing maintenance with cost tracking in `maintenance.txt`.
- **View Statistics:** Displays fleet counts (`Available`, `Reserved`, `Rented`, `Under Maintenance`), vehicle-type-wise rental & revenue table, and total rental revenue.

---

## Business Rules & Billing Formulas

- **Vehicle Status Guards:** A `RENTED` vehicle cannot be reserved; a vehicle `UNDER_MAINTENANCE` cannot be reserved or rented.
- **No Overlapping Reservations:** Reservation and rental windows (`YYYY-MM-DD HH:MM`) are validated so start < end and no two active bookings overlap on the same vehicle.
- **Rental Billing:**
  - `Base Charge = Duration Days * Daily Fee`
  - `Discount = Base Charge * (Customer Discount % / 100)`
  - `Late Charge = Late Hours * 500.00` (if `Actual Return > Scheduled End`)
  - `Final Payable = (Base Charge - Discount) + Late Charge`

---

## Data Models

- **Enums:** `VehicleType`, `VehicleStatus`, `CustomerType`, `RentalStatus`, `MaintenanceStatus`
- **Structs:** `Vehicle`, `Customer`, `RentalRecord`, `MaintenanceRecord`

---

## Data Persistence & File Formats

| File | Update Strategy | Record Schema |
| :--- | :--- | :--- |
| `vehicles.txt` | Atomic rewrite (`.tmp` → `rename`) | `VehicleID\|PlateNumber\|MakeModel\|Year\|Type\|DailyFee\|Status` |
| `customers.txt` | Atomic rewrite (`.tmp` → `rename`) | `CustomerID\|Name\|Phone\|LicenseNo\|Email\|Type` |
| `rentals.txt` | Atomic rewrite (`.tmp` → `rename`) | `RentalID\|VehicleID\|CustomerID\|VehicleType\|CustomerType\|StartDateTime\|EndDateTime\|DurationDays\|DailyFee\|BaseCharge\|DiscountRate\|DiscountAmount\|Status` |
| `rental_history.txt` | **Append-only** (`"a"` mode) | `RentalID\|VehicleID\|CustomerID\|VehicleType\|CustomerType\|StartDateTime\|EndDateTime\|ActualReturnDateTime\|DurationDays\|DailyFee\|BaseCharge\|DiscountRate\|DiscountAmount\|LateHours\|LateCharge\|FinalAmount\|Status` |
| `maintenance.txt` | Atomic rewrite (`.tmp` → `rename`) | `MaintenanceID\|VehicleID\|Description\|StartDate\|EndDate\|Cost\|Status` |

---

## Build & Run

### Windows (PowerShell + MinGW GCC)

```powershell
cd 04-vehicle-rental-management
gcc -Wall -Wextra -Wpedantic -std=c11 -o vehicle_rental.exe vehicle_rental.c
.\vehicle_rental.exe
```

### Linux / macOS (GCC)

```bash
cd 04-vehicle-rental-management
gcc -Wall -Wextra -Wpedantic -std=c11 -o vehicle_rental vehicle_rental.c
./vehicle_rental
```

---

## Verification Checklist

1. Register vehicles and customers; confirm fleet limits and duplicate ID/plate protection.
2. Reserve a vehicle and attempt an overlapping reservation to verify conflict rejection.
3. Place a vehicle into maintenance and confirm rental attempts are blocked.
4. Rent a vehicle and return it past the scheduled return time to verify Rs. 500/hr late-fee calculation.
5. Restart the program and verify active rentals, vehicle statuses, maintenance logs, and `rental_history.txt` restore intact.

---

## Further Reading

- **[TUTORIAL.md](./TUTORIAL.md)** — Full step-by-step architecture guide, date/time overlap engine, and design Q&A.
- **[PRACTICE_GUIDE.md](../PRACTICE_GUIDE.md)** — Shared C architecture patterns and file-handling reference across the monorepo.
