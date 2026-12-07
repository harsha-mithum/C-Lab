# Step-by-Step Tutorial: Building the Supermarket Inventory & Billing System in C

This tutorial walks step by step through [supermarket_management.c](./supermarket_management.c) — a standalone **Supermarket Inventory and Billing System** in C.

> **Scenario:** A mid-sized retail supermarket needs a reliable point-of-sale and inventory console application to track stock across five departments (Food, Beverages, Electronics, Clothing, Household), enforce low-stock alerts, process multi-item customer purchases with membership discounts, generate itemized receipts, and preserve full daily sales history across restarts.

By the end of this guide, you will understand how every module works, why each architectural choice was made, how to compile and test the system end to end, and how to extend or explain its design clearly.

---

## Architecture Overview

The program follows a clean, 12-section modular C architecture separating configuration, data models, input validation, business rules, persistence, reporting, and the main dispatch loop:

```mermaid
flowchart TD
    Startup["1. Startup: loadAllData()"] --> FilesIn["Reads products.txt, customers.txt,<br/>sales.txt, sales_items.txt"]
    FilesIn --> Memory["In-Memory Arrays of Structs<br/>products[], customers[], sales[], saleItems[]"]
    Memory --> Menu["Main Menu Loop (Options 1-10)"]
    Menu --> Ops["Core Operations<br/>CRUD / Search / Restock / Purchase / Invoice / Stats"]
    Ops --> Rules["Business Rule Guards<br/>Unique IDs, Category Caps, No Negative Stock,<br/>Low Stock &lt; 10 Alerts, Immediate Stock Deduction"]
    Rules --> StateSave["Atomic State Save (.tmp -> rename)<br/>products.txt, customers.txt"]
    Rules --> HistoryAppend["Append-Only Logs ('a' mode)<br/>sales.txt, sales_items.txt"]
    Menu -->|Option 10: Exit| ExitSave["saveAllStateData() & Exit<br/>(Never Overwrites Sales History)"]
```

### Section Map of `supermarket_management.c`

| Section | Lines | Purpose |
| :--- | :---: | :--- |
| 1. Constants & Configuration | 44–75 | Category capacities, customer discounts, thresholds, file names |
| 2. Enumerations & Structures | 77–151 | Domain models (`Product`, `Customer`, `Sale`, `SaleItem`, `CartItem`, `ProductSalesAgg`) |
| 3. Global State Arrays | 153–171 | In-memory record arrays, counters, and auto-ID sequence trackers |
| 4. Function Declarations | 173–251 | Forward prototypes for all helper, file, display, and menu functions |
| 5. Configuration & Conversion Helpers | 253–314 | Enum-to-string conversions, category capacities, discount lookups |
| 6. String & Date Utilities | 316–415 | Case-insensitive search, trimming, pipe-splitting, `YYYY-MM-DD` validation |
| 7. Safe Console Input Utilities | 417–689 | Buffer-safe line reading, optional/required numeric ranges, phone & Y/N prompts |
| 8. Lookup & Business Rule Helpers | 691–758 | ID lookups, category usage count, low-stock checks, auto-ID generation |
| 9. File Loading & Saving Functions | 760–1081 | Startup loading, atomic `.tmp` state rewrites, append-only sales logs |
| 10. Display & Helper Functions | 1083–1265 | Tables, interactive customer registration, formatted tax invoice, purchase history |
| 11. Core Menu Operations | 1267–2145 | All 10 menu features: CRUD, search, restock, billing, inventory, statistics |
| 12. Main Function | 2147–2202 | Entry point, startup data restoration, low-stock alert, main menu loop |

---

## Step 1: Headers, Constants, and System Rules (Lines 38–75)

Every domain configuration value is stored as a named `#define` constant at the top of the source file so there are **no magic numbers** scattered through the logic:

