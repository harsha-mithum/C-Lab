# Step-by-Step Tutorial: Building the Electricity & Water Billing Management System in C

This tutorial walks step by step through [utility_billing_management.c](./utility_billing_management.c) — a standalone **Electricity and Water Billing Management System** in C.

> **Scenario:** A municipal utility provider managing Domestic, Commercial, Industrial, and Government accounts needs a billing console application to register metered accounts, record monotonic monthly electricity and water readings, compute combined bills using three-band progressive slab tariffs and category discounts, prevent duplicate monthly bills and overpayments, flag overdue accounts, and report monthly revenue and receivables.

By the end of this guide, you will understand how every module works, how the progressive slab tariff engine calculates electricity and water charges, how all business rules and multi-file persistence mechanisms operate, and how to compile and test every scenario.

---

## Architecture Overview

The program follows a clean, 12-section modular C architecture:

```mermaid
flowchart TD
    Startup["1. Startup: loadAllData()"] --> FilesIn["Reads customers.txt, electricity.txt,<br/>water.txt, bills.txt, payments.txt"]
    FilesIn --> Sync["Sync Latest Meter Readings & ID Sequences"]
    Sync --> Memory["In-Memory Arrays of Structs<br/>customers[], elecReadings[], waterReadings[],<br/>bills[], payments[]"]
    Memory --> Menu["Main Menu Loop (Options 1-10)"]
    Menu --> Ops["Core Operations<br/>Register / Record Readings / Generate Bill /<br/>View Bill / Make Payment / History / Outstanding / Stats"]
    Ops --> Rules["Tariff Engine & Business Rule Guards<br/>Progressive Slabs, Non-Negative & Monotonic Readings,<br/>No Duplicate Monthly Bills, No Overpayments, Overdue Check"]
    Rules --> StateSave["Atomic State Save (.tmp -> rename)<br/>customers.txt, bills.txt (updates on payment)"]
    Rules --> HistAppend["Append-Only Historical Logs ('a' mode)<br/>electricity.txt, water.txt, bills.txt (new), payments.txt"]
    Menu -->|Option 10: Exit| ExitSave["saveAllStateData() & Exit"]
```

### Section Map of `utility_billing_management.c`

| Section | Lines | Purpose |
| :--- | :---: | :--- |
| 1. Constants & Configuration | 47–95 | Capacity limits, electricity/water tariff bands, fixed charges, discounts, file paths |
| 2. Enumerations & Structures | 97–178 | Domain models (`Customer`, `MeterReading`, `MonthlyBill`, `PaymentRecord`, `TariffBreakdown`) |
| 3. Global State Arrays | 180–203 | In-memory arrays, record counters, auto-ID sequence counters |
| 4. Function Declarations | 205–294 | Forward prototypes for all helpers, persistence routines, and menu operations |
| 5. Conversion & Configuration Helpers | 296–383 | Category/status string converters, fixed charges, discount rates, currency rounding |
| 6. String, Date & Month Utilities | 385–595 | Case-insensitive matching, pipe splitting, civil-date arithmetic (`YYYY-MM-DD`), `YYYY-MM` validation |
| 7. Safe Console Input Utilities | 597–797 | Buffer-safe `fgets()` input, integer/double range validators, phone/date/month prompts |
| 8. Tariff Calculation & Business Rule Helpers | 799–954 | Progressive electricity & water slab calculators, duplicate guards, overdue & balance checks |
| 9. File Loading & Saving Functions | 956–1323 | Startup restoration, reading-to-customer sync, atomic `.tmp` saves, append-only logs |
| 10. Display Helpers | 1325–1479 | Tariff & category tables, itemized slab bill statement, payment receipt, reading summary |
| 11. Core Menu Operations | 1481–2563 | All 10 menu functions, multi-mode bill & payment search, overdue report, monthly statistics |
| 12. Main Function | 2565–2631 | Entry point, startup restoration banner, EOF-safe menu loop, exit persistence |

---

