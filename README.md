# C-Lab — Standalone C11 Console Management Systems (Monorepo)

A monorepo of **10 independent, production-style C11 console management systems** organized in **recommended study and practice order**—progressing from core inventory CRUD up to multi-subsystem coordination and progressive slab tariff billing.

Each system is self-contained inside its own numbered directory with complete C11 source code (`.c`), seeded pipe-delimited data files (`.txt`), standalone project documentation with real-world scenarios and user stories (`README.md`), and a step-by-step code walkthrough (`TUTORIAL.md`).

> **Architecture & Study Reference:** [PRACTICE_GUIDE.md](./PRACTICE_GUIDE.md)

---

## Systems Catalog (Ordered by Study & Architectural Progression)

| # | Directory & System | Docs | Walkthrough | Source Code | Primary Engineering Focus |
| :-: | :--- | :---: | :---: | :--- | :--- |
| **01** | **Supermarket Inventory & Billing** | [README](./01-supermarket-management/README.md) | [TUTORIAL](./01-supermarket-management/TUTORIAL.md) | [supermarket_management.c](./01-supermarket-management/supermarket_management.c) *(2,202 lines)* | Inventory CRUD, low-stock alerts (`< 10`), multi-item cart checkout, invoice history |
| **02** | **University Student & Academic Results** | [README](./02-university-management/README.md) | [TUTORIAL](./02-university-management/TUTORIAL.md) | [university_management.c](./02-university-management/university_management.c) *(2,395 lines)* | Department caps, 6-subject limit, A–F grading & GPA, multi-attempt result logs |
| **03** | **Hotel Reservation & Room Management** | [README](./03-hotel-management/README.md) | [TUTORIAL](./03-hotel-management/TUTORIAL.md) | [hotel_management.c](./03-hotel-management/hotel_management.c) *(2,023 lines)* | 100 rooms, Gregorian date-overlap math, VIP preemption, waitlist promotion, 24h fee |
| **04** | **Vehicle Rental Management** | [README](./04-vehicle-rental-management/README.md) | [TUTORIAL](./04-vehicle-rental-management/TUTORIAL.md) | [vehicle_rental.c](./04-vehicle-rental-management/vehicle_rental.c) *(2,502 lines)* | Fleet state machine, date/time overlap guard, maintenance lock, Rs. 500/hr late billing |
| **05** | **Cinema Ticket Booking & Seat Management** | [README](./05-cinema-management/README.md) | [TUTORIAL](./05-cinema-management/TUTORIAL.md) | [cinema_management.c](./05-cinema-management/cinema_management.c) *(2,956 lines)* | 4 halls, 2D seat grid (`A1–J10`), 4 seat tiers, 5-seat cap, start-time guard |
| **06** | **Railway Ticket Reservation** | [README](./06-railway-reservation/README.md) | [TUTORIAL](./06-railway-reservation/TUTORIAL.md) | [railway_reservation.c](./06-railway-reservation/railway_reservation.c) *(3,160 lines)* | 5 train types, 10% Disabled priority seats, priority waiting list & auto-promotion |
| **07** | **Hospital Patient & Appointment Management** | [README](./07-hospital-management/README.md) | [TUTORIAL](./07-hospital-management/TUTORIAL.md) | [hospital_management.c](./07-hospital-management/hospital_management.c) *(2,589 lines)* | 5 departments, doctor/patient conflict checks, Emergency slot preemption, billing |
| **08** | **Bank Account & Transaction Management** | [README](./08-bank-management/README.md) | [TUTORIAL](./08-bank-management/TUTORIAL.md) | [bank_management.c](./08-bank-management/bank_management.c) *(2,918 lines)* | Min balances, daily withdrawal limits, FD maturity lock, Senior +1%, atomic transfers |
| **09** | **Parking Lot & Vehicle Wash Management** | [README](./09-parking-and-wash-management/README.md) | [TUTORIAL](./09-parking-and-wash-management/TUTORIAL.md) | [parking_wash_management.c](./09-parking-and-wash-management/parking_wash_management.c) *(2,834 lines)* | Dual subsystems: 170-slot parking layout + 3-bay wash scheduler, unified ledger |
| **10** | **Electricity & Water Billing Management** | [README](./10-utility-billing-management/README.md) | [TUTORIAL](./10-utility-billing-management/TUTORIAL.md) | [utility_billing_management.c](./10-utility-billing-management/utility_billing_management.c) *(2,631 lines)* | Progressive 3-band tariffs, monotonic meters, partial payments, overdue tracking |