```c
#include <ctype.h>   /* isspace(), isdigit(), tolower() for validation & case-insensitive match */
#include <stdio.h>   /* FILE, fopen, fgets, fprintf, printf, remove, rename */
#include <stdlib.h>  /* strtol(), strtod(), atoi(), atof() */
#include <string.h>  /* strcmp, strcpy, strlen, strchr, memmove, memset */
#include <time.h>    /* time(), localtime() for default current date */
```

Key configuration constants:
- **Product Category Capacities (Total 365):**
  - `CAP_FOOD 100`
  - `CAP_BEVERAGES 75`
  - `CAP_ELECTRONICS 50`
  - `CAP_CLOTHING 60`
  - `CAP_HOUSEHOLD 80`
  - `MAX_PRODUCTS` is computed automatically as the sum of all five capacities (`365`).
- **Customer Discount Rates (%):** `DISCOUNT_GOLD 15.0`, `DISCOUNT_SILVER 10.0`, `DISCOUNT_REGULAR 0.0`, `DISCOUNT_EMPLOYEE 20.0`
- **Stock Policy:** `LOW_STOCK_THRESHOLD 10` (any product with `quantity < 10` triggers a low-stock indicator)
- **Data Files:** `products.txt`, `customers.txt`, `sales.txt`, `sales_items.txt`

> **Why this matters:** If business requirements change—such as raising the low-stock threshold from `10` to `15` or adjusting the Employee discount—you update a single `#define` constant and recompile.

---

## Step 2: Modeling Entities with `enum` and `struct` (Lines 77–151)

### 2.1 Enumerations (`typedef enum`)

Enumerations provide type-safe category and customer-tier indexing that maps directly to array slots (`0..4` and `0..3`) for fast statistics aggregation:

```c
typedef enum {
    CAT_FOOD = 0,
    CAT_BEVERAGES = 1,
    CAT_ELECTRONICS = 2,
    CAT_CLOTHING = 3,
    CAT_HOUSEHOLD = 4
} ProductCategory;

typedef enum {
    CUST_GOLD = 0,     /* 15% discount */
    CUST_SILVER = 1,   /* 10% discount */
    CUST_REGULAR = 2,  /*  0% discount */
    CUST_EMPLOYEE = 3  /* 20% discount */
} CustomerType;
```

### 2.2 Structures (`typedef struct`)

Six structures organize both persistent records and transient workflows:

1. **`Product`** — Stores `productId`, `name`, `category`, `unitPrice`, and current `quantity` (persisted in `products.txt`).
2. **`Customer`** — Stores `customerId`, `name`, `phone`, and `type` (persisted in `customers.txt`).
3. **`Sale`** — Invoice header storing `saleId`, `saleDate`, `customerId`, `customerName`, `customerType`, `itemCount`, `totalUnits`, `subtotal`, `discountRate`, `discountAmount`, and `finalAmount` (appended to `sales.txt`).
4. **`SaleItem`** — Individual line item linked by `saleId`, storing a point-in-time snapshot of `productId`, `productName`, `category`, `unitPrice`, `quantity`, and `lineTotal` (appended to `sales_items.txt`).
5. **`CartItem`** — Temporary shopping-cart entry used inside `makePurchase()` before checkout is finalized, storing `productIndex` alongside quantity and line total.
6. **`ProductSalesAgg`** — Reporting helper struct used inside `viewSalesStatistics()` to aggregate total units sold and gross sales per product in order to rank the **Most Popular Product**.

> **Design Insight (Historical Snapshots):** Notice that `SaleItem` stores `productName`, `category`, and `unitPrice` directly—not just `productId`. If a product's price is later updated or the product is deleted from `products.txt`, old invoices and sales reports still display the exact historical price and name from the day the sale occurred!

---

## Step 3: In-Memory State Arrays & Sequence Trackers (Lines 153–171)