## Step 1: Headers, Constants, and System Configuration (Lines 39–95)

All utility rates, limits, and filenames are centralized as `#define` constants so there are no magic numbers hidden inside functions:

```c
#include <ctype.h>   /* isspace(), isdigit(), tolower() for validation & matching */
#include <math.h>    /* floor(), fabs(), isnan(), isinf() for currency rounding & checks */
#include <stdio.h>   /* FILE, fopen, fgets, fprintf, printf, remove, rename */
#include <stdlib.h>  /* strtol(), strtod(), atoi(), atof() for safe numeric parsing */
#include <string.h>  /* strcmp, strncmp, strcpy, strlen, strchr, memmove, memset */
#include <time.h>    /* time(), localtime() for default billing dates & months */
```

### Progressive Tariff Constants

| Utility | Band 1 | Band 2 | Band 3 |
| :--- | :--- | :--- | :--- |
| **Electricity** | First `30` units (`ELEC_BAND1_LIMIT`) @ Rs. `10.00` | Next `60` units, 31–90 (`ELEC_BAND2_LIMIT`) @ Rs. `15.00` | Above `90` units @ Rs. `25.00` |
| **Water** | First `10` units (`WATER_BAND1_LIMIT`) @ Rs. `20.00` | Next `20` units, 11–30 (`WATER_BAND2_LIMIT`) @ Rs. `30.00` | Above `30` units @ Rs. `50.00` |

### Customer Category Constants

| Category | Enum Value | Fixed Monthly Charge (Rs.) | Discount |
| :--- | :--- | :---: | :---: |
| Domestic | `CAT_DOMESTIC` | `100.00` (`FIXED_DOMESTIC`) | `0%` (`DISCOUNT_DOMESTIC`) |
| Commercial | `CAT_COMMERCIAL` | `300.00` (`FIXED_COMMERCIAL`) | `5%` (`DISCOUNT_COMMERCIAL`) |
| Industrial | `CAT_INDUSTRIAL` | `500.00` (`FIXED_INDUSTRIAL`) | `10%` (`DISCOUNT_INDUSTRIAL`) |
| Government | `CAT_GOVERNMENT` | `150.00` (`FIXED_GOVERNMENT`) | `15%` (`DISCOUNT_GOVERNMENT`) |

Data file constants:
- `customers.txt`, `electricity.txt`, `water.txt`, `bills.txt`, `payments.txt`
- `DEFAULT_DUE_DAYS = 15` (bills default to a 15-day payment window from the bill issue date)
- `MONEY_EPSILON = 0.005` (prevents IEEE-754 floating-point leftovers like `0.0000001` from keeping a paid bill open)

---

## Step 2: Modeling Entities with `enum` and `struct` (Lines 97–178)

### 2.1 Enumerations (`typedef enum`)

```c
typedef enum {
    CAT_DOMESTIC = 0,   /* Fixed Rs. 100,  0% discount */
    CAT_COMMERCIAL = 1, /* Fixed Rs. 300,  5% discount */
    CAT_INDUSTRIAL = 2, /* Fixed Rs. 500, 10% discount */
    CAT_GOVERNMENT = 3  /* Fixed Rs. 150, 15% discount */
} CustomerCategory;

typedef enum {
    BILL_UNPAID = 0,
    BILL_PARTIAL = 1,
    BILL_PAID = 2
} BillStatus;
```

Using `0..3` for `CustomerCategory` allows direct indexing into category-wise statistics arrays (`catCustCount[cat]`, `catBilled[cat]`, `catCollected[cat]`, `catOutstanding[cat]`) during reporting.

### 2.2 Structures (`typedef struct`)

Six structures model the complete utility billing domain:

