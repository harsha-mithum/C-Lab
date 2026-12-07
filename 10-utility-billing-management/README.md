# Electricity and Water Billing Management System

> **Source:** [utility_billing_management.c](./utility_billing_management.c) (2,631 lines) · **Tutorial:** [TUTORIAL.md](./TUTORIAL.md) · **Monorepo Index:** [C-Lab](../README.md)

A standalone C11 console application for managing utility customer accounts, monotonic electricity and water meter readings, progressive slab tariff calculation, combined monthly bill generation, partial/full payment collection, overdue bill tracking, monthly revenue statistics, and multi-file persistence.

---

## Scenario

A municipal utility provider supplies both electricity and water to Domestic, Commercial, Industrial, and Government accounts. Each utility uses a three-band progressive slab tariff—meaning higher unit rates apply only to units consumed inside that band—combined with category-specific fixed monthly charges and discounts. The billing department needs a reliable console application that validates monotonic meter readings, blocks duplicate bills for the same customer and billing month, produces itemized slab breakdowns, supports partial payments while rejecting overpayments, flags overdue balances past their due date, and preserves complete reading, billing, and payment history.

---

## User Stories

- **As a Meter Reader**, I want to record monthly electricity and water readings with automatic validation against negative numbers and readings lower than the previous meter reading, so that consumption calculations are always accurate.
- **As a Billing Officer**, I want to generate combined monthly electricity and water bills using progressive 3-band tariffs, fixed monthly charges, and category discounts while blocking duplicate bills for the same month, so that statements are fair and consistent.
- **As a Payment Clerk**, I want to accept full or partial customer payments while rejecting overpayments above the outstanding balance and printing payment receipts, so that customer receivables stay reconciled.
- **As a Collections Supervisor**, I want to list all unpaid and **OVERDUE** bills (past their 15-day due window) alongside monthly consumption and revenue statistics, so that I can follow up on delinquent accounts promptly.

---

## System Configuration

### Progressive Utility Tariffs

Each rate applies strictly to units falling within that consumption band:

| Electricity Band | Rate per Unit (Rs.) | Water Band | Rate per Unit (Rs.) |
| :--- | :---: | :--- | :---: |
| First `30` units (`0–30`) | 10.00 | First `10` units (`0–10`) | 20.00 |
| Next `60` units (`31–90`) | 15.00 | Next `20` units (`11–30`) | 30.00 |
| Above `90` units (`> 90`) | 25.00 | Above `30` units (`> 30`) | 50.00 |

### Customer Categories, Fixed Monthly Charges & Discounts

| Customer Category | Fixed Monthly Charge (Rs.) | Discount |
| :--- | :---: | :---: |
| Domestic | 100.00 | 0% |
| Commercial | 300.00 | 5% |
| Industrial | 500.00 | 10% |
| Government | 150.00 | 15% |

- **Default Due Window:** `15` days after billing date (`DEFAULT_DUE_DAYS = 15`)

---

## Main Menu & Operations

```text
UTILITY BILLING MANAGEMENT SYSTEM
=================================

1. Register Customer
2. Record Electricity Reading
3. Record Water Reading
4. Generate Monthly Bill
5. View Customer Bill
6. Make Payment
7. View Payment History
8. View Outstanding Bills
9. View Monthly Statistics
10. Exit
```

- **Register Customer:** Auto-generates a unique utility account number, assigns electricity and water meter numbers, captures initial readings (`>= 0`), and saves to `customers.txt`.
- **Record Electricity / Water Reading:** Logs monthly readings (`YYYY-MM`), enforcing non-negative values and monotonic progression (`Current Reading >= Previous Reading`), computes consumed units, and appends to `electricity.txt` / `water.txt`.
- **Generate Monthly Bill:** Prevents duplicate monthly bills for the same customer and billing month, calculates progressive slab charges for both utilities plus the fixed charge and category discount, prints an itemized slab breakdown bill, and logs to `bills.txt`.
- **View Customer Bill:** Searches bills by Bill ID, Account Number, or Billing Month and displays itemized slab breakdowns and current payment status.
- **Make Payment:** Supports partial or full payments against unpaid bills (blocking overpayments above the outstanding balance), updates `PaidAmount`, `OutstandingBalance`, and `Status`, prints a payment receipt, and appends to `payments.txt`.
- **View Payment History / View Outstanding Bills:** Lists historical payments and identifies all unpaid/partially paid bills, flagging **OVERDUE** accounts past `DueDate`.
- **View Monthly Statistics:** Summarizes total electricity/water consumption, total billed amount, total collected revenue, total outstanding receivables, and unpaid customer counts by month and category.