```c
static Product products[MAX_PRODUCTS];
static int productCount = 0;

static Customer customers[MAX_CUSTOMERS];
static int customerCount = 0;

static Sale sales[MAX_SALES];
static int saleCount = 0;

static SaleItem saleItems[MAX_SALE_ITEMS];
static int saleItemCount = 0;

static int nextProductSeq = 1;
static int nextCustomerSeq = 1;
static int nextSaleSeq = 1;
```

- Every array has a companion `*Count` counter representing the number of active elements.
- `nextProductSeq`, `nextCustomerSeq`, and `nextSaleSeq` generate sequential IDs (`PRD001`, `C001`, `INV0001`). During startup loading, each loader parses numeric suffixes of existing IDs and advances these counters beyond the highest existing number so restarting the program never generates duplicate IDs.

---

## Step 4: Conversion, String & Date Utilities (Lines 253–415)

### 4.1 Enum Converters (Lines 253–314)
Text files store human-readable labels (`Food`, `Beverages`, `Gold`, `Employee`), while the program operates on enums internally. Bidirectional helpers (`categoryToStr` / `strToCategory`, `customerTypeToStr` / `strToCustomerType`, `getCategoryCapacity`, `getCustomerDiscountRate`) keep file parsing safe—any unrecognized token causes `strTo*()` to return `0` and skip malformed lines.

### 4.2 String & Calendar Utilities (Lines 316–415)
- **`equalsIgnoreCase()` & `containsIgnoreCase()`:** Enable case-insensitive Product ID lookups (`prd001` matches `PRD001`) and partial product-name search (`rice` matches `Premium Basmati Rice 5kg`).
- **`splitPipeFields()`:** Splits pipe-delimited (`|`) lines in-place into field pointers, cleanly handling spaces in product and customer names without fragile `scanf` format strings.
- **`parseDate()` & `getCurrentDateStr()`:** Validates strict `YYYY-MM-DD` dates including leap years (`isLeapYear`, `daysInMonth`) and provides today's system date as a convenient press-Enter default during purchases and daily revenue reports.

---

## Step 5: Bulletproof Console Input Handling (Lines 417–689)

Classic `scanf()` calls break easily when a user types letters for a numeric prompt (causing infinite loops) or leaves trailing `\n` characters that skip the next string prompt. Section 7 solves this completely by reading **every** input line with `fgets()`:

- **`readLine()`:** Reads an entire line, strips `\r\n`, and drains any overflow characters from `stdin`.
- **`readIntInRange()` / `readDoubleInRange()`:** Parse via `strtol()` / `strtod()`, reject trailing non-numeric characters (`*endPtr != '\0'`), and emit clear messages when negative prices or quantities are rejected.
- **`readOptionalIntInRange()` / `readOptionalDoubleInRange()`:** Allow pressing **Enter** to keep an existing field unchanged during **Option 2 (Update Product)** while still strictly validating any newly typed value.
- **`readValidatedString()`:** Rejects `|` characters so user input can never corrupt the pipe-delimited text files, and enforces length and optional no-space rules (for IDs).
- **`readValidatedPhone()` & `readYesNo()`:** Validate 7–15 digit phone numbers and clean `Y`/`N` confirmations.

---

## Step 6: Business Rules & Validation Helpers (Lines 691–758)

All five core inventory and billing business rules are enforced systematically:

1. **Unique Product IDs (`findProductIndexById`):** Checked case-insensitively before accepting any custom or auto-generated Product ID.
2. **Per-Category Capacities (`countProductsInCategory` & `getCategoryCapacity`):** Checked both when adding a new product (`addProduct`) and when changing a product's category (`updateProduct`).
3. **No Negative Prices or Quantities:** Enforced in `addProduct` (`price >= 0.01`, `qty >= 0`), `updateProduct`, `restockProduct` (`addQty >= 1`), and `makePurchase` (`qty >= 1`).
4. **Stock Cannot Become Negative (Including Cart Accumulation):** Inside `makePurchase()`, before adding a product to the cart, the program computes:
   $$\text{Remaining Available} = \text{product.quantity} - \text{alreadyInCart}$$
   If the cashier adds the same product twice in a single checkout, quantities are merged and verified against `remainingAvailable`, guaranteeing stock can **never** drop below `0`.
