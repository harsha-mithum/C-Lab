# Step-by-Step Tutorial: Building the Bank Account & Transaction Management System in C

This tutorial walks step by step through [bank_management.c](./bank_management.c) — a standalone **Bank Account and Transaction Management System** in C.

> **Scenario:** A retail bank branch needs a core ledger console application to manage customer accounts across Savings, Current, and Fixed Deposit products, enforce minimum balances, daily withdrawal limits, and Fixed Deposit maturity locks, award a +1% Senior Citizen annual interest bonus, execute atomic inter-account fund transfers with rollback safety, and preserve an immutable transaction ledger.

By the end of this guide, you will understand how every module works, why each design decision was made, how all banking business rules and ledger-safe text persistence operate, and how to compile and test every scenario.

---

## Architecture Overview

The program follows a clean, 12-section modular C architecture:

```mermaid
flowchart TD
    Startup["1. Startup: loadAllData()"] --> FilesIn["Reads customers.txt, accounts.txt,<br/>fixed_deposits.txt, transactions.txt"]
    FilesIn --> Memory["In-Memory Arrays of Structs<br/>customers[], accounts[], fixedDeposits[], transactions[]"]
    Memory --> Menu["Main Menu Loop (Options 1-10)"]
    Menu --> Ops["Core Banking Operations<br/>Create/Close / Deposit / Withdraw / Transfer / Balance / Search / History / Interest / Stats"]
    Ops --> Rules["Business Rule Guards<br/>Unique IDs, Min Balance, Daily Withdrawal Limit,<br/>FD Maturity Lock, Atomic Transfer Rollback"]
    Rules --> StateSave["Atomic State Save (.tmp -> rename)<br/>customers.txt, accounts.txt, fixed_deposits.txt"]
    Rules --> HistAppend["Append-Only Ledger ('a' mode)<br/>transactions.txt"]
    Menu -->|Option 10: Exit| ExitSave["saveAllStateData() & Exit"]
```

### Section Map of `bank_management.c`

| Section | Lines | Purpose |
| :--- | :---: | :--- |
| 1. Constants & Configuration | 36–70 | Account minimums, daily limits, base/bonus interest rates, capacity caps, file names |
| 2. Enumerations & Structures | 71–158 | Domain models (`Customer`, `Account`, `FixedDeposit`, `Transaction`) and enums |
| 3. Global State Arrays | 159–179 | In-memory record arrays, record counters, and auto-ID sequence counters |
| 4. Function Declarations | 180–281 | Forward prototypes for all helpers, persistence, display, and menu operations |
| 5. Conversion & Configuration Helpers | 282–406 | Enum-to-string converters, account rule lookups, Senior Citizen bonus calculation |
| 6. String, Date & Time Utilities | 407–576 | Case-insensitive search, pipe splitting, calendar math (`addMonthsToDate`, `daysBetweenDates`) |
| 7. Safe Console Input Utilities | 577–740 | `fgets()`-based validators for ints, doubles, strings, phones, dates, and Y/N confirmations |
| 8. ID Generators, Lookups & Calculations | 741–815 | Unique ID generators, daily withdrawal summation, annual & FD maturity interest math |
| 9. File Loading & Saving Functions | 816–1188 | Startup restore, atomic `.tmp` state rewrites, append-only transaction & paired transfer logs |
| 10. Display & Receipt Helpers | 1189–1343 | Config tables, account detail views, formatted Transaction & Fund Transfer receipts |
| 11. Core Menu Operations | 1344–2866 | All 10 menu options, customer registration, account closure, atomic transfer, statistics |
| 12. Main Function | 2867–2918 | Entry point, startup data restoration banner, EOF-safe menu loop, clean exit save |

---

## Step 1: Headers, Constants, and Bank Configuration (Lines 30–70)

All bank account configuration rules are declared as `#define` constants at the top of `bank_management.c` so there are zero magic numbers buried in logic:

```c
#include <ctype.h>   /* isspace(), isdigit(), tolower() for validation & matching */
#include <stdio.h>   /* FILE, fopen, fgets, fprintf, sscanf, printf */
#include <stdlib.h>  /* strtol(), strtod(), atoi() for safe numeric parsing */
#include <string.h>  /* strcmp, strcpy, strlen, strchr, memmove, memset */
#include <time.h>    /* time(), localtime() for transaction dates and timestamps */
```

