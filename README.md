# C-Lab — Console-Based Management Systems in C (Monorepo)

A monorepo containing **10 complete, production-style C11 console management systems** built for the MSc CS **C Programming Final Practical Examination** mock paper collection. Each system is self-contained in its own directory with source code (`.c`), seeded pipe-delimited data files (`.txt`), system reference documentation (`README.md`), and an in-depth walkthrough & viva guide (`TUTORIAL.md`).

> **Exam Specification:** [c_programming_final_practical_examination_mock_paper_collection.md](./c_programming_final_practical_examination_mock_paper_collection.md)

---

## Systems Catalog

| # | System | Docs | Walkthrough | Source Code | Key Capabilities |
| :-: | :--- | :---: | :---: | :--- | :--- |
| **01** | **Hotel Reservation & Room Management** | [README](./Paper01_Hotel_Management/README.md) | [TUTORIAL](./Paper01_Hotel_Management/TUTORIAL.md) | [hotel_management.c](./Paper01_Hotel_Management/hotel_management.c) *(2,023 lines)* | 100 rooms (4 tiers), date-overlap math, VIP preemption, waitlist promotion, 24h cancellation fee |
| **02** | **Hospital Patient & Appointment Management** | [README](./Paper02_Hospital_Management/README.md) | [TUTORIAL](./Paper02_Hospital_Management/TUTORIAL.md) | [hospital_management.c](./Paper02_Hospital_Management/hospital_management.c) *(2,589 lines)* | 5 departments, doctor/patient conflict checks, Emergency slot preemption, treatment billing |
| **03** | **University Student Registration & Exam** | [README](./Paper03_University_Management/README.md) | [TUTORIAL](./Paper03_University_Management/TUTORIAL.md) | [university_management.c](./Paper03_University_Management/university_management.c) *(2,395 lines)* | 5 departments (100 cap each), 6-subject cap, A–F grading & GPA, multi-attempt result logs |
| **04** | **Supermarket Inventory & Billing** | [README](./Paper04_Supermarket_Management/README.md) | [TUTORIAL](./Paper04_Supermarket_Management/TUTORIAL.md) | [supermarket_management.c](./Paper04_Supermarket_Management/supermarket_management.c) *(2,202 lines)* | 5 product categories, low-stock alerts (`< 10`), multi-item cart checkout, invoice history |
| **05** | **Vehicle Rental Management** | [README](./Paper05_Vehicle_Rental_Management/README.md) | [TUTORIAL](./Paper05_Vehicle_Rental_Management/TUTORIAL.md) | [vehicle_rental.c](./Paper05_Vehicle_Rental_Management/vehicle_rental.c) *(2,502 lines)* | 5 vehicle types, date/time overlap guard, maintenance lock, Rs. 500/hr late-return billing |
| **06** | **Bank Account & Transaction Management** | [README](./Paper06_Bank_Management/README.md) | [TUTORIAL](./Paper06_Bank_Management/TUTORIAL.md) | [bank_management.c](./Paper06_Bank_Management/bank_management.c) *(2,918 lines)* | Savings/Current/FD rules, daily withdrawal cap, Senior +1% interest, atomic fund transfers |
| **07** | **Railway Ticket Reservation** | [README](./Paper07_Railway_Reservation/README.md) | [TUTORIAL](./Paper07_Railway_Reservation/TUTORIAL.md) | [railway_reservation.c](./Paper07_Railway_Reservation/railway_reservation.c) *(3,160 lines)* | 5 train types, 10% Disabled priority seats, priority waiting list & auto-promotion |
| **08** | **Parking Lot & Vehicle Wash Management** | [README](./Paper08_Parking_And_Wash_Management/README.md) | [TUTORIAL](./Paper08_Parking_And_Wash_Management/TUTORIAL.md) | [parking_wash_management.c](./Paper08_Parking_And_Wash_Management/parking_wash_management.c) *(2,834 lines)* | Dual subsystems: 170-slot parking layout + 3-bay wash scheduler, unified payment ledger |
| **09** | **Cinema Ticket Booking & Seat Management** | [README](./Paper09_Cinema_Management/README.md) | [TUTORIAL](./Paper09_Cinema_Management/TUTORIAL.md) | [cinema_management.c](./Paper09_Cinema_Management/cinema_management.c) *(2,956 lines)* | 4 halls, 2D seat map (`A1–J10`), 4 seat tiers, max 5 seats/txn, start-time guard |
| **10** | **Electricity & Water Billing Management** | [README](./Paper10_Utility_Billing_Management/README.md) | [TUTORIAL](./Paper10_Utility_Billing_Management/TUTORIAL.md) | [utility_billing_management.c](./Paper10_Utility_Billing_Management/utility_billing_management.c) *(2,631 lines)* | Progressive 3-band tariffs, monotonic meters, partial payments, overdue bill detection |

---

## Repository Structure