---

## Repository Structure

```text
C-Lab/
├── .gitignore
├── README.md
├── PRACTICE_GUIDE.md
├── 01-supermarket-management/
│   ├── README.md                     # Scenario, user stories, spec & run guide
│   ├── TUTORIAL.md                   # Step-by-step code walkthrough & design Q&A
│   ├── supermarket_management.c      # Standalone C11 implementation
│   └── *.txt                         # Pipe-delimited state & history data files
├── 02-university-management/
├── 03-hotel-management/
├── 04-vehicle-rental-management/
├── 05-cinema-management/
├── 06-railway-reservation/
├── 07-hospital-management/
├── 08-bank-management/
├── 09-parking-and-wash-management/
└── 10-utility-billing-management/
```

---

## Shared Engineering Standards

Every independent system in this monorepo adheres to the same C11 software engineering practices:

- **Standard C11 Compliance:** Built with `gcc -Wall -Wextra -Wpedantic -std=c11` (linking `-lm` for System 10's `<math.h>`).
- **Zero `scanf()` Pitfalls:** Interactive console input uses `fgets()` with `strtol()` / `strtod()`, strict range validation, EOF handling, and pipe (`|`) delimiter rejection.
- **Two-Tier Text File Persistence:**
  - **Mutable State Files** (e.g., `customers.txt`, `rooms.txt`, `accounts.txt`) are written atomically to a `.tmp` file, checked with `ferror()`, and swapped in via `remove()` + `rename()`.
  - **Immutable History / Ledger Files** (e.g., `payments.txt`, `transactions.txt`, `results.txt`, `sales.txt`) are strictly **append-only** (`fopen(..., "a")`) so historical audit logs are never overwritten.
- **Pure-C Date & Time Engines:** Portable Gregorian calendar validation, leap-year handling, serial day math, and overlap detection without platform-specific POSIX extensions.
- **First-Run & Restart Safety:** Missing data files are handled gracefully (auto-initializing defaults such as hotel rooms or cinema halls), and auto-incremented ID sequences synchronize past existing disk records on startup.

---

## Quick Start: Build & Run

### Prerequisites
- **GCC** (MinGW-w64 / MSYS2 on Windows, or GCC/Clang on Linux/macOS) supporting `-std=c11`.

### Run Any Individual System

Always run each executable from **inside its own directory** so it reads and writes that system's `.txt` files in the current working directory.

**Windows (PowerShell):**
```powershell
cd 01-supermarket-management
gcc -Wall -Wextra -Wpedantic -std=c11 -o supermarket_management.exe supermarket_management.c
.\supermarket_management.exe
```

**Linux / macOS:**
```bash
cd 01-supermarket-management
gcc -Wall -Wextra -Wpedantic -std=c11 -o supermarket_management supermarket_management.c
./supermarket_management
```

### Build All 10 Systems at Once

**Windows (PowerShell):**
```powershell
Get-ChildItem -Directory | Where-Object { $_.Name -match '^\d{2}-' } | Sort-Object Name | ForEach-Object {
    $c = Get-ChildItem $_.FullName -Filter "*.c" | Select-Object -First 1
    $exe = Join-Path $_.FullName ($c.BaseName + ".exe")
    gcc -Wall -Wextra -Wpedantic -std=c11 -o $exe $c.FullName -lm
}
```

**Linux / macOS (Bash):**
```bash
for dir in [0-1][0-9]-*; do
    src=$(ls "$dir"/*.c | head -n 1)
    bin="${src%.c}"
    gcc -Wall -Wextra -Wpedantic -std=c11 -o "$bin" "$src" -lm
done
```

---

## Monorepo Git Policy

- **Tracked:** Source files (`*.c`), standalone documentation (`README.md`, `TUTORIAL.md`, `PRACTICE_GUIDE.md`), and seeded sample data files (`*.txt`).
- **Ignored (via `.gitignore`):** Compiled executables (`*.exe`, `*.out`), object files (`*.o`), atomic swap files (`*.tmp`), and IDE/OS metadata.