Key account configuration constants:

| Account Type | Min Balance Constant | Minimum Balance | Daily Limit Constant | Max Daily Withdrawal | Rate Constant | Base Annual Rate |
| :--- | :--- | :---: | :--- | :---: | :--- | :---: |
| Savings | `MIN_BAL_SAVINGS` | Rs. 1,000.00 | `MAX_DAILY_WITHDRAW_SAVINGS` | Rs. 50,000.00 | `RATE_SAVINGS` | 4.0% |
| Current | `MIN_BAL_CURRENT` | Rs. 5,000.00 | `MAX_DAILY_WITHDRAW_CURRENT` | Rs. 100,000.00 | `RATE_CURRENT` | 1.0% |
| Fixed Deposit | `MIN_BAL_FIXED_DEPOSIT` | Rs. 10,000.00 | `MAX_DAILY_WITHDRAW_FD` | Blocked before maturity | `RATE_FIXED_DEPOSIT` | 8.0% |

Additional constants:
- `SENIOR_BONUS_RATE 1.0` — gives **Senior Citizen** customers an additional **+1.0%** annual interest across all account types (Savings: `5%`, Current: `2%`, Fixed Deposit: `9%`).
- `MONEY_EPS 1e-6` — prevents binary floating-point rounding artifacts when comparing balances against exact limits (such as withdrawing down to an exact Rs. 1,000.00 minimum balance).
- File name constants: `customers.txt`, `accounts.txt`, `transactions.txt`, and `fixed_deposits.txt`.

> **Why this matters:** If bank policy changes—such as raising the Savings daily limit to Rs. 75,000 or the Senior Citizen bonus to +1.5%—you modify a single `#define` line and recompile.

---

## Step 2: Modeling Banking Entities with `enum` and `struct` (Lines 71–158)

### 2.1 Enumerations (`typedef enum`)

Five enums give compile-time type safety for every categorical field:
- **`AccountType`**: `ACC_SAVINGS`, `ACC_CURRENT`, `ACC_FIXED_DEPOSIT`
- **`CustomerType`**: `CUST_PREMIUM`, `CUST_REGULAR`, `CUST_SENIOR_CITIZEN`
- **`AccountStatus`**: `STATUS_ACTIVE`, `STATUS_CLOSED`
- **`FDStatus`**: `FD_ACTIVE`, `FD_MATURED`, `FD_CLOSED`
- **`TransactionType`**: `TXN_DEPOSIT`, `TXN_WITHDRAWAL`, `TXN_TRANSFER_OUT`, `TXN_TRANSFER_IN`, `TXN_INTEREST`, `TXN_OPENING`, `TXN_CLOSING`

### 2.2 Structures (`typedef struct`)

Four structures model the bank's entities and map 1-to-1 to the four required text files:

1. **`Customer`** — `customerId`, `name`, `nic`, `phone`, `address`, `type` (`Premium` / `Regular` / `Senior Citizen`), `registeredDate`.
2. **`Account`** — `accountNumber`, `customerId`, `type`, `balance`, `minBalance`, `maxDailyWithdrawal`, `interestRate` (effective annual rate), `dailyWithdrawn`, `lastWithdrawalDate`, `openDate`, `status` (`ACTIVE` / `CLOSED`), `closeDate`.
3. **`FixedDeposit`** — `fdId`, `accountNumber`, `customerId`, `principalAmount`, `interestRate`, `termMonths`, `startDate`, `maturityDate`, `maturityAmount`, `status` (`ACTIVE` / `MATURED` / `CLOSED`).
4. **`Transaction`** — Immutable ledger record storing `transactionId`, `accountNumber`, `relatedAccount` (counterparty account on transfers, else `NONE`), `type`, `amount`, `balanceBefore`, `balanceAfter`, `date`, `timeStr`, and `remarks`.

---

## Step 3: In-Memory State Arrays & Sequence Counters (Lines 159–179)