```text
C-Lab/
├── .gitignore
├── README.md
├── c_programming_final_practical_examination_mock_paper_collection.md
├── Paper01_Hotel_Management/
│   ├── README.md                 # System reference & run guide
│   ├── TUTORIAL.md               # Step-by-step code walkthrough & viva Q&A
│   ├── hotel_management.c        # Complete C11 source code
│   └── *.txt                     # Pipe-delimited state & history data files
├── Paper02_Hospital_Management/
├── Paper03_University_Management/
├── Paper04_Supermarket_Management/
├── Paper05_Vehicle_Rental_Management/
├── Paper06_Bank_Management/
├── Paper07_Railway_Reservation/
├── Paper08_Parking_And_Wash_Management/
├── Paper09_Cinema_Management/
└── Paper10_Utility_Billing_Management/
```

---

## Shared Engineering Standards

Every system in this monorepo follows a consistent set of C software engineering practices:

- **Standard C11 Compliance:** Compiles cleanly with `gcc -Wall -Wextra -Wpedantic -std=c11` (zero warnings, zero errors; Paper 10 links `-lm` for `<math.h>`).
- **Zero `scanf()` Pitfalls:** All interactive console input is read via `fgets()` and parsed with `strtol()` / `strtod()` with strict range checks, EOF handling, and delimiter (`|`) rejection.
- **Two-Tier Text Persistence:**
  - **Mutable State Files** (e.g., `customers.txt`, `rooms.txt`, `accounts.txt`) are written atomically to a `.tmp` file, checked with `ferror()`, and swapped in via `remove()` + `rename()`.
  - **Immutable History / Ledger Files** (e.g., `payments.txt`, `transactions.txt`, `results.txt`, `sales.txt`) are strictly **append-only** (`fopen(..., "a")`) so historical audit logs are never overwritten.
- **Pure-C Date & Time Engines:** Portable Gregorian calendar validation, leap-year handling, serial day math, and overlap checks without platform-specific POSIX dependencies.
- **Startup Restoration & Auto-ID Sync:** Missing data files are handled safely on first run (auto-initializing defaults such as hotel rooms or cinema halls), and auto-incremented ID sequences advance past existing IDs loaded from disk.

---

## Quick Start: Build & Run

### Requirements
- **GCC** (MinGW-w64 / MSYS2 on Windows, or GCC/Clang on Linux/macOS) supporting `-std=c11`.

### Run an Individual System

Always run each executable from **inside its own `PaperXX_*` folder** so it reads and writes that system's `.txt` files in the current working directory.

**Windows (PowerShell):**
```powershell
cd Paper01_Hotel_Management
gcc -Wall -Wextra -Wpedantic -std=c11 -o hotel_management.exe hotel_management.c
.\hotel_management.exe
```

**Linux / macOS:**
```bash
cd Paper01_Hotel_Management
gcc -Wall -Wextra -Wpedantic -std=c11 -o hotel_management hotel_management.c
./hotel_management
```

### Build All 10 Systems at Once

**Windows (PowerShell):**
```powershell
Get-ChildItem -Directory "Paper*" | ForEach-Object {
    $c = Get-ChildItem $_.FullName -Filter "*.c" | Select-Object -First 1
    $exe = Join-Path $_.FullName ($c.BaseName + ".exe")
    gcc -Wall -Wextra -Wpedantic -std=c11 -o $exe $c.FullName -lm
}
```

**Linux / macOS (Bash):**
```bash
for dir in Paper*; do
    src=$(ls "$dir"/*.c | head -n 1)
    bin="${src%.c}"
    gcc -Wall -Wextra -Wpedantic -std=c11 -o "$bin" "$src" -lm
done
```

---

## Suggested Study & Practice Order

From simplest CRUD architecture to multi-subsystem and progressive tariff engines:

1. [Paper 04 – Supermarket](./Paper04_Supermarket_Management/README.md) *(Inventory CRUD & multi-item billing)*
2. [Paper 03 – University](./Paper03_University_Management/README.md) *(Grading, GPA & academic analytics)*
3. [Paper 01 – Hotel](./Paper01_Hotel_Management/README.md) *(Date-overlap math & VIP waitlist)*
4. [Paper 05 – Vehicle Rental](./Paper05_Vehicle_Rental_Management/README.md) *(Fleet states & hourly late fees)*
5. [Paper 09 – Cinema](./Paper09_Cinema_Management/README.md) *(2D seat allocation & multi-tier pricing)*
6. [Paper 07 – Railway](./Paper07_Railway_Reservation/README.md) *(Priority seating & waitlist promotion)*
7. [Paper 02 – Hospital](./Paper02_Hospital_Management/README.md) *(Scheduling conflicts & emergency preemption)*
8. [Paper 06 – Bank](./Paper06_Bank_Management/README.md) *(Daily limits, FD maturity & atomic transfers)*
9. [Paper 08 – Parking & Wash](./Paper08_Parking_And_Wash_Management/README.md) *(Interconnected dual subsystems)*
10. [Paper 10 – Utility Billing](./Paper10_Utility_Billing_Management/README.md) *(Progressive slab tariffs & overdue tracking)*

---

## Monorepo Git Policy

- **Tracked:** Source files (`*.c`), documentation (`README.md`, `TUTORIAL.md`, exam guide), and seeded sample data files (`*.txt`).
- **Ignored (via `.gitignore`):** Compiled executables (`*.exe`, `*.out`), object files (`*.o`), atomic swap files (`*.tmp`), and IDE/OS metadata.
