# Parking Lot and Vehicle Wash Management System

> **Source:** [parking_wash_management.c](./parking_wash_management.c) (2,834 lines) · **Tutorial:** [TUTORIAL.md](./TUTORIAL.md) · **Monorepo Index:** [C-Lab](../README.md)

A standalone C11 console application combining two interconnected vehicle service centre subsystems—**Smart Multi-Zone Parking** (170 slots with priority bays and tiered hourly billing) and **Vehicle Washing Appointments** (3 wash bays, hourly time slots, 4 wash packages)—backed by unified payment logging, visual lot layouts, statistics, and multi-file persistence.

---

## Scenario

An urban vehicle service centre runs both a 170-slot multi-zone parking facility (serving Motorcycles, Three-wheelers, Cars, Vans, and Buses with dedicated priority bays and first-hour + additional-hour tariffs) and a 3-bay vehicle wash station offering Basic Wash, Full Wash, Premium Wash, and Interior Cleaning between `08:00` and `18:00`. Operating both services through separate manual logs leads to double-parked plate entries, overbooked wash bays, and inconsistent customer discounts. This application unifies both operations under one menu, shares customer priority tiers (`Disabled > VIP > Staff > Registered > Guest`), renders live lot layouts, and consolidates all parking and washing revenue into a single audit ledger.

---

## User Stories

- **As a Gate Attendant**, I want to check zone availability, prevent duplicate active vehicle numbers, allocate priority bays for Disabled/VIP/Staff drivers, and compute tiered hourly parking bills on exit, so that gate throughput is fast and accurate.
- **As a Wash Bay Coordinator**, I want to schedule washing packages into available 1-hour bay slots (`08:00–18:00`), cancel bookings cleanly, and mark completed washes with discounted bills, so that the three wash bays are never overbooked.
- **As a Priority Customer (Disabled / VIP / Staff)**, I want priority parking bay assignment and my tier discount (`60%` / `50%` / `30%`) applied consistently across both parking and washing services, so that my membership benefits work seamlessly across the centre.
- **As a Service Centre Manager**, I want a unified payment ledger plus separate parking income, washing income, vehicle-type utilization, and most-popular wash package statistics, so that I can evaluate both revenue streams together.

---

## System Configuration

### Parking Zones, Capacities & Hourly Rates (170 Total Slots)

| Vehicle Type | Total Slots | Priority Bays | First Hour Fee (Rs.) | Additional Hour Fee (Rs.) |
| :--- | :---: | :---: | :---: | :---: |
| Motorcycle | 50 | 10 | 20.00 | 30.00 |
| Three-wheeler | 30 | 6 | 30.00 | 40.00 |
| Car | 60 | 12 | 40.00 | 50.00 |
| Van | 20 | 4 | 50.00 | 60.00 |
| Bus | 10 | 2 | 80.00 | 100.00 |

### Washing Services & Bay Configuration

- **Wash Bays:** `3` concurrent bays (`NUM_WASH_BAYS = 3`)
- **Operating Hours:** `08:00` to `18:00` (60-minute service slots)

| Washing Service | Base Price (Rs.) |
| :--- | :---: |
| Basic Wash | 500.00 |
| Full Wash | 1,000.00 |
| Premium Wash | 1,500.00 |
| Interior Cleaning | 2,000.00 |

### Customer Categories, Priority & Discounts

Priority order: **`Disabled > VIP > Staff > Registered > Guest`**

| Customer Category | Priority Rank | Discount (Parking & Wash) |
| :--- | :---: | :---: |
| Disabled | 1 (Highest) | 60% |
| VIP | 2 | 50% |
| Staff | 3 | 30% |
| Registered | 4 | 10% |
| Guest | 5 (Lowest) | 0% |

---

## Main Menu & Operations

```text
VEHICLE SERVICE CENTRE
======================

1. Enter Vehicle
2. Exit Vehicle
3. Check Parking Availability
4. View Parking Layout
5. Register Washing Appointment
6. Cancel Washing Appointment
7. Complete Washing Service
8. View Payment History
9. View Statistics
10. Exit
```

- **Enter Vehicle:** Validates no duplicate active vehicle registration number, allocates a priority bay (for Disabled/VIP/Staff when available) or standard bay in the matching vehicle zone, and prints a parking entry ticket.
- **Exit Vehicle:** Computes duration in minutes and ceiling-rounded billable hours, calculates first-hour + additional-hour charges minus category discount, prints the parking bill, frees the slot, and appends to `parking_history.txt` and `payments.txt`.
- **Check Parking Availability / View Parking Layout:** Shows zone-wise slot counts, vehicle search by plate number, and a visual grid of occupied vs. free bays per vehicle zone.
- **Register / Cancel Washing Appointment:** Books a washing package into an available wash bay (`1–3`) for a given date and hourly slot (`08:00–18:00`), or cancels a scheduled appointment to free the bay.
- **Complete Washing Service:** Marks an active wash appointment `COMPLETED`, applies customer discount, prints the washing bill, and appends to `washing_history.txt` and `payments.txt`.
- **View Payment History & View Statistics:** Displays unified parking + washing payment records, zone/slot utilization, vehicle-type and customer-tier breakdowns, separate parking vs. washing revenue totals, and most frequently used wash service.