```c
static Customer customers[MAX_CUSTOMERS];
static int customerCount = 0;

static Account accounts[MAX_ACCOUNTS];
static int accountCount = 0;

static FixedDeposit fixedDeposits[MAX_FIXED_DEPOSITS];
static int fdCount = 0;

static Transaction transactions[MAX_TRANSACTIONS];
static int transactionCount = 0;

static int nextCustomerSeq = 1;
static int nextAccountSeq = 1001;
static int nextFDSeq = 1;
static int nextTxnSeq = 1;
```

- Every entity array is paired with a `*Count` variable.
- Four sequence counters generate human-readable IDs (`C001`, `ACC1001`, `FD0001`, `TXN00001`).
- On startup, each loader inspects the highest existing numeric suffix in its file and advances the corresponding `next*Seq` counter past it so restarting the application never produces duplicate IDs.

---

## Step 4: Conversion & Interest-Rate Helpers (Lines 282–406)

Files store clear text (`Savings`, `Senior Citizen`, `TRANSFER_OUT`), while memory uses compact enums. Section 5 provides bidirectional converters (`*ToStr()` / `strTo*()`) plus centralized policy lookup functions:
- `getAccountMinBalance(AccountType)`
- `getAccountMaxDailyWithdrawal(AccountType)`
- `getAccountBaseInterestRate(AccountType)`
- `getCustomerInterestBonus(CustomerType)` → returns `1.0` for `CUST_SENIOR_CITIZEN`, `0.0` otherwise
- `getEffectiveInterestRate(AccountType, CustomerType)` → returns `baseRate + bonus`

Every `strTo*()` parser matches case-insensitively and returns `0` on invalid text so corrupted lines never break startup loading.

---

## Step 5: String, Pipe-Field, and Calendar Date Utilities (Lines 407–576)

1. **Case-Insensitive Matching (`equalsIgnoreCase`, `containsIgnoreCase`):**
   Lets users enter `acc1001` or `ACC1001`, `c001` or `C001`, and search partial customer names regardless of letter case.
2. **Safe Pipe Splitting (`splitPipeFields`):**
   Splits each line in place at `|` delimiters without breaking on spaces inside customer names, addresses, or remarks—and safely handles empty fields (unlike `sscanf("%[^|]|...")`).
3. **Calendar & Maturity Date Math (`parseDate`, `addMonthsToDate`, `daysBetweenDates`):**
   - `parseDate()` enforces exact `YYYY-MM-DD` format with leap-year validation (`isLeapYear`, `daysInMonth`).
   - `addMonthsToDate()` calculates exact Fixed Deposit maturity dates (e.g., `2026-12-07` + 12 months → `2027-12-07`, clamping end-of-month dates like Jan 31 + 1 month → Feb 28/29).
   - `daysBetweenDates()` uses Howard Hinnant's civil-date serial conversion to report the exact number of days remaining before a Fixed Deposit matures.

---

## Step 6: Bulletproof Console Input Utilities (Lines 577–740)

To avoid `scanf()` buffer bugs and infinite loops on non-numeric input, every prompt uses `fgets()`-based helpers:

- **`readLine()`:** Reads an entire line, strips `\n`, flushes excess characters on long input, and trims whitespace.
- **`readIntInRange()` / `readDoubleInRange()`:** Parse via `strtol()` / `strtod()`, verify `*endPtr == '\0'` (rejecting inputs like `500abc`), and enforce valid bounds.
- **`readValidatedString()`:** Blocks empty strings (when required), rejects the `|` character so user text can never corrupt pipe-delimited files, and enforces destination buffer sizes.
- **`readValidatedPhone()`:** Requires 7–15 digits (allowing `+`, `-`, spaces).
- **`readValidDate()`:** Accepts `YYYY-MM-DD` dates with Enter-for-today default.
- **`readYesNo()`:** Accepts `Y`/`Yes` or `N`/`No` cleanly for confirmations.

---

## Step 7: Banking Business Rules Engine (Lines 741–815 & Section 11)

Every core banking business rule is enforced before any balance or file is modified:

1. **Unique Account Numbers & Customer IDs (`findAccountByNumber`, `findCustomerById`):**
   Duplicate IDs/account numbers are rejected case-insensitively across both active and closed accounts. Auto-generators also loop past any manually entered custom numbers.
2. **Deposits Strictly Greater Than Zero (`depositMoney`, line 1784):**
   Zero and negative deposits are rejected (`amount <= MONEY_EPS`). Closed accounts and existing Fixed Deposits also reject ad-hoc deposits.
3. **Minimum Balance Protection (`createAccountForCustomer`, `withdrawMoney`, `transferMoney`):**
   - Opening deposit must be at least the account type's minimum balance (`Rs. 1,000` / `Rs. 5,000` / `Rs. 10,000`).
   - Withdrawals and outgoing transfers require `(balance - amount) + MONEY_EPS >= minBalance`.
4. **Daily Withdrawal Limit Tracking (`getDailyWithdrawnAmount`, line 795):**
   Sums all `TXN_WITHDRAWAL` records for that account on the exact transaction date (`YYYY-MM-DD`), ensuring multiple withdrawals on the same day can never exceed `Rs. 50,000` (Savings) or `Rs. 100,000` (Current), even across program restarts!
5. **Fixed Deposit Maturity Lock (`withdrawMoney` & `closeAccount`):**
   Compares the transaction/closure date against `fd->maturityDate`:
   - If `date < maturityDate`: **Blocked**, displaying the exact maturity date and days remaining.
   - If `date >= maturityDate`: Allows full maturity redemption (`Principal + Total FD Interest`), updating the FD status to `MATURED`/`CLOSED` and closing the account cleanly.
6. **Atomic Fund Transfers — No Partial Records (`transferMoney`, line 2091):**
   All checks (both accounts exist, both are `ACTIVE`, distinct accounts, neither is an FD, amount > 0, sufficient balance, minimum balance preserved, and space for 2 transaction records) run **before** any modification:
   ```c
   Account origSrc = *src;
   Account origDst = *dst;
   src->balance = outTxn.balanceAfter;
   dst->balance = inTxn.balanceAfter;

   if (!saveAccounts()) {
       *src = origSrc;
       *dst = origDst;
       return; /* Zero changes persisted */
   }
   if (!appendTransferTransactionPair(&outTxn, &inTxn)) {
       *src = origSrc;
       *dst = origDst;
       saveAccounts(); /* Roll back accounts.txt too */
       return;
   }
   ```
   Both the debit (`TXN_TRANSFER_OUT`) and credit (`TXN_TRANSFER_IN`) are written in a single `appendTransferTransactionPair()` call, guaranteeing that a failed transfer never leaves one account debited without crediting the other.

---

## Step 8: Text File Persistence Layer (Lines 816–1188)

### 8.1 Pipe-Delimited (`|`) File Schemas

Every file starts with a `#` header comment (skipped on load) and uses `|` separators:

| File | Mode | Update Strategy | Record Format |
| :--- | :---: | :--- | :--- |
| `customers.txt` | `"r"` / `"w"` | Atomic `.tmp` + `remove()` + `rename()` | `CustomerID\|Name\|NIC\|Phone\|Address\|CustomerType\|RegisteredDate` |
| `accounts.txt` | `"r"` / `"w"` | Atomic `.tmp` + `remove()` + `rename()` | `AccountNumber\|CustomerID\|AccountType\|Balance\|MinBalance\|MaxDailyWithdrawal\|InterestRate\|DailyWithdrawn\|LastWithdrawalDate\|OpenDate\|Status\|CloseDate` |
| `fixed_deposits.txt` | `"r"` / `"w"` | Atomic `.tmp` + `remove()` + `rename()` | `FDID\|AccountNumber\|CustomerID\|Principal\|InterestRate\|TermMonths\|StartDate\|MaturityDate\|MaturityAmount\|Status` |
| `transactions.txt` | `"r"` / `"a"` | **Append-only** (never overwritten) | `TransactionID\|AccountNumber\|RelatedAccount\|Type\|Amount\|BalanceBefore\|BalanceAfter\|Date\|Time\|Remarks` |

### 8.2 State Files vs. Append-Only Transaction Ledger