5. **Low-Stock Indicator (`isLowStock` & `getStockStatusLabel`):** Any product with `quantity < 10` is labeled `LOW STOCK` (or `OUT OF STOCK` if `0`) in startup alerts, inventory views, search results, restock prompts, post-purchase warnings, and statistics reports.

---

## Step 7: Text File Persistence Layer (Lines 760–1081)

### 7.1 Pipe-Delimited (`|`) File Formats

Each file begins with a `#` header row (ignored on load) and uses `|` separators:

| File | Mode | Update Strategy | Record Format |
| :--- | :---: | :--- | :--- |
| `products.txt` | `"r"` / `"w"` | Atomic `.tmp` + `remove()` + `rename()` | `ProductID\|Name\|Category\|UnitPrice\|Quantity` |
| `customers.txt` | `"r"` / `"w"` | Atomic `.tmp` + `remove()` + `rename()` | `CustomerID\|Name\|Phone\|CustomerType` |
| `sales.txt` | `"r"` / `"a"` | **Append-only** (never overwritten!) | `SaleID\|SaleDate\|CustID\|CustName\|CustType\|ItemCount\|TotalUnits\|Subtotal\|DiscRate\|DiscAmt\|FinalAmt` |
| `sales_items.txt` | `"r"` / `"a"` | **Append-only** (never overwritten!) | `SaleID\|ProductID\|ProductName\|Category\|UnitPrice\|Quantity\|LineTotal` |

### 7.2 Separating Mutable State vs. Immutable History

1. **Mutable State Files (`products.txt`, `customers.txt`):**
   Inventory quantities change on restocks/purchases, and products can be updated or deleted. `saveProducts()` and `saveCustomers()` write the current array to `products.tmp` / `customers.tmp`, check `ferror(fp)`, close the stream, and call `replaceFileAtomically()` (`remove()` followed by `rename()`, which is required on Windows because `rename()` fails if the target already exists).
   - Deleting a product shifts the remaining structs in memory and rewrites `products.txt` via `products.tmp`, preserving all other products safely.
2. **Append-Only History Files (`sales.txt`, `sales_items.txt`):**
   Every completed purchase appends one header row to `sales.txt` and one row per cart item to `sales_items.txt` using `fopen(..., "a")`. Notice that `saveAllStateData()` **only** writes `products.txt` and `customers.txt`—it **never** opens `sales.txt` or `sales_items.txt` in `"w"` mode, guaranteeing past transactions are never overwritten when saving updated inventory.

---

## Step 8: Purchase Workflow & Billing Math (Lines 1597–1829)

```mermaid
flowchart LR
    Cust["1. Select Customer<br/>Existing / Register New / Walk-in"] --> Cart["2. Build Shopping Cart<br/>Check Stock & Merge Duplicates"]
    Cart --> Totals["3. Compute Totals<br/>Subtotal, Discount %, Final"]
    Totals --> Deduct["4. Immediate Stock Deduction<br/>products[i].quantity -= qty<br/>saveProducts()"]
    Deduct --> Log["5. Append History ('a')<br/>sales.txt + sales_items.txt"]
    Log --> Print["6. Print Tax Invoice<br/>+ Low-Stock Alerts (< 10)"]
```

For each completed purchase:

$$\text{Line Total}_i = \text{Unit Price}_i \times \text{Quantity}_i$$

$$\text{Subtotal} = \sum_{i=1}^{n} \text{Line Total}_i$$

$$\text{Discount Amount} = \text{Subtotal} \times \frac{\text{Discount Rate}}{100}$$

$$\text{Final Payable Amount} = \text{Subtotal} - \text{Discount Amount}$$

