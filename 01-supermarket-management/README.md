# Supermarket Inventory and Billing System

> **Source:** [supermarket_management.c](./supermarket_management.c) (2,202 lines) · **Tutorial:** [TUTORIAL.md](./TUTORIAL.md) · **Monorepo Index:** [C-Lab](../README.md)

A standalone C11 console application for managing supermarket inventory across five product categories, multi-item shopping cart checkouts, customer tier discounts, itemized invoice generation, low-stock alerts, sales analytics, and text file persistence.

---

## Scenario

A growing neighborhood supermarket stocks hundreds of everyday items across five departments—Food, Beverages, Electronics, Clothing, and Household—and serves both walk-in shoppers and loyalty members (Employee, Gold, Silver, Regular). Managing stock levels on spreadsheets causes overselling, missed restocks, and billing errors at checkout. This application provides a fast, self-contained point-of-sale and inventory system that deducts stock in real time during checkout, flags low-stock products automatically, calculates member discounts accurately, and preserves every sales invoice for auditing and reporting.

---

## User Stories

- **As a Cashier**, I want to add multiple products to a customer's cart and apply their membership discount automatically, so that checkout is fast and itemized invoices are error-free.
- **As an Inventory Clerk**, I want to add, update, restock, and remove products while blocking negative quantities or prices, so that stock records always match what is on the shelves.
- **As a Store Manager**, I want low-stock products (`< 10` units) to be highlighted automatically and daily sales statistics (revenue, units sold, most popular product) calculated on demand, so that I can reorder popular items before they sell out.
- **As a Customer Service Representative**, I want to search past invoices by Sale ID and view customer purchase history, so that I can verify receipts and resolve billing inquiries quickly.

---

## System Configuration

### Product Categories & Capacities (365 Max Products)

| Product Category | Maximum Products |
| :--- | :---: |
| Food | 100 |
| Beverages | 75 |
| Electronics | 50 |
| Clothing | 60 |
| Household | 80 |

### Customer Types & Discounts

| Customer Type | Discount |
| :--- | :---: |
| Employee | 20% |
| Gold | 15% |
| Silver | 10% |
| Regular | 0% |

- **Low-Stock Alert Threshold:** `< 10` units (`LOW_STOCK_THRESHOLD = 10`)
- **Cart Capacity:** Up to `50` line items per purchase (`MAX_CART_ITEMS = 50`)

---

## Main Menu & Operations

```text
SUPERMARKET MANAGEMENT SYSTEM
=============================

1. Add Product
2. Update Product
3. Delete Product
4. Search Product
5. Restock Product
6. Make Purchase
7. Generate Invoice
8. View Inventory
9. View Sales Statistics
10. Exit
```

- **Add / Update / Delete Product:** Full inventory CRUD with unique product ID validation, per-category capacity limits, and non-negative price/quantity checks.
- **Search Product:** Supports searching by Product ID, name substring, or category.
- **Restock Product:** Adds incoming stock quantities to existing products and updates `products.txt` immediately.
- **Make Purchase:** Supports registered or walk-in customer checkout, multi-item shopping cart assembly, live stock verification, immediate inventory deduction, discount calculation, invoice printing, and append-only sales logging.
- **Generate Invoice:** Reprints any past invoice by Sale ID or displays customer purchase history from `sales.txt` and `sales_items.txt`.
- **View Inventory:** Lists all products (with `[LOW STOCK]` indicators for quantities `< 10`), filterable by category or low-stock status.
- **View Sales Statistics:** Computes total/daily revenue, total units sold, total discounts granted, most popular product (by units sold), category breakdown, and low-stock alert summary.

---

## Business Rules & Billing Formulas

- **Unique Product IDs:** Duplicate product IDs are rejected on creation.
- **Non-Negative Validation:** Unit prices and stock quantities cannot be negative; stock can never drop below `0`.
- **Immediate Inventory Deduction:** Completing a purchase deducts purchased quantities from `products[]` and saves `products.txt` while appending immutable records to `sales.txt` and `sales_items.txt`.
- **Invoice Calculation:**
  - `Line Total = Unit Price * Quantity`
  - `Subtotal = Sum(Line Totals)`
  - `Discount = Subtotal * (Customer Discount % / 100)`
  - `Final Payable = Subtotal - Discount`

---

## Data Models

- **Enums:** `ProductCategory`, `CustomerType`
- **Structs:** `Product`, `Customer`, `Sale`, `SaleItem`, `CartItem`, `ProductSalesAgg`

---

## Data Persistence & File Formats

All files use pipe-delimited (`|`) records with `#` header lines. Input validators reject `|` characters to prevent data corruption.

| File | Update Strategy | Record Schema |
| :--- | :--- | :--- |
| `products.txt` | Atomic rewrite (`.tmp` → `rename`) | `ProductID\|Name\|Category\|UnitPrice\|Quantity` |
| `customers.txt` | Atomic rewrite (`.tmp` → `rename`) | `CustomerID\|Name\|Phone\|CustomerType` |
| `sales.txt` | **Append-only** (`"a"` mode) | `SaleID\|SaleDate\|CustomerID\|CustomerName\|CustomerType\|ItemCount\|TotalUnits\|Subtotal\|DiscountRate\|DiscountAmount\|FinalAmount` |
| `sales_items.txt` | **Append-only** (`"a"` mode) | `SaleID\|ProductID\|ProductName\|Category\|UnitPrice\|Quantity\|LineTotal` |

Saving updated inventory never overwrites historical sales records.

---

## Build & Run

### Windows (PowerShell + MinGW GCC)

```powershell
cd 01-supermarket-management
gcc -Wall -Wextra -Wpedantic -std=c11 -o supermarket_management.exe supermarket_management.c
.\supermarket_management.exe
```

### Linux / macOS (GCC)

```bash
cd 01-supermarket-management
gcc -Wall -Wextra -Wpedantic -std=c11 -o supermarket_management supermarket_management.c
./supermarket_management
```

---

## Verification Checklist

1. Add products across categories and verify duplicate ID and negative price/quantity rejection.
2. Attempt to purchase more units than available in stock to verify insufficient-stock blocking.
3. Process a multi-item purchase for a discounted customer (Gold 15% or Employee 20%), inspect the generated invoice, and confirm inventory decreases immediately.
4. Drop a product's stock below 10 units to verify `[LOW STOCK]` highlighting in Inventory and Sales Statistics.
5. Restock the product, exit, restart, and confirm both inventory counts and historical invoices persist.

---

## Further Reading

- **[TUTORIAL.md](./TUTORIAL.md)** — Full step-by-step code walkthrough covering inventory CRUD, cart checkout, persistence, and architecture Q&A.
- **[PRACTICE_GUIDE.md](../PRACTICE_GUIDE.md)** — Shared C architecture patterns and file-handling reference across the monorepo.