1. **State Files (`customers.txt`, `accounts.txt`, `fixed_deposits.txt`):**
   Account balances and statuses update after deposits, withdrawals, transfers, interest credits, and closures. Writing first to `*.tmp`, verifying `!ferror(fp)`, closing, removing the target file (required on Windows/MinGW before `rename()`), and renaming guarantees that a mid-write failure never truncates existing account balances.
2. **Append-Only Ledger (`transactions.txt`):**
   Every financial event is appended via `fopen(FILE_TRANSACTIONS, "a")` in `appendTransactionRecord()` or `appendTransferTransactionPair()`. When exiting through Option 10, `saveAllStateData()` deliberately **never** rewrites `transactions.txt`, preserving the complete immutable audit trail.

---

## Step 9: Account Lifecycle & The 10 Menu Operations (Lines 1344–2866)

### Account State Machine

```mermaid
stateDiagram-v2
    [*] --> ACTIVE: Create Account (Initial Deposit >= Min Balance)
    ACTIVE --> ACTIVE: Deposit / Withdraw / Transfer / Credit Interest
    ACTIVE --> CLOSED: Close Account (Savings/Current) or FD Maturity Redemption
    CLOSED --> [*]
```

### Menu-by-Menu Walkthrough

1. **`1. Create Account` (`createAccountMenu`, line 1764):**
   Opens the **Account & Customer Management** sub-menu:
   - `1. Register New Customer` (`registerCustomerInteractive`, line 1350) — auto-generated or custom unique ID, NIC, phone, address, and customer type (`Premium`, `Regular`, `Senior Citizen`).
   - `2. Open New Account` (`createAccountForCustomer`, line 1415) — displays the account configuration table, links an existing or newly registered customer, enforces unique account numbers and minimum opening deposits, creates `fixed_deposits.txt` records (with computed maturity date & maturity amount) for Fixed Deposits, logs `OPENING_DEPOSIT`, and prints a receipt.
   - `3. Close an Existing Account` (`closeAccount`, line 1616) — enforces FD maturity before closure, disburses final payout, records `ACCOUNT_CLOSURE`, sets status to `CLOSED`, and prints a closure receipt.
   - `4. View All Registered Customers` (`listAllCustomers`, line 1746).
2. **`2. Deposit Money` (`depositMoney`, line 1784):**
   Validates active non-FD account and `amount > 0`, updates balance, saves `accounts.txt`, appends `DEPOSIT` to `transactions.txt`, and prints a formatted **Bank Transaction Receipt**.
3. **`3. Withdraw Money` (`withdrawMoney`, line 1890):**
   Enforces FD maturity lock (offering full maturity redemption on or after maturity date), available balance, minimum balance, and cumulative same-day withdrawal limits for Savings/Current accounts; saves state, appends `WITHDRAWAL`, and prints a receipt.
4. **`4. Transfer Money` (`transferMoney`, line 2091):**
   Validates both accounts and source minimum balance, atomically updates both accounts with snapshot rollback on any I/O error, appends paired `TRANSFER_OUT` / `TRANSFER_IN` records, and prints a **Fund Transfer Receipt**.
5. **`5. Check Balance` (`checkBalance`, line 2261):**
   Displays full account details including live balance, minimum balance, today's used/remaining daily withdrawal limit, withdrawable-now amount, effective annual interest rate, estimated yearly interest, and Fixed Deposit maturity details (when applicable).
6. **`6. Search Account` (`searchAccountMenu`, line 2290):**
   Provides search by Account Number, Customer ID, partial Customer Name (case-insensitive), Account Type filter, full account listing, and direct shortcut to Account Closure.
7. **`7. View Transaction History` (`viewTransactionHistory`, line 2421):**
   Supports viewing history for a specific account (with total credits, total debits, and current balance summary), the entire bank ledger, or all transactions on a given date (`YYYY-MM-DD`).
