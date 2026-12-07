# Paper 06 – Bank Account and Transaction Management System

> Part of the [C-Lab Monorepo](../README.md) · **Source:** [bank_management.c](./bank_management.c) (2,918 lines) · **Walkthrough:** [TUTORIAL.md](./TUTORIAL.md)

A menu-driven C11 console application for managing bank customers, Savings/Current/Fixed Deposit accounts, deposits, daily-limit-checked withdrawals, atomic inter-account fund transfers, interest calculations with Senior Citizen bonuses, bank-wide analytics, and ledger-safe text persistence.

---

## System Configuration

### Account Types, Minimum Balances, Withdrawal Limits & Interest Rates

| Account Type | Minimum Balance (Rs.) | Max Daily Withdrawal (Rs.) | Base Annual Interest |
| :--- | :---: | :---: | :---: |
| Savings | 1,000.00 | 50,000.00 | 4.0% |
| Current | 5,000.00 | 100,000.00 | 1.0% |
| Fixed Deposit | 10,000.00 | Blocked before maturity | 8.0% |

### Customer Types & Interest Bonus

| Customer Type | Interest Rate Bonus |
| :--- | :---: |
| Premium | +0.0% |
| Regular | +0.0% |
| Senior Citizen | **+1.0% annual interest** (e.g., 5% Savings, 2% Current, 9% FD) |

---

## Main Menu & Operations

```text
BANK MANAGEMENT SYSTEM
======================

1. Create Account
2. Deposit Money
3. Withdraw Money
4. Transfer Money
5. Check Balance
6. Search Account
7. View Transaction History
8. Calculate Interest
9. View Bank Statistics
10. Exit
```

- **Create Account:** Supports registering a new customer or selecting an existing customer, opening Savings, Current, or Fixed Deposit accounts (with term-in-months and maturity date tracking), and also supports closing accounts cleanly.
- **Deposit Money:** Validates positive deposit amounts, updates balance, prints a formatted transaction receipt, and appends to `transactions.txt`.
- **Withdraw Money:** Enforces minimum balance retention, daily cumulative withdrawal limits, and Fixed Deposit maturity locks before debiting and issuing a receipt.
- **Transfer Money:** Performs **atomic fund transfers** between two active accounts—validating source/destination status, minimum balance, daily limit, and FD lock, updating both accounts together, logging paired `TRANSFER_OUT` / `TRANSFER_IN` entries, and rolling back on any persistence failure.
- **Check Balance / Search Account:** Displays real-time balance, minimum balance, remaining daily withdrawal quota, FD maturity details, and supports lookup by Account Number, Customer ID, or Customer Name.
- **View Transaction History:** Displays per-account or bank-wide ledger entries from `transactions.txt`.
- **Calculate Interest:** Computes projected annual interest (including the Senior Citizen +1% bonus) and Fixed Deposit maturity value, with an option to post/credit interest.
- **View Bank Statistics:** Reports total deposits, total withdrawals, total bank holdings, account counts by type, active/closed accounts, and total transaction counts.

---

## Business Rules

- **Unique Account & Customer IDs:** Enforced via auto-incremented sequence counters synchronized on startup.
- **Positive Amounts Only:** Deposits, withdrawals, and transfers must be strictly greater than `0`.
- **Minimum Balance Enforcement:** Withdrawals and outgoing transfers cannot bring an account below its required minimum balance (`1,000` / `5,000` / `10,000`).
- **Daily Withdrawal Cap:** Cumulative daily debits (withdrawals + outgoing transfers) cannot exceed `Rs. 50,000` (Savings) or `Rs. 100,000` (Current).
- **Fixed Deposit Maturity Lock:** Fixed Deposit funds cannot be withdrawn or transferred prior to `MaturityDate`.
- **Atomic Transfers:** Neither account is partially modified or logged if any validation or file write fails.

---

## Data Models

- **Enums:** `AccountType`, `CustomerType`, `AccountStatus`, `FDStatus`, `TransactionType`
- **Structs:** `Customer`, `Account`, `FixedDeposit`, `Transaction`

---

## Data Persistence & File Formats

| File | Update Strategy | Record Schema |
| :--- | :--- | :--- |
| `customers.txt` | Atomic rewrite (`.tmp` → `rename`) | `CustomerID\|Name\|NIC\|Phone\|Address\|CustomerType\|RegisteredDate` |
| `accounts.txt` | Atomic rewrite (`.tmp` → `rename`) | `AccountNumber\|CustomerID\|AccountType\|Balance\|MinBalance\|MaxDailyWithdrawal\|InterestRate\|DailyWithdrawn\|LastWithdrawalDate\|OpenDate\|Status\|CloseDate` |
| `fixed_deposits.txt` | Atomic rewrite (`.tmp` → `rename`) | `FDID\|AccountNumber\|CustomerID\|Principal\|InterestRate\|TermMonths\|StartDate\|MaturityDate\|MaturityAmount\|Status` |
| `transactions.txt` | **Append-only** (`"a"` mode) | `TransactionID\|AccountNumber\|RelatedAccount\|Type\|Amount\|BalanceBefore\|BalanceAfter\|Date\|Time\|Remarks` |

---

## Build & Run

### Windows (PowerShell + MinGW GCC)

```powershell
cd Paper06_Bank_Management
gcc -Wall -Wextra -Wpedantic -std=c11 -o bank_management.exe bank_management.c
.\bank_management.exe
```

### Linux / macOS (GCC)

```bash
cd Paper06_Bank_Management
gcc -Wall -Wextra -Wpedantic -std=c11 -o bank_management bank_management.c
./bank_management
```

---

## Verification Checklist

1. Create Savings, Current, and Fixed Deposit accounts (including a Senior Citizen customer to verify the +1% rate bonus).
2. Perform a deposit and attempt withdrawals violating (a) minimum balance, (b) daily withdrawal cap, and (c) FD maturity lock.
3. Execute an inter-account transfer and confirm both balances and paired `TRANSFER_OUT`/`TRANSFER_IN` ledger rows update together.
4. Run interest calculation and bank statistics, then restart the program to verify exact balance and ledger restoration.

---

## Further Reading

- **[TUTORIAL.md](./TUTORIAL.md)** — Full line-by-line architecture guide, atomic transfer rollback walkthrough, and viva Q&A.
- **[Mock Exam Paper Collection](../c_programming_final_practical_examination_mock_paper_collection.md)** — Original Paper 06 specification and marking scheme.