---

## Business Rules & Billing Formulas

- **No Duplicate Active Vehicles:** A vehicle registration number cannot occupy more than one parking slot at a time.
- **Strict Capacity Limits:** Parking entries cannot exceed the capacity of the vehicle's designated zone.
- **Wash Bay Scheduling:** A wash appointment requires at least one free bay among the 3 bays for the chosen date and 1-hour slot.
- **Parking Fee Calculation:**
  - `Billable Hours = max(1, ceil(Duration Minutes / 60))`
  - `Base Charge = First Hour Fee + (Billable Hours - 1) * Additional Hour Fee`
  - `Final Parking Bill = Base Charge - (Base Charge * Discount % / 100)`
- **Washing Fee Calculation:**
  - `Final Wash Bill = Service Price - (Service Price * Discount % / 100)`

---

## Data Models

- **Enums:** `VehicleType`, `CustomerCategory`, `WashServiceType`, `WashStatus`, `ServiceCategory`
- **Structs:** `ActiveParking`, `ParkingHistory`, `WashAppointment`, `WashHistory`, `Payment`

---

## Data Persistence & File Formats

| File | Update Strategy | Record Schema |
| :--- | :--- | :--- |
| `parking.txt` | Atomic rewrite (`.tmp` → `rename`) | `TicketID\|VehicleNumber\|VehicleType\|SlotCode\|SlotNumber\|OwnerName\|Phone\|CustomerCategory\|EntryDate\|EntryTime` |
| `parking_history.txt` | **Append-only** (`"a"` mode) | `TicketID\|VehicleNumber\|VehicleType\|SlotCode\|OwnerName\|Phone\|CustomerCategory\|EntryDate\|EntryTime\|ExitDate\|ExitTime\|DurationMin\|BillableHours\|BaseCharge\|DiscountRate\|DiscountAmount\|FinalAmount\|PaymentID` |
| `washing.txt` | Atomic rewrite (`.tmp` → `rename`) | `AppointmentID\|VehicleNumber\|VehicleType\|OwnerName\|Phone\|CustomerCategory\|WashService\|Date\|TimeSlot\|BayNumber\|ServicePrice\|Status\|Notes` |
| `washing_history.txt` | **Append-only** (`"a"` mode) | `AppointmentID\|VehicleNumber\|VehicleType\|OwnerName\|Phone\|CustomerCategory\|WashService\|ApptDate\|TimeSlot\|BayNumber\|CompletionDate\|CompletionTime\|BasePrice\|DiscountRate\|DiscountAmount\|FinalAmount\|PaymentID` |
| `payments.txt` | **Append-only** (`"a"` mode) | `PaymentID\|ServiceCategory\|ReferenceID\|VehicleNumber\|VehicleType\|OwnerName\|CustomerCategory\|ServiceDetail\|PaymentDate\|PaymentTime\|BaseAmount\|DiscountRate\|DiscountAmount\|FinalAmount` |

---

## Build & Run

### Windows (PowerShell + MinGW GCC)

```powershell
cd 09-parking-and-wash-management
gcc -Wall -Wextra -Wpedantic -std=c11 -o parking_wash_management.exe parking_wash_management.c
.\parking_wash_management.exe
```

### Linux / macOS (GCC)

```bash
cd 09-parking-and-wash-management
gcc -Wall -Wextra -Wpedantic -std=c11 -o parking_wash_management parking_wash_management.c
./parking_wash_management
```

---

## Verification Checklist

1. Park vehicles of different types and categories; verify duplicate plate rejection and priority bay allocation.
2. Inspect the Parking Layout grid (`Option 4`) and exit a vehicle after multiple hours to verify first-hour + additional-hour billing and discount calculation.
3. Schedule wash appointments across the 3 bays, attempt a 4th booking in the same time slot to verify bay-full protection, then complete and cancel wash appointments.
4. Check Payment History and Statistics (parking revenue, washing revenue, most popular wash service), restart the program, and verify full state and history restoration.

---

## Further Reading

- **[TUTORIAL.md](./TUTORIAL.md)** — Full step-by-step guide covering dual-subsystem architecture, bay allocation, and design Q&A.
- **[PRACTICE_GUIDE.md](../PRACTICE_GUIDE.md)** — Shared C architecture patterns and file-handling reference across the monorepo.