---

## Step 9: Menu-by-Menu Walkthrough (Lines 1267–2145)

1. **`1. Add Product` (`addProduct`, line 1271):**
   Displays live category usage (`Used / Capacity`), enforces category capacity, accepts a custom unique ID or auto-generates `PRDxxx`, validates positive price and non-negative quantity, saves `products.txt`, and warns if initial stock `< 10`.
2. **`2. Update Product` (`updateProduct`, line 1351):**
   Finds a product by ID, shows its current row, and lets the user update Name, Category (checking destination capacity), Unit Price, or Stock Quantity—or press Enter to keep any field unchanged. Saves immediately to `products.txt`.
3. **`3. Delete Product` (`deleteProduct`, line 1419):**
   Displays the matching product, asks for `Y/N` confirmation, removes it from the array, and rewrites `products.txt` via a temporary file while leaving historical invoices intact.
4. **`4. Search Product` (`searchProduct`, line 1462):**
   Offers 4 modes: exact Product ID lookup, case-insensitive partial Name search, Category filter, and Low-Stock Products (`< 10`).
5. **`5. Restock Product` (`restockProduct`, line 1543):**
   Lists any currently low-stock products at the top for quick reference, accepts a positive restock quantity (`> 0`), adds it to existing stock, and persists `products.txt`.
6. **`6. Make Purchase` (`makePurchase`, line 1597):**
   Supports existing registered customers, on-the-spot customer registration (saved to `customers.txt`), or walk-in Regular customers; builds a multi-item cart with real-time stock checks; deducts stock immediately; appends to `sales.txt` and `sales_items.txt`; prints the official invoice; and displays post-purchase low-stock alerts.
7. **`7. Generate Invoice` (`generateInvoiceMenu`, line 1831):**
   Sub-menu providing:
   - Print formatted tax invoice by Sale/Invoice ID (`INV0001`, etc.)
   - View all purchase history (`displayPurchaseHistory(NULL)`)
   - View customer-specific purchase history by Customer ID
   - Register new customer / list all registered customers
8. **`8. View Inventory` (`viewInventory`, line 1878):**
   Displays the 5-category capacity utilization table, full product table with `OK` / `LOW STOCK` / `OUT OF STOCK` badges, total units in stock, and total inventory valuation.
9. **`9. View Sales Statistics` (`viewSalesStatistics`, line 1935):**
   Prompts for a report date (defaulting to today) and displays:
   - **Total Daily Revenue** (subtotal, discounts, net revenue, invoice count, units sold)
   - **Cumulative All-Time Revenue** and **Total Units Sold**
   - **Most Popular Product** (plus Top 5 best-sellers ranked by units sold via `ProductSalesAgg`)
   - **Category-wise Sales Breakdown** (active items, units sold, gross sales)
   - **Customer-Type Breakdown** (Gold, Silver, Regular, Employee: customers, invoices, discounts, net revenue)
   - **Low-Stock Products Alert Table** (all items with stock `< 10`)
10. **`10. Exit` (`main`, line 2190):**
    Calls `saveAllStateData()` (`products.txt`, `customers.txt`) while leaving append-only `sales.txt` and `sales_items.txt` untouched, then exits cleanly.

---

## Step 10: Compiling, Running, and End-to-End Testing

### 10.1 Compile with Strict Warnings (Windows PowerShell + MinGW GCC)

```powershell
cd "01-supermarket-management"
gcc -Wall -Wextra -Werror -std=c11 -o supermarket_management.exe supermarket_management.c
```

Expected result: **0 warnings, 0 errors**.

### 10.2 Run the Application

```powershell
.\supermarket_management.exe
```

### 10.3 Recommended End-to-End Test Walkthrough