---

## Business Rules & Progressive Billing Formula

- **Non-Negative & Monotonic Meter Readings:** Readings cannot be negative and new readings cannot be lower than the customer's previous meter reading.
- **No Duplicate Monthly Bills:** Each customer can receive at most one bill per `YYYY-MM` billing month.
- **No Overpayment:** Payments must be `> 0` and cannot exceed the bill's `OutstandingBalance` (within `MONEY_EPSILON = 0.005`).
- **Progressive Tariff Calculation Example:**
  - *100 units of electricity:* `(30 × 10) + (60 × 15) + (10 × 25) = 300 + 900 + 250 = Rs. 1,450.00`
  - *35 units of water:* `(10 × 20) + (20 × 30) + (5 × 50) = 200 + 600 + 250 = Rs. 1,050.00`
  - `Gross Amount = Electricity Charge + Water Charge + Fixed Charge`
  - `Discount = Gross Amount * (Discount % / 100)`
  - `Total Bill = Gross Amount - Discount`

---

## Data Models

- **Enums:** `CustomerCategory`, `BillStatus`
- **Structs:** `Customer`, `MeterReading`, `MonthlyBill`, `PaymentRecord`, `TariffBreakdown`

---

## Data Persistence & File Formats

| File | Update Strategy | Record Schema |
| :--- | :--- | :--- |
| `customers.txt` | Atomic rewrite (`.tmp` → `rename`) | `AccountNo\|Name\|Category\|Address\|Phone\|ElecMeterNo\|WaterMeterNo\|LastElecReading\|LastWaterReading\|RegisteredDate` |
| `electricity.txt` | **Append-only** (`"a"` mode) | `ReadingID\|AccountNo\|BillingMonth\|ReadingDate\|PrevReading\|CurrReading\|UnitsConsumed` |
| `water.txt` | **Append-only** (`"a"` mode) | `ReadingID\|AccountNo\|BillingMonth\|ReadingDate\|PrevReading\|CurrReading\|UnitsConsumed` |
| `bills.txt` | Append new / atomic update on payment | `BillID\|AccountNo\|Category\|BillingMonth\|BillDate\|DueDate\|ElecUnits\|WaterUnits\|ElecCharge\|WaterCharge\|FixedCharge\|GrossAmount\|DiscountRate\|DiscountAmount\|TotalBill\|PaidAmount\|OutstandingBalance\|Status` |
| `payments.txt` | **Append-only** (`"a"` mode) | `PaymentID\|BillID\|AccountNo\|BillingMonth\|PaymentDate\|AmountPaid\|BalanceAfter\|Method\|Reference` |

---

## Build & Run

> **Note:** `utility_billing_management.c` includes `<math.h>`, so link with `-lm` on Linux/macOS.

### Windows (PowerShell + MinGW GCC)

```powershell
cd 10-utility-billing-management
gcc -Wall -Wextra -Wpedantic -std=c11 -o utility_billing_management.exe utility_billing_management.c -lm
.\utility_billing_management.exe
```

### Linux / macOS (GCC)

```bash
cd 10-utility-billing-management
gcc -Wall -Wextra -Wpedantic -std=c11 -o utility_billing_management utility_billing_management.c -lm
./utility_billing_management
```

---

## Verification Checklist

1. Register customers across Domestic, Commercial, Industrial, and Government categories.
2. Record electricity and water readings; test rejection of negative values and readings lower than the previous reading.
3. Generate a monthly bill crossing all three tariff slabs (e.g., `> 90` electricity units and `> 30` water units) and verify exact progressive totals; attempt generating a second bill for the same month to confirm duplicate prevention.
4. Make a partial payment, verify overpayment rejection, inspect Outstanding/Overdue Bills, and restart the program to verify customers, readings, bills, and payment history restore intact.

---

## Further Reading

- **[TUTORIAL.md](./TUTORIAL.md)** — Full step-by-step guide covering the progressive slab engine, civil-date overdue checks, and design Q&A.
- **[PRACTICE_GUIDE.md](../PRACTICE_GUIDE.md)** — Shared C architecture patterns and file-handling reference across the monorepo.