1. **`Customer`** — Stores `accountNo` (auto-generated `ACC1001`, ...), `name`, `category`, `address`, `phone`, `elecMeterNo`, `waterMeterNo`, `lastElecReading`, `lastWaterReading`, and `registeredDate`.
2. **`MeterReading`** — Shared structure used for both `electricity.txt` and `water.txt`, recording `readingId` (`EL0001` / `WT0001`), `accountNo`, `billingMonth` (`YYYY-MM`), `readingDate` (`YYYY-MM-DD`), `prevReading`, `currReading`, and `unitsConsumed`.
3. **`MonthlyBill`** — Stores the complete combined monthly statement: `billId` (`BILL0001`), `accountNo`, `category`, `billingMonth`, `billDate`, `dueDate`, `elecUnits`, `waterUnits`, `elecCharge`, `waterCharge`, `fixedCharge`, `grossAmount`, `discountRate`, `discountAmount`, `totalBill`, `paidAmount`, `outstandingBalance`, and `status`.
4. **`PaymentRecord`** — Immutable payment ledger entry storing `paymentId` (`PAY0001`), `billId`, `accountNo`, `billingMonth`, `paymentDate`, `amountPaid`, `balanceAfter`, `method`, and `reference`.
5. **`TariffBreakdown`** — Helper struct returned by the progressive tariff calculators containing `band1Units`, `band1Charge`, `band2Units`, `band2Charge`, `band3Units`, `band3Charge`, and `totalCharge` so every bill printout can display the exact band-by-band math.

---

## Step 3: Global State Arrays & Auto-ID Sequences (Lines 180–203)

```c
static Customer customers[MAX_CUSTOMERS];
static int customerCount = 0;

static MeterReading elecReadings[MAX_READINGS];
static int elecReadingCount = 0;

static MeterReading waterReadings[MAX_READINGS];
static int waterReadingCount = 0;

static MonthlyBill bills[MAX_BILLS];
static int billCount = 0;

static PaymentRecord payments[MAX_PAYMENTS];
static int paymentCount = 0;

static int nextAccountSeq = 1001;  /* ACC1001, ACC1002, ... */
static int nextElecReadSeq = 1;    /* EL0001, EL0002, ... */
static int nextWaterReadSeq = 1;   /* WT0001, WT0002, ... */
static int nextBillSeq = 1;        /* BILL0001, BILL0002, ... */
static int nextPaymentSeq = 1;     /* PAY0001, PAY0002, ... */
```

- Every loader scans existing IDs with `extractTrailingNumber()` and advances its sequence counter past the highest stored ID so restarting the program never produces duplicate account numbers, reading IDs, bill IDs, or payment IDs.

---

## Step 4: Conversion, Configuration & Currency Helpers (Lines 296–383)

- `categoryToStr()` / `strToCategory()` and `billStatusToStr()` / `strToBillStatus()` convert cleanly between readable text in `.txt` files (`Domestic`, `PARTIAL`) and C enums in memory.
- `getCategoryFixedCharge()` and `getCategoryDiscountRate()` map each `CustomerCategory` to its configured fixed monthly charge and discount rate.
- `roundCurrency(double value)` rounds every monetary intermediate to 2 decimal places using `floor(value * 100.0 + 0.5) / 100.0` (and zeroes out tiny negative-zero artifacts), ensuring `paidAmount + outstandingBalance == totalBill` always holds to the cent.

---

## Step 5: String, Civil-Date, and `YYYY-MM` Utilities (Lines 385–595)

1. **Case-Insensitive Matching (`equalsIgnoreCase`, `containsIgnoreCase`):**
   Lets users enter `acc1001` or `ACC1001`, `bill0001` or `BILL0001`, and search partial customer names regardless of case.
2. **Pipe Field Splitter (`splitPipeFields`):**
   Splits text-file lines strictly on `|` without choking on spaces inside customer names/addresses or empty optional fields.
3. **Calendar & Overdue Date Arithmetic (`parseDate`, `dateToSerialDays`, `serialDaysToDate`, `addDaysToDate`, `dateDiffDays`):**
   - `parseDate()` enforces strict `YYYY-MM-DD` format with leap-year checking (`isLeapYear`, `daysInMonth`).
   - `dateToSerialDays()` and `serialDaysToDate()` implement Howard Hinnant's exact civil-date conversion so adding 15 days for a default due date (`addDaysToDate`) crosses month boundaries (e.g., `2026-11-20` + 15 days = `2026-12-05`) and leap years accurately, and `dateDiffDays(dueDate, refDate)` computes exact overdue days.