Run these interactions in sequence to verify every workflow and persistence guarantee:
1. **Product Registration & Validation (Option 1):** Add products across categories (`Food`, `Beverages`, `Electronics`, `Clothing`, `Household`). Attempt a negative price (`-100`), negative stock (`-5`), and duplicate Product ID (`PRD001`) to prove validation guards work.
2. **Restocking (Option 5):** Restock a low-stock item (e.g., `PRD005` from `5` to `20`) showing the low-stock prompt and updated stock status.
3. **Purchasing & Insufficient Stock Check (Option 6):** Register a Gold customer (`15%` discount), attempt to buy more units than available (`999`) to capture the insufficient-stock error, then complete a valid multi-item purchase showing the printed tax invoice and immediate low-stock alert.
4. **Invoice Lookup & Purchase History (Option 7):** Print a saved invoice (`INV0001`) and display the purchase history table.
5. **Inventory & Sales Statistics (Options 8 & 9):** Capture the Category Capacity Utilization table, complete inventory, Daily & All-Time Revenue, Most Popular Product, and Low-Stock Alert table.
6. **Persistence Proof (Option 10 → Restart):** Exit via Option 10, re-run `.\supermarket_management.exe`, and capture the startup restoration banner (`Restored Data -> Products: ... | Customers: ... | Sales: ... | Sale Items: ...`) alongside restored inventory and invoice history.

---

## Step 11: Architecture & Design Q&A

| Design Question | Direct Answer from `supermarket_management.c` |
| :--- | :--- |
| **Why separate `sales.txt` and `sales_items.txt`?** | One invoice (sale) can contain many products (a one-to-many relationship). Storing invoice headers in `sales.txt` and individual line items linked by `SaleID` in `sales_items.txt` normalizes the data and makes itemized invoice reprinting and product-level popularity rankings clean and accurate. |
| **Why use `"a"` for `sales.txt` / `sales_items.txt` but `.tmp` + `rename()` for `products.txt`?** | Sales records are historical logs—opening them with `"w"` would erase past sales! Opening with `"a"` preserves all history. Products change in place (price updates, stock changes, deletions), so `saveProducts()` writes `products.tmp`, verifies no write error, and atomically swaps it into `products.txt`. |
| **How do you prevent stock from becoming negative?** | `addProduct()` and `updateProduct()` enforce `quantity >= 0`, `restockProduct()` enforces `addQty >= 1`, and `makePurchase()` checks `qty <= (p->quantity - alreadyInCart)` before accepting any cart line so even repeated additions of the same item cannot oversell stock. |
| **How do you delete a product without deleting other records?** | `deleteProduct()` shifts all subsequent elements left in `products[]`, decrements `productCount`, and calls `saveProducts()`, which writes only the remaining products to `products.tmp` and replaces `products.txt`. |
| **What happens to old invoices if a product is later deleted?** | Because `SaleItem` stores `productId`, `productName`, `category`, and `unitPrice` at the moment of purchase, historical invoices (`Option 7`) and sales statistics (`Option 9`) remain 100% accurate even after the product is removed from active inventory. |
| **How is the Most Popular Product calculated?** | `viewSalesStatistics()` loops through all `saleItems[]`, aggregates `totalUnitsSold` and `totalRevenue` per `productId` into a `ProductSalesAgg` array, sorts descending by units sold (tie-breaking by revenue), and displays `#1` as the Most Popular Product. |
| **How do you prevent duplicate IDs after restarting the program?** | `loadProducts()`, `loadCustomers()`, and `loadSales()` parse the numeric suffix of every restored ID (`PRD001`, `C001`, `INV0001`) and advance `nextProductSeq`, `nextCustomerSeq`, and `nextSaleSeq` past the highest existing number. |
| **How do you handle invalid console input (e.g., typing letters for a price)?** | Every prompt reads a full line using `fgets()` via `readLine()` and parses numbers with `strtol()` / `strtod()`, rejecting empty strings, non-numeric characters (`*endPtr != '\0'`), and out-of-range/negative values without leaving junk in `stdin`. |
