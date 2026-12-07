# C-Lab Architecture & Practice Guide

A shared engineering reference covering the **10 standalone C11 console management systems** in this monorepo—organized in recommended learning order from foundational CRUD workflows to multi-subsystem coordination and progressive slab billing.

---

## Core Design Principles (Shared Across All 10 Systems)

Every system in `C-Lab` is designed as an independent, menu-driven C11 console application adhering to ten core engineering standards:

1. **Menu-driven modular workflow** with clear user prompts and clean exit handling.
2. **Domain modeling with `enum` and `struct`** to represent entities and enforce valid states.
3. **In-memory arrays of structures** with explicit capacity limits and active record counters.
4. **Single-responsibility functions** separating input validation, business rules, calculations, persistence, and presentation.
5. **Defensive console input handling** (`fgets()` + `strtol()`/`strtod()` instead of raw `scanf()`) to eliminate buffer-leftover and invalid-type bugs.
6. **Two-tier text file persistence** separating mutable state files from immutable append-only transaction/audit logs.
7. **Startup state restoration** that loads all records and synchronizes auto-ID sequence counters.
8. **Immediate + exit-time saving** so data survives both normal exits and unexpected terminations.
9. **Clear error and confirmation messages** explaining why a business rule rejected an action or confirming completed operations.
10. **Real-time analytics and reporting** computed directly from live in-memory state and historical logs.

---

## Recommended Study & Practice Progression

Work through the systems in order of increasing architectural complexity:

| Step | System | Directory | Primary Concepts Practiced |
| :-: | :--- | :--- | :--- |
| **01** | **Supermarket Inventory & Billing** | [01-supermarket-management](./01-supermarket-management/README.md) | Inventory CRUD, stock validation, multi-item cart checkout, low-stock alerts |
| **02** | **University Student & Academic Results** | [02-university-management](./02-university-management/README.md) | Department capacity caps, grading scales, credit-weighted GPA, append-only retakes |
| **03** | **Hotel Reservation & Room Management** | [03-hotel-management](./03-hotel-management/README.md) | Half-open date intervals `[in, out)`, VIP preemption, waitlist promotion, 24h fees |
| **04** | **Vehicle Rental Management** | [04-vehicle-rental-management](./04-vehicle-rental-management/README.md) | Vehicle status state machines, date/time overlap detection, maintenance locks, hourly late fees |
| **05** | **Cinema Ticket Booking & Seat Management** | [05-cinema-management](./05-cinema-management/README.md) | 2D row/column seat grids (`A1–J10`), multi-tier pricing, start-time cutoffs |
| **06** | **Railway Ticket Reservation** | [06-railway-reservation](./06-railway-reservation/README.md) | Dedicated priority seat zones (`10%`), priority-ordered waiting lists & auto-promotion |
| **07** | **Hospital Patient & Appointment Management** | [07-hospital-management](./07-hospital-management/README.md) | Dual conflict guards (doctor + patient), Emergency slot shifting, clinical billing |
| **08** | **Bank Account & Transaction Management** | [08-bank-management](./08-bank-management/README.md) | Minimum balance invariants, daily withdrawal limits, FD maturity locks, atomic transfers |
| **09** | **Parking Lot & Vehicle Wash Management** | [09-parking-and-wash-management](./09-parking-and-wash-management/README.md) | Coordinating two interconnected subsystems with shared tiers and unified billing |
| **10** | **Electricity & Water Billing Management** | [10-utility-billing-management](./10-utility-billing-management/README.md) | Progressive 3-band slab tariffs, monotonic meter checks, partial payments, overdue alerts |

Each directory contains its own standalone **`README.md`** (scenario, user stories, configuration, rules, file schemas, build & test steps) and **`TUTORIAL.md`** (line-by-line code walkthrough, Mermaid diagrams, and architecture Q&A).

---

## Text File Persistence Reference in C

### 1. Essential Standard Library File Functions

| Function | Purpose | Function | Purpose |
| :--- | :--- | :--- | :--- |
| `fopen()` | Open or create a file | `fgetc()` | Read a single character |
| `fclose()` | Flush and close a file handle | `fputc()` | Write a single character |
| `fprintf()` | Write formatted text output | `remove()` | Delete a file from disk |
| `fscanf()` | Read formatted text input | `rename()` | Atomically replace a file |
| `fgets()` | Read a full line safely into a buffer | `feof()` | Check end-of-file state |
| `fputs()` | Write a string to a stream | `ferror()` | Detect I/O write/read failures |

### 2. File Opening Modes