4. **Billing Month Validation (`parseYearMonth`, `compareYearMonth`):**
   Validates strict `YYYY-MM` billing months and compares them chronologically so a new reading cannot be backdated before an already-recorded later month.

---

## Step 6: Bulletproof Console Input Utilities (Lines 597–797)

All user input avoids raw `scanf()` and routes through `fgets()`-based helpers:

- **`readLine()`:** Reads an entire line, strips `\n`, flushes excess characters on overflow, and trims surrounding whitespace.
- **`readIntInRange()` / `readDoubleInRange()`:** Parse via `strtol()` / `strtod()`, verify `*endPtr == '\0'` (rejecting inputs like `120abc` or `NaN`), and enforce bounds.
- **`readValidatedString()`:** Blocks empty strings (unless `allowEmpty` is enabled), blocks the `|` delimiter so user input can never corrupt pipe-delimited text files, and enforces exact destination buffer lengths.
- **`readValidatedPhone()`:** Validates 7–15 digits (allowing `+`, `-`, and spaces).
- **`readValidDate()` & `readValidYearMonth()`:** Loop until valid `YYYY-MM-DD` or `YYYY-MM` values are provided, with Enter-to-accept defaults.

---

## Step 7: Progressive Tariff Engine & Business Rules (Lines 799–954)

### 7.1 Progressive Slab Calculation (`calculateElectricityTariff` & `calculateWaterTariff`)

In a **progressive tariff**, each rate applies **only to the units falling inside that consumption band**—never to all units at the highest band's rate.

```c
TariffBreakdown calculateElectricityTariff(double units) {
    TariffBreakdown tb;
    memset(&tb, 0, sizeof(tb));
    if (units <= 0.0) return tb;

    tb.band1Units = (units > ELEC_BAND1_LIMIT) ? ELEC_BAND1_LIMIT : units;
    double rem1   = units - tb.band1Units;
    tb.band2Units = (rem1 > ELEC_BAND2_LIMIT) ? ELEC_BAND2_LIMIT : rem1;
    tb.band3Units = rem1 - tb.band2Units;

    tb.band1Charge = roundCurrency(tb.band1Units * ELEC_BAND1_RATE);
    tb.band2Charge = roundCurrency(tb.band2Units * ELEC_BAND2_RATE);
    tb.band3Charge = roundCurrency(tb.band3Units * ELEC_BAND3_RATE);
    tb.totalCharge = roundCurrency(tb.band1Charge + tb.band2Charge + tb.band3Charge);
    return tb;
}
```

#### Worked Example (`ACC1001` – Domestic, 120 Electricity Units & 45 Water Units)

- **Electricity (120 units):**
  - Band 1 (first 30 units): $30 \times 10 = \text{Rs. } 300.00$
  - Band 2 (next 60 units, 31–90): $60 \times 15 = \text{Rs. } 900.00$
  - Band 3 (remaining 30 units, >90): $30 \times 25 = \text{Rs. } 750.00$
  - **Electricity Subtotal:** $\text{Rs. } 1,950.00$
- **Water (45 units):**
  - Band 1 (first 10 units): $10 \times 20 = \text{Rs. } 200.00$
  - Band 2 (next 20 units, 11–30): $20 \times 30 = \text{Rs. } 600.00$
  - Band 3 (remaining 15 units, >30): $15 \times 50 = \text{Rs. } 750.00$
  - **Water Subtotal:** $\text{Rs. } 1,550.00$