8. **`8. Calculate Interest` (`calculateInterestMenu`, line 2500):**
   Calculates annual simple interest showing **Base Rate + Senior Citizen Bonus = Effective Rate**:
   $$\text{Annual Interest} = \text{Balance} \times \frac{\text{Base Rate} + \text{Senior Bonus}}{100}$$
   $$\text{FD Maturity Amount} = \text{Principal} + \left(\text{Principal} \times \frac{\text{Effective Rate}}{100} \times \frac{\text{Term Months}}{12}\right)$$
   Supports single-account calculation (with optional immediate interest crediting to Savings/Current accounts), all-accounts preview table, and batch annual interest crediting.
9. **`9. View Bank Statistics` (`viewBankStatistics`, line 2714):**
   Displays customer counts by type, accounts by type (active, closed, total, active balance, estimated annual interest), total bank balance, total deposits (cash + openings), total withdrawals, transfer volume, interest credited, total transactions, and Fixed Deposit portfolio metrics.
10. **`10. Exit` (`main`, line 2900):**
    Calls `saveAllStateData()` to persist `customers.txt`, `accounts.txt`, and `fixed_deposits.txt` while leaving append-only `transactions.txt` untouched.

---

## Step 10: Program Entry Point (`main`, Lines 2871–2918)

```c
int main(void) {
    loadAllData();
    printf("Restored Data -> Customers: %d | Accounts: %d | Fixed Deposits: %d | Transactions: %d\n",
           customerCount, accountCount, fdCount, transactionCount);
    ...
    do {
        displayMainMenu();
        choice = readIntInRange("\nEnter your choice (1-10): ", 1, 10);
        if (choice == -1) {
            saveAllStateData();
            break;
        }
        switch (choice) { /* Dispatch 1..10 */ }
    } while (choice != 10);
    return 0;
}
```

- Every mutating operation persists immediately **and** Option 10 saves again at exit, protecting data against crashes and ensuring clean shutdown persistence.
- Handling `choice == -1` ensures clean exit if input reaches `EOF` (e.g., automated test scripts).

---

## Step 11: Compiling, Running, and End-to-End Testing

### 11.1 Compile with Strict Warnings (Windows PowerShell + MinGW GCC)

```powershell
cd "08-bank-management"
gcc -Wall -Wextra -Werror -std=c11 -O2 bank_management.c -o bank_management.exe
```

Expected result: **0 warnings, 0 errors**.

### 11.2 Run the Application

```powershell
.\bank_management.exe
```

### 11.3 Recommended End-to-End Test Walkthrough

Run through the following steps to test every banking rule, transfer rollback safeguard, and persistence check:

1. **Customer Registration & Account Creation (Option 1 → 1 & 2):**
   - Register 3 customers: `C001` (`Regular`), `C002` (`Premium`), and `C003` (`Senior Citizen`). Attempt a duplicate ID (`C001`) to demonstrate validation.
   - Open `ACC1001` (Savings for `C001`, Rs. 25,000, 4%), `ACC1002` (Current for `C002`, Rs. 80,000, 1%), `ACC1003` (Savings for `C003`, Rs. 60,000, **5%** with Senior Citizen bonus), and `ACC1004` (Fixed Deposit for `C003`, Rs. 100,000, 12 months, **9%**). Demonstrate rejecting an opening deposit below minimum balance (e.g., Rs. 500 on Savings) and a duplicate account number.
2. **Deposit Money & Receipt (Option 2):**
   - Attempt invalid deposits (`0` or `-500`), then deposit `Rs. 15,000` into `ACC1001` (`25,000 → 40,000`) and capture the **Bank Transaction Receipt**.
3. **Withdrawal & Business Rule Validation (Option 3):**
   - Withdraw `Rs. 10,000` from `ACC1001` (`40,000 → 30,000`).
   - Attempt withdrawing `Rs. 29,500` from `ACC1001` → capture the **Minimum Balance (`Rs. 1,000`)** rejection.
   - Attempt withdrawing `Rs. 55,000` from `ACC1003` → capture the **Daily Limit (`Rs. 50,000`)** rejection.
   - Attempt withdrawing from Fixed Deposit `ACC1004` before its maturity date → capture the **FD Pre-Maturity Lock** rejection.