| Mode | Behavior | Recommended Usage in C-Lab |
| :--- | :--- | :--- |
| `"r"` | Read existing file (`NULL` if missing) | Startup data loaders (`loadAllData()`) |
| `"w"` | Create or truncate existing file | Atomic `.tmp` swap files for mutable state (`customers.txt`, `rooms.txt`) |
| `"a"` | Create if missing, append to end | Immutable audit & history logs (`payments.txt`, `transactions.txt`, `results.txt`) |
| `"r+"` | Read and write existing file | Rarely needed when using atomic `.tmp` rewrites |
| `"w+"` | Read and write (truncates existing) | Scratch/temporary workflows |
| `"a+"` | Read and append | Combined inspect-and-append logs |

> **Critical Persistence Rule:** Never open a transaction or history file with `"w"`—doing so erases all prior historical records. Always open audit/history files in `"a"` mode, and use temporary-file atomic swaps (`write .tmp` -> check `ferror()` -> `fclose()` -> `remove(target)` -> `rename(tmp, target)`) for mutable state files.

### 3. Persistence Verification Checklist

When studying, modifying, or building a new C console system, verify all eight persistence behaviors:

- [ ] Create and save structured records using pipe-delimited (`|`) lines with `#` headers.
- [ ] Restore all records cleanly on startup into struct arrays and sync auto-ID counters.
- [ ] Search records sequentially by unique ID or secondary attributes (case-insensitive).
- [ ] Update existing state records safely via a `.tmp` file + `remove()` + `rename()`.
- [ ] Delete records without corrupting neighboring rows or leaving stale references.
- [ ] Append completed transactions, invoices, or logs using `"a"` mode only.
- [ ] Restart the executable and verify both active state and historical logs match pre-exit totals.
- [ ] Handle missing, empty, or malformed files gracefully via `NULL` pointer and field-count checks.

---

## Reusable Program Architecture Template

All 10 systems follow the same clean modular layout so skills transfer directly from System 01 to System 10:

```c
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

/* 1. Constants & Configuration (zero magic numbers) */
/* 2. Enumerations & Domain Structures */
/* 3. Global In-Memory State Arrays & ID Sequence Counters */
/* 4. Function Declarations (Forward Prototypes) */
/* 5. Conversion & Configuration Helpers */
/* 6. String, Date & Time Utilities */
/* 7. Safe Console Input Utilities (fgets + strtol/strtod) */
/* 8. Lookup & Business Rule Guards */
/* 9. File Loading & Saving Functions (Atomic State + Append-Only Logs) */
/* 10. Display, Invoice & Receipt Helpers */
/* 11. Core Menu Operations (CRUD, Transactions, Search, Statistics) */
/* 12. Main Entry Point (Startup Restore -> Menu Loop -> Exit Save) */
```

---

## Architecture & Engineering Review Questions

Use these 20 technical review questions to test deep understanding of any system in the repository:

1. What is a `struct` in C, and how does it improve domain modeling over parallel primitive arrays?
2. Why do these systems store records in arrays of `struct`s alongside an integer record counter?
3. What is the difference between an array and a structure in memory layout?
4. Why must transaction logs use `fopen(..., "a")` instead of `fopen(..., "w")`?
5. How does startup restoration prevent duplicate auto-generated IDs after restarting the program?
6. How does updating a record in a flat text file work without corrupting the rest of the file?
7. Why do mutable state saves write to a `.tmp` file and verify `ferror()` before calling `remove()` and `rename()`?
8. What happens when `fopen(..., "r")` is called on a file that does not exist yet, and how should the program respond?
9. How are duplicate IDs prevented before inserting new records?
10. How are per-category and global array capacity bounds enforced safely?
11. What is the scope and lifetime difference between `static` file-scope state arrays and local stack variables?
12. Why is every menu action and business guard decomposed into focused helper functions?
13. What is a pointer, and how does the `FILE *` stream handle work?
14. Why must C strings be compared with `strcmp()` rather than `==`?
15. How do pure-C Gregorian serial day numbers simplify date differences and interval overlap checks?
16. How are real-time statistics computed accurately without drifting out of sync with live records?
17. Why does `fgets()` + `strtol()` / `strtod()` prevent infinite input loops compared to `scanf("%d", ...)`?
18. Why does each system save immediately after every mutating operation in addition to saving on exit?
19. How does an atomic fund transfer (System 08) avoid leaving one account debited if saving fails?
20. If you were scaling one of these systems beyond flat text files, what architectural upgrades (e.g., SQLite, hash indexing, dynamic allocation) would you introduce first?