- **Combined Bill Formula:**
  $$\text{Gross Amount} = \text{Electricity Charge} + \text{Water Charge} + \text{Fixed Monthly Charge}$$
  $$\text{Discount Amount} = \text{Gross Amount} \times \frac{\text{Discount \%}}{100}$$
  $$\text{Total Monthly Bill} = \text{Gross Amount} - \text{Discount Amount}$$
  For `ACC1001` (Domestic: Rs. 100 fixed, 0% discount):
  $$\text{Total Bill} = (1950 + 1550 + 100) - 0 = \text{Rs. } 3,600.00$$

### 7.2 Business Rules Enforced

1. **No Negative Meter Readings:** Both initial readings (Option 1) and monthly readings (Options 2 & 3) reject any value `< 0.0`.
2. **Monotonic Readings (`currReading >= prevReading`):** Options 2 and 3 compare against `cust->lastElecReading` / `cust->lastWaterReading` and reject any reading lower than the previous reading.
3. **No Duplicate Monthly Readings or Backdated Months:** `findElecReadingByAccountMonth()` and `findWaterReadingByAccountMonth()` prevent recording two readings for the same customer and month, and `compareYearMonth()` ensures readings progress chronologically.
4. **No Duplicate Monthly Bills:** `findBillByAccountMonth()` blocks generating a second bill for the same customer and `YYYY-MM` month.
5. **No Overpayments:** `makePayment()` rejects payments `<= 0` or `> bill->outstandingBalance + MONEY_EPSILON`, ensuring customers cannot pay more than what is owed.
6. **Persistent Outstanding & Overdue Tracking:** Unpaid and partially paid bills remain `UNPAID` or `PARTIAL` until `outstandingBalance <= MONEY_EPSILON`. `isBillOverdue()` flags any non-paid bill whose `dueDate < referenceDate` along with the exact number of days overdue.

---

## Step 8: Text File Persistence Layer (Lines 956–1323)

### 8.1 Pipe-Delimited (`|`) File Schemas

Every file starts with a `#` header comment (skipped on load) and uses `|` as the delimiter:

| File | Open Modes | Persistence Strategy | Record Format |
| :--- | :---: | :--- | :--- |
| `customers.txt` | `"r"` / `"w"` | Atomic `.tmp` + `remove()` + `rename()` | `AccountNo\|Name\|Category\|Address\|Phone\|ElecMeterNo\|WaterMeterNo\|LastElecReading\|LastWaterReading\|RegisteredDate` |
| `electricity.txt` | `"r"` / `"a"` | **Append-only** (preserves all monthly history) | `ReadingID\|AccountNo\|BillingMonth\|ReadingDate\|PrevReading\|CurrReading\|UnitsConsumed` |
| `water.txt` | `"r"` / `"a"` | **Append-only** (preserves all monthly history) | `ReadingID\|AccountNo\|BillingMonth\|ReadingDate\|PrevReading\|CurrReading\|UnitsConsumed` |
| `bills.txt` | `"r"` / `"a"` / `"w"` | **Append on bill creation** (`"a"`); atomic rewrite on payment (preserves every historical bill) | `BillID\|AccountNo\|Category\|BillingMonth\|BillDate\|DueDate\|ElecUnits\|WaterUnits\|ElecCharge\|WaterCharge\|FixedCharge\|GrossAmount\|DiscountRate\|DiscountAmount\|TotalBill\|PaidAmount\|OutstandingBalance\|Status` |
| `payments.txt` | `"r"` / `"a"` | **Append-only** (never overwritten) | `PaymentID\|BillID\|AccountNo\|BillingMonth\|PaymentDate\|AmountPaid\|BalanceAfter\|Method\|Reference` |

### 8.2 Why This Hybrid Persistence Design Matters