4. **Atomic Fund Transfer & Receipt (Option 4):**
   - Attempt transferring `Rs. 78,000` from `ACC1002` (violating Current minimum balance of `Rs. 5,000`) → verify clean rejection with zero account modifications.
   - Transfer `Rs. 20,000` from `ACC1002` (`80,000 → 60,000`) to `ACC1001` (`30,000 → 50,000`) and capture the **Fund Transfer Receipt**.
5. **Interest Calculation & Senior Citizen Bonus (Option 8):**
   - Run Option 8 → 1 on `ACC1003` showing `4.00% base + 1.00% Senior Bonus = 5.00%`, credit the interest, then run Option 8 → 2 to display the bank-wide interest preview table.
6. **Transaction History & Bank Statistics (Options 7 & 9):**
   - Display `ACC1001`'s transaction ledger (Option 7 → 1) and the full **Bank Management Statistics** report (Option 9).
7. **Data Restoration After Restart (Option 10 → Restart):**
   - Exit via Option 10, relaunch `.\bank_management.exe`, capture the startup banner (`Restored Data -> Customers: 3 | Accounts: 4 | Fixed Deposits: 1 | Transactions: 10`), and check `ACC1001` balance (Option 5) to confirm exact persistence.

---

## Step 12: Architecture & Design Q&A

| Design Question | Direct Answer from `bank_management.c` |
| :--- | :--- |
| **Why separate `accounts.txt` and `fixed_deposits.txt`?** | Every bank account shares core fields (number, owner, balance, status) in `accounts.txt`, while Fixed Deposits carry term-specific attributes (`fdId`, `principalAmount`, `termMonths`, `maturityDate`, `maturityAmount`) linked via `accountNumber` in `fixed_deposits.txt`—avoiding wasted fields on Savings/Current accounts. |
| **How do you guarantee a failed transfer is never partially recorded?** | `transferMoney()` validates both accounts, active status, amount, minimum balance, and log capacity upfront before touching memory. It then snapshots `origSrc` and `origDst`, atomically writes `accounts.txt` via `.tmp` + `rename()`, and appends both `TRANSFER_OUT` and `TRANSFER_IN` in one call (`appendTransferTransactionPair()`). If either file write fails, both accounts are rolled back to their snapshots. |
| **How is the daily withdrawal limit enforced accurately across program restarts?** | `getDailyWithdrawnAmount()` scans `transactions[]` (restored from `transactions.txt` on startup) and sums all `TXN_WITHDRAWAL` amounts for that account matching the exact transaction date `YYYY-MM-DD`, preventing a user from bypassing the daily limit by closing and reopening the program. |
| **How is the Senior Citizen +1% interest bonus applied without duplicating formulas?** | `getEffectiveInterestRate(accType, custType)` adds `getAccountBaseInterestRate(accType)` and `getCustomerInterestBonus(custType)` (`1.0%` for `CUST_SENIOR_CITIZEN`, `0.0%` otherwise) in one centralized place used by account creation, Fixed Deposit maturity calculation, and Option 8 interest computation. |
| **How does the system block Fixed Deposit withdrawal before maturity?** | `withdrawMoney()` and `closeAccount()` compare the transaction/closure date against `fd->maturityDate` using `compareDates()` (ISO `YYYY-MM-DD` lexicographic comparison). Any date earlier than `maturityDate` is rejected with the exact remaining days computed by `daysBetweenDates()`. |
| **Why use `"a"` for `transactions.txt` but `.tmp` + `rename()` for `accounts.txt`?** | `transactions.txt` is an append-only audit log—opening it with `"w"` would erase historical transactions. `accounts.txt` stores mutable current balances, so rewriting via `accounts.tmp` + `remove()` + `rename()` updates balances safely without corrupting the file on write errors. |
| **Why use `MONEY_EPS` (`1e-6`) in financial comparisons?** | Binary `double` arithmetic can introduce tiny representation errors (e.g., `999.9999999999999` instead of `1000.0`). Adding `MONEY_EPS` tolerance prevents valid exact-boundary withdrawals (leaving exactly the Rs. 1,000 minimum balance) from being falsely rejected. |
| **What happens on the very first run when none of the `.txt` files exist?** | Every `load*()` function checks `if (fp == NULL) return;`, leaving counts at `0` without errors; files and `#` headers are created automatically as records are added. |
