# Paper 05 – Vehicle Rental Management System

> Part of the [C-Lab Monorepo](../README.md) · **Source:** [vehicle_rental.c](./vehicle_rental.c) (2,502 lines) · **Walkthrough:** [TUTORIAL.md](./TUTORIAL.md)

A menu-driven C11 console application for managing a multi-category rental vehicle fleet, customer profiles, date/time reservations with overlap detection, direct or reserved rentals, vehicle returns with hourly late-fee billing, maintenance scheduling, fleet statistics, and text file persistence.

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
cd Paper05_Vehicle_Rental_Management
gcc -Wall -Wextra -Wpedantic -std=c11 -o vehicle_rental.exe vehicle_rental.c
.\vehicle_rental.exe
```

### Linux / macOS (GCC)

```bash
cd Paper05_Vehicle_Rental_Management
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

- **[TUTORIAL.md](./TUTORIAL.md)** — Full line-by-line architecture guide, date/time overlap engine, and viva defense Q&A.
- **[Mock Exam Paper Collection](../c_programming_final_practical_examination_mock_paper_collection.md)** — Original Paper 05 specification and marking scheme.