- **Append-only logs (`electricity.txt`, `water.txt`, `payments.txt`):** Always opened in `"a"` mode via `appendElectricityReading()`, `appendWaterReading()`, and `appendPaymentRecord()`. Exiting via `saveAllStateData()` **never** overwrites them, so historical meter readings and payment receipts are permanently preserved.
- **Bills (`bills.txt`):** Newly generated bills are appended with `"a"` mode (`appendBillRecord()`), never overwriting old bills. When a payment reduces a bill's `outstandingBalance`, `saveBills()` writes all bills (both old and updated) to `bills.tmp`, checks `ferror()`, removes the old file, and atomically renames `bills.tmp` to `bills.txt`.
- **Startup Synchronization (`loadAllData()`):** Restores all 5 files and verifies each customer's `lastElecReading` and `lastWaterReading` against the latest historical entries in `electricity.txt` and `water.txt`.

---

## Step 9: Bill Lifecycle & Menu-by-Menu Walkthrough (Lines 1481–2563)

### Bill Payment State Machine

```mermaid
stateDiagram-v2
    [*] --> UNPAID: Generate Monthly Bill (Option 4)
    UNPAID --> PARTIAL: Partial Payment < Outstanding (Option 6)
    UNPAID --> PAID: Full Payment == Outstanding (Option 6)
    PARTIAL --> PARTIAL: Additional Partial Payment (Option 6)
    PARTIAL --> PAID: Final Settling Payment (Option 6)
    PAID --> [*]
```

### The 10 Menu Operations

1. **`1. Register Customer` (`registerCustomer`, line 1501):**
   Displays the tariff and category reference table, automatically generates the next unique Account Number (`ACC1001`, `ACC1002`, ...), captures customer details, category (`1–4`), meter numbers (with auto-defaults `EM-1001` / `WM-1001`), non-negative initial readings, and registration date, and atomically saves `customers.txt`.
2. **`2. Record Electricity Reading` (`recordElectricityReading`, line 1576):**
   Lists customers, displays the previous electricity reading, validates `YYYY-MM` (blocking duplicate/backdated months) and `newReading >= prevReading >= 0`, computes consumed units and estimated progressive charge, appends to `electricity.txt`, and updates `customers.txt`.
3. **`3. Record Water Reading` (`recordWaterReading`, line 1680):**
   Mirrors Option 2 for water meters, appending to `water.txt` and updating `customers.txt`.
4. **`4. Generate Monthly Bill` (`generateMonthlyBill`, line 1784):**
   Blocks duplicate bills for the same customer and month, retrieves the month's electricity and water readings (warning and asking confirmation if one utility has no reading), computes progressive slab charges, fixed monthly charge, category discount, net bill, and due date (default +15 days), appends to `bills.txt`, and prints the full itemized bill statement.
5. **`5. View Customer Bill` (`viewCustomerBillMenu`, line 1911):**
   Provides a 4-way search sub-menu:
   - Search by Bill ID (full slab breakdown + linked payments)
   - Search by Customer Account Number (customer profile + complete multi-month bill history + optional slab detail drill-down)
   - Search by Customer Name (case-insensitive substring search)
   - List Bills by Billing Month (`YYYY-MM`)
6. **`6. Make Payment` (`makePayment`, line 2084):**
   Lists all open (`UNPAID`/`PARTIAL`) bills, validates positive payment amount not exceeding the outstanding balance, captures payment date, method (`Cash`, `Card`, `Bank Transfer`, `Online`), and reference, updates the bill's `paidAmount`, `outstandingBalance`, and `status`, appends the immutable receipt to `payments.txt`, atomically updates `bills.txt`, and prints a formatted **Utility Payment Receipt**.
7. **`7. View Payment History` (`viewPaymentHistoryMenu`, line 2222):**
   Displays all payments or filters by Account Number, Bill ID, or Billing Month, with record count and total collected.
8. **`8. View Outstanding Bills` (`viewOutstandingBills`, line 2290):**
   Prompts for a reference date (default: today), lists every unpaid and partially paid bill, flags past-due bills as `OVERDUE (Xd)` vs. `Current`, and summarizes total unpaid bills, overdue bills, unique unpaid/overdue customers, total outstanding balance, and total overdue balance.
9. **`9. View Monthly Statistics` (`viewMonthlyStatistics`, line 2370):**
   For a selected `YYYY-MM` month, reports:
   - Electricity & water consumption (units) and progressive charges (Rs.)
   - Fixed charges, gross billed, discounts given, net monthly billed
   - Revenue collected against that month's bills AND total cash payments received during that calendar month
   - Outstanding balance and unique unpaid customer count
   - Category-wise breakdown table (`Domestic`, `Commercial`, `Industrial`, `Government`)
   - Highest electricity consumer and highest water consumer for the month
   - Cumulative all-time totals across all stored readings, bills, and payments
10. **`10. Exit` (`main`, line 2618):**
    Calls `saveAllStateData()` to persist `customers.txt` and `bills.txt` while keeping `electricity.txt`, `water.txt`, and `payments.txt` untouched.

---

## Step 10: Program Entry Point (`main`, Lines 2568–2631)

```c
int main(void) {
    loadAllData();
    /* Print startup banner showing restored record counts across all 5 files */
    ...
    do {
        displayMainMenu();
        choice = readIntInRange("\nEnter your choice (1-10): ", 1, 10);
        if (choice == -1) {
            saveAllStateData();
            break;
        }
        switch (choice) {
            /* Dispatch options 1..10 */
        }
    } while (choice != 10);
    return 0;
}
```

- Every mutating action persists immediately **and** Option 10 saves state again at exit, protecting data against crashes while fulfilling the exit-save requirement.
- Checking `choice == -1` guarantees clean termination on `EOF` (such as piped test input).

---

## Step 11: Compiling, Running, and End-to-End Testing

### 11.1 Compile with Strict Warnings (Windows PowerShell + MinGW GCC)

```powershell
cd "10-utility-billing-management"
gcc -Wall -Wextra -Werror -std=c11 -O2 utility_billing_management.c -o utility_billing_management.exe -lm
```

Expected output: **0 warnings, 0 errors**.

### 11.2 Run the Application

```powershell
.\utility_billing_management.exe
```

### 11.3 Recommended End-to-End Test Walkthrough

Run through the following test flow to verify meter validation, progressive billing, partial payments, overdue checks, and persistence:

1. **Customer Registration & Auto Account Numbers (Option 1):**
   Register 4 customers across all categories:
   - `ACC1001` – Kamal Perera (`Domestic`, initial Elec `100`, Water `20`)
   - `ACC1002` – Lanka Mart Pvt Ltd (`Commercial`, initial Elec `500`, Water `100`)
   - `ACC1003` – Apex Textiles Ltd (`Industrial`, initial Elec `1000`, Water `200`)
   - `ACC1004` – Central Public Library (`Government`, initial Elec `0`, Water `0`)
2. **Meter Reading Entry & Validation Guards (Options 2 & 3):**
   - For `ACC1001` (`2026-11`), attempt `-10` (capture **`Meter reading cannot be negative`**) and `80` (capture **`cannot be less than previous reading (100.00)`**), then enter valid reading `220` (`120` units).
   - Record water reading `65` (`45` units) after testing decreasing reading `15`.
   - Record `2026-11` readings for `ACC1002` (`550` / `125`) and `ACC1003` (`1200` / `250`).
3. **Progressive Billing & Duplicate Bill Prevention (Option 4):**
   - Generate `BILL0001` for `ACC1001` (`2026-11`, due `2026-11-20`) → capture the full 3-band progressive breakdown totaling **Rs. 3,600.00**.
   - Re-attempt `ACC1001` for `2026-11` → capture **`[Error] Duplicate Bill Blocked`**.
   - Generate `BILL0002` (`ACC1002`, 5% Commercial discount → **Rs. 1,472.50**) and `BILL0003` (`ACC1003`, 10% Industrial discount → **Rs. 5,625.00**).
4. **Payment, Overpayment Blocking & Partial Balance (Option 6):**
   - On `BILL0001` (outstanding Rs. 3,600.00), attempt Rs. `5000` → capture **`Overpayment is not allowed`**.
   - Pay Rs. `2000.00` (Cash) → capture the **Payment Receipt** showing Remaining Balance **Rs. 1,600.00** (`PARTIAL`).
   - Pay `BILL0002` in full (Rs. `1472.50`, Bank Transfer) → status becomes `PAID`.
5. **Search Previous Bills, Payment History & Overdue Report (Options 5, 7, 8):**
   - Search `BILL0001` (Option 5 → 1) to display the itemized slab bill and linked payment `PAY0001`.
   - View Payment History (Option 7 → 1) showing all appended records from `payments.txt`.
   - View Outstanding Bills as of `2026-12-07` (Option 8) showing `BILL0001` and `BILL0003` flagged **`OVERDUE (17d)`**.
6. **Monthly Statistics (Option 9):**
   Generate the `2026-11` statistics report showing total units, charges, discounts, revenue collected, outstanding balance, category-wise breakdown, highest consumers, and all-time totals.
7. **Data Restoration After Restart (Option 10 → Restart):**
   Exit via Option 10, relaunch `.\utility_billing_management.exe`, and capture the startup banner (`Restored Data -> Customers: 4 | Elec Readings: 5 | Water Readings: 5 | Bills: 5 | Payments: 2`) plus Option 5/9 confirming full persistence.

---

## Step 12: Architecture & Design Q&A

| Design Question | Direct Answer from `utility_billing_management.c` |
| :--- | :--- |
| **How does a progressive tariff differ from a flat slab tariff?** | In a flat tariff, 120 electricity units would all be billed at Rs. 25 (Rs. 3,000). In this system's progressive tariff (`calculateElectricityTariff()`), the first 30 units are billed at Rs. 10, the next 60 at Rs. 15, and only the remaining 30 above 90 at Rs. 25—totaling Rs. 1,950. |
| **How do you guarantee unique customer account numbers even after restarting the program?** | `loadCustomers()` scans every restored `ACCxxxx` ID using `extractTrailingNumber()` and advances `nextAccountSeq` past the highest stored number. `registerCustomer()` also verifies uniqueness with `findCustomerByAccount()` in a loop before assigning the ID. |
| **How do you prevent negative or decreasing meter readings?** | Both `recordElectricityReading()` and `recordWaterReading()` check `newReading < 0.0` and `newReading < cust->lastElecReading` (or `lastWaterReading`) inside a validation loop before accepting the reading. |
| **How do you stop duplicate bills for the same customer and month?** | `generateMonthlyBill()` calls `findBillByAccountMonth(cust->accountNo, billingMonth)` before computing or saving any bill; if a matching record exists, generation is aborted with a duplicate-bill error. |
| **Why do `electricity.txt`, `water.txt`, and `payments.txt` use `"a"` mode while `customers.txt` and `bills.txt` use `.tmp` + `rename()`?** | Meter readings and payment receipts are append-only historical logs that must never be erased, so `"a"` mode appends safely. Customer latest readings and bill outstanding balances mutate over time, so atomic temp-file rewrites update those fields without losing any prior records or corrupting files on write errors. |
| **How are overdue bills detected in pure C without external libraries?** | `dateToSerialDays()` converts both `bill->dueDate` and the user's reference date into exact integer day numbers (accounting for leap years). `isBillOverdue()` checks that the bill is not `PAID` and that `dateDiffDays(dueDate, refDate) > 0`, returning the exact overdue day count. |
| **Why is `MONEY_EPSILON` (`0.005`) used alongside `roundCurrency()`?** | Binary floating-point (`double`) cannot represent some decimal fractions exactly (e.g., `1472.50 - 1472.50` after repeated additions might leave `1e-13`). Rounding intermediates to 2 decimal places and treating balances `<= 0.005` as zero prevents fully settled bills from staying `PARTIAL`. |
| **What happens if a customer tries to pay more than their outstanding balance?** | `makePayment()` checks `payAmt > bill->outstandingBalance + MONEY_EPSILON` and rejects the transaction with an explicit error showing the maximum payable outstanding amount. |
