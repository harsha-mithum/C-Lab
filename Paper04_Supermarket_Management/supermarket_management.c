/*
 * ============================================================================
 * Paper 04 - Supermarket Inventory and Billing System
 * C Programming Final Practical Examination
 * ============================================================================
 * Features:
 *   - 5 Product Categories with Maximum Product Capacities:
 *       Food        (Max 100 products)
 *       Beverages   (Max  75 products)
 *       Electronics (Max  50 products)
 *       Clothing    (Max  60 products)
 *       Household   (Max  80 products)
 *   - 4 Customer Types with Discount Rates:
 *       Gold     (15% discount)
 *       Silver   (10% discount)
 *       Regular  ( 0% discount)
 *       Employee (20% discount)
 *   - Functional Operations:
 *       1. Add Product           6. Make Purchase (multi-item cart + customer)
 *       2. Update Product        7. Generate Invoice & Purchase History
 *       3. Delete Product        8. View Inventory & Category Capacities
 *       4. Search Product        9. View Sales Statistics & Low-Stock Alerts
 *       5. Restock Product      10. Exit (Safe Persistence)
 *   - Business Rules:
 *       * Product IDs must be unique (case-insensitive check)
 *       * Negative prices and quantities are rejected
 *       * Stock can never become negative (validated including cart totals)
 *       * Low stock (< 10 units) is clearly indicated across views & alerts
 *       * Purchases immediately deduct inventory and persist to disk
 *   - Full Text File Persistence:
 *       products.txt    (state file, atomic temp-file rewrite)
 *       customers.txt   (state file, atomic temp-file rewrite)
 *       sales.txt       (append-only sales history using "a" mode)
 *       sales_items.txt (append-only invoice line items using "a" mode)
 * ============================================================================
 */

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

/* ============================================================================
 * 1. CONSTANTS & CONFIGURATION
 * ============================================================================ */

#define NUM_CATEGORIES 5
#define NUM_CUSTOMER_TYPES 4

#define CAP_FOOD 100
#define CAP_BEVERAGES 75
#define CAP_ELECTRONICS 50
#define CAP_CLOTHING 60
#define CAP_HOUSEHOLD 80

#define MAX_PRODUCTS (CAP_FOOD + CAP_BEVERAGES + CAP_ELECTRONICS + CAP_CLOTHING + CAP_HOUSEHOLD)
#define MAX_CUSTOMERS 1000
#define MAX_SALES 2000
#define MAX_SALE_ITEMS 10000
#define MAX_CART_ITEMS 50

#define LOW_STOCK_THRESHOLD 10

#define DISCOUNT_GOLD 15.0
#define DISCOUNT_SILVER 10.0
#define DISCOUNT_REGULAR 0.0
#define DISCOUNT_EMPLOYEE 20.0

#define FILE_PRODUCTS "products.txt"
#define FILE_CUSTOMERS "customers.txt"
#define FILE_SALES "sales.txt"
#define FILE_SALES_ITEMS "sales_items.txt"

#define LINE_BUF_SIZE 1024

/* ============================================================================
 * 2. ENUMERATIONS & STRUCTURES
 * ============================================================================ */

typedef enum {
    CAT_FOOD = 0,
    CAT_BEVERAGES = 1,
    CAT_ELECTRONICS = 2,
    CAT_CLOTHING = 3,
    CAT_HOUSEHOLD = 4
} ProductCategory;

typedef enum {
    CUST_GOLD = 0,
    CUST_SILVER = 1,
    CUST_REGULAR = 2,
    CUST_EMPLOYEE = 3
} CustomerType;

typedef struct {
    char productId[20];
    char name[60];
    ProductCategory category;
    double unitPrice;
    int quantity;
} Product;

typedef struct {
    char customerId[20];
    char name[60];
    char phone[25];
    CustomerType type;
} Customer;

typedef struct {
    char saleId[20];
    char saleDate[12]; /* YYYY-MM-DD */
    char customerId[20];
    char customerName[60];
    CustomerType customerType;
    int itemCount;
    int totalUnits;
    double subtotal;
    double discountRate;
    double discountAmount;
    double finalAmount;
} Sale;

typedef struct {
    char saleId[20];
    char productId[20];
    char productName[60];
    ProductCategory category;
    double unitPrice;
    int quantity;
    double lineTotal;
} SaleItem;

typedef struct {
    int productIndex;
    char productId[20];
    char productName[60];
    ProductCategory category;
    double unitPrice;
    int quantity;
    double lineTotal;
} CartItem;

typedef struct {
    char productId[20];
    char productName[60];
    ProductCategory category;
    int totalUnitsSold;
    double totalRevenue;
} ProductSalesAgg;

/* ============================================================================
 * 3. GLOBAL STATE ARRAYS
 * ============================================================================ */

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

/* ============================================================================
 * 4. FUNCTION DECLARATIONS
 * ============================================================================ */

/* Configuration & Conversion Helpers */
const char *categoryToStr(ProductCategory cat);
int strToCategory(const char *str, ProductCategory *out);
int getCategoryCapacity(ProductCategory cat);

const char *customerTypeToStr(CustomerType type);
int strToCustomerType(const char *str, CustomerType *out);
double getCustomerDiscountRate(CustomerType type);

/* String & Date Utilities */
int equalsIgnoreCase(const char *a, const char *b);
int containsIgnoreCase(const char *haystack, const char *needle);
void trimString(char *str);
int splitPipeFields(char *line, char *fields[], int maxFields);
int isLeapYear(int year);
int daysInMonth(int year, int month);
int parseDate(const char *str, int *y, int *m, int *d);
void getCurrentDateStr(char *buf, size_t size);

/* Safe Console Input Utilities */
int readLine(char *buf, size_t size);
int readIntInRange(const char *prompt, int minVal, int maxVal);
int readOptionalIntInRange(const char *prompt, int minVal, int maxVal, int *outVal);
double readDoubleInRange(const char *prompt, double minVal, double maxVal);
int readOptionalDoubleInRange(const char *prompt, double minVal, double maxVal, double *outVal);
void readValidatedString(const char *prompt, char *out, size_t size, int allowSpaces, int allowEmpty);
void readValidatedPhone(const char *prompt, char *out, size_t size);
void readValidDate(const char *prompt, char *dateOut, size_t size, int allowDefault, const char *defaultDate);
int readYesNo(const char *prompt);

/* Lookup & Business Rule Helpers */
int findProductIndexById(const char *productId);
int findCustomerIndexById(const char *customerId);
int findSaleIndexById(const char *saleId);
int countProductsInCategory(ProductCategory cat);
int isLowStock(int quantity);
const char *getStockStatusLabel(int quantity);
void generateNextProductId(char *out, size_t size);
void generateNextCustomerId(char *out, size_t size);
void generateNextSaleId(char *out, size_t size);
int registerCustomerInteractive(void);

/* File Handling Functions */
void loadProducts(void);
void loadCustomers(void);
void loadSales(void);
void loadSaleItems(void);
void loadAllData(void);

int saveProducts(void);
int saveCustomers(void);
void saveAllStateData(void);
int appendSaleRecord(const Sale *s);
int appendSaleItemRecord(const SaleItem *item);

/* Display Helpers */
void displayCategoryMenu(void);
void displayCustomerTypeMenu(void);
void printProductTableHeader(void);
void printProductRow(const Product *p);
void printCustomerList(void);
void printInvoiceBySaleIndex(int saleIdx);
void displayPurchaseHistory(const char *filterCustomerId);

/* Core Menu Operations */
void addProduct(void);
void updateProduct(void);
void deleteProduct(void);
void searchProduct(void);
void restockProduct(void);
void makePurchase(void);
void generateInvoiceMenu(void);
void viewInventory(void);
void viewSalesStatistics(void);
void displayMainMenu(void);

/* ============================================================================
 * 5. CONFIGURATION & CONVERSION HELPERS
 * ============================================================================ */

const char *categoryToStr(ProductCategory cat) {
    switch (cat) {
        case CAT_FOOD:        return "Food";
        case CAT_BEVERAGES:   return "Beverages";
        case CAT_ELECTRONICS: return "Electronics";
        case CAT_CLOTHING:    return "Clothing";
        case CAT_HOUSEHOLD:   return "Household";
        default:              return "Unknown";
    }
}

int strToCategory(const char *str, ProductCategory *out) {
    if (equalsIgnoreCase(str, "Food"))        { *out = CAT_FOOD;        return 1; }
    if (equalsIgnoreCase(str, "Beverages"))   { *out = CAT_BEVERAGES;   return 1; }
    if (equalsIgnoreCase(str, "Electronics")) { *out = CAT_ELECTRONICS; return 1; }
    if (equalsIgnoreCase(str, "Clothing"))    { *out = CAT_CLOTHING;    return 1; }
    if (equalsIgnoreCase(str, "Household"))   { *out = CAT_HOUSEHOLD;   return 1; }
    return 0;
}

int getCategoryCapacity(ProductCategory cat) {
    switch (cat) {
        case CAT_FOOD:        return CAP_FOOD;
        case CAT_BEVERAGES:   return CAP_BEVERAGES;
        case CAT_ELECTRONICS: return CAP_ELECTRONICS;
        case CAT_CLOTHING:    return CAP_CLOTHING;
        case CAT_HOUSEHOLD:   return CAP_HOUSEHOLD;
        default:              return 0;
    }
}

const char *customerTypeToStr(CustomerType type) {
    switch (type) {
        case CUST_GOLD:     return "Gold";
        case CUST_SILVER:   return "Silver";
        case CUST_REGULAR:  return "Regular";
        case CUST_EMPLOYEE: return "Employee";
        default:            return "Regular";
    }
}

int strToCustomerType(const char *str, CustomerType *out) {
    if (equalsIgnoreCase(str, "Gold"))     { *out = CUST_GOLD;     return 1; }
    if (equalsIgnoreCase(str, "Silver"))   { *out = CUST_SILVER;   return 1; }
    if (equalsIgnoreCase(str, "Regular"))  { *out = CUST_REGULAR;  return 1; }
    if (equalsIgnoreCase(str, "Employee")) { *out = CUST_EMPLOYEE; return 1; }
    return 0;
}

double getCustomerDiscountRate(CustomerType type) {
    switch (type) {
        case CUST_GOLD:     return DISCOUNT_GOLD;
        case CUST_SILVER:   return DISCOUNT_SILVER;
        case CUST_REGULAR:  return DISCOUNT_REGULAR;
        case CUST_EMPLOYEE: return DISCOUNT_EMPLOYEE;
        default:            return DISCOUNT_REGULAR;
    }
}

/* ============================================================================
 * 6. STRING & DATE UTILITIES
 * ============================================================================ */

int equalsIgnoreCase(const char *a, const char *b) {
    while (*a && *b) {
        if (tolower((unsigned char)*a) != tolower((unsigned char)*b)) {
            return 0;
        }
        a++;
        b++;
    }
    return *a == '\0' && *b == '\0';
}

int containsIgnoreCase(const char *haystack, const char *needle) {
    if (*needle == '\0') return 1;
    size_t nLen = strlen(needle);
    for (size_t i = 0; haystack[i] != '\0'; i++) {
        size_t j = 0;
        while (j < nLen && haystack[i + j] != '\0' &&
               tolower((unsigned char)haystack[i + j]) == tolower((unsigned char)needle[j])) {
            j++;
        }
        if (j == nLen) return 1;
    }
    return 0;
}

void trimString(char *str) {
    if (str == NULL) return;
    size_t len = strlen(str);
    while (len > 0 && isspace((unsigned char)str[len - 1])) {
        str[--len] = '\0';
    }
    char *start = str;
    while (*start && isspace((unsigned char)*start)) {
        start++;
    }
    if (start != str) {
        memmove(str, start, strlen(start) + 1);
    }
}

int splitPipeFields(char *line, char *fields[], int maxFields) {
    int count = 0;
    char *p = line;
    while (count < maxFields) {
        fields[count++] = p;
        char *sep = strchr(p, '|');
        if (sep == NULL) {
            break;
        }
        *sep = '\0';
        p = sep + 1;
    }
    return count;
}

int isLeapYear(int year) {
    return (year % 4 == 0 && year % 100 != 0) || (year % 400 == 0);
}

int daysInMonth(int year, int month) {
    static const int days[12] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    if (month < 1 || month > 12) return 0;
    if (month == 2 && isLeapYear(year)) return 29;
    return days[month - 1];
}

int parseDate(const char *str, int *y, int *m, int *d) {
    if (str == NULL || strlen(str) != 10) return 0;
    if (str[4] != '-' || str[7] != '-') return 0;
    for (int i = 0; i < 10; i++) {
        if (i == 4 || i == 7) continue;
        if (!isdigit((unsigned char)str[i])) return 0;
    }
    int year = atoi(str);
    int month = atoi(str + 5);
    int day = atoi(str + 8);
    if (year < 2000 || year > 2100) return 0;
    if (month < 1 || month > 12) return 0;
    if (day < 1 || day > daysInMonth(year, month)) return 0;

    if (y) *y = year;
    if (m) *m = month;
    if (d) *d = day;
    return 1;
}

void getCurrentDateStr(char *buf, size_t size) {
    time_t now = time(NULL);
    struct tm *tmNow = localtime(&now);
    if (tmNow != NULL) {
        snprintf(buf, size, "%04d-%02d-%02d",
                 tmNow->tm_year + 1900, tmNow->tm_mon + 1, tmNow->tm_mday);
    } else {
        snprintf(buf, size, "2026-12-07");
    }
}

/* ============================================================================
 * 7. SAFE CONSOLE INPUT UTILITIES
 * ============================================================================ */

int readLine(char *buf, size_t size) {
    if (fgets(buf, (int)size, stdin) == NULL) {
        buf[0] = '\0';
        return 0;
    }
    size_t len = strlen(buf);
    if (len > 0 && buf[len - 1] == '\n') {
        buf[len - 1] = '\0';
        if (len >= 2 && buf[len - 2] == '\r') {
            buf[len - 2] = '\0';
        }
    } else {
        /* Drain excess characters from stdin buffer */
        int ch;
        while ((ch = getchar()) != '\n' && ch != EOF) {
            /* discard */
        }
    }
    return 1;
}

int readIntInRange(const char *prompt, int minVal, int maxVal) {
    char buf[128];
    while (1) {
        printf("%s", prompt);
        if (!readLine(buf, sizeof(buf))) {
            return -1;
        }
        trimString(buf);
        if (buf[0] == '\0') {
            printf("[Error] Input cannot be empty. Enter an integer between %d and %d.\n",
                   minVal, maxVal);
            continue;
        }
        char *endPtr = NULL;
        long val = strtol(buf, &endPtr, 10);
        if (*endPtr != '\0') {
            printf("[Error] Invalid integer input. Please enter digits only.\n");
            continue;
        }
        if (val < minVal || val > maxVal) {
            if (val < 0 && minVal >= 0) {
                printf("[Error] Negative values are not accepted. Enter a value between %d and %d.\n",
                       minVal, maxVal);
            } else {
                printf("[Error] Value must be between %d and %d.\n", minVal, maxVal);
            }
            continue;
        }
        return (int)val;
    }
}

/* Returns 1 if user entered a valid value (stored in *outVal), 0 if user pressed Enter to skip */
int readOptionalIntInRange(const char *prompt, int minVal, int maxVal, int *outVal) {
    char buf[128];
    while (1) {
        printf("%s", prompt);
        if (!readLine(buf, sizeof(buf))) {
            return 0;
        }
        trimString(buf);
        if (buf[0] == '\0') {
            return 0;
        }
        char *endPtr = NULL;
        long val = strtol(buf, &endPtr, 10);
        if (*endPtr != '\0') {
            printf("[Error] Invalid integer input. Please enter digits only or press Enter to keep current.\n");
            continue;
        }
        if (val < minVal || val > maxVal) {
            if (val < 0 && minVal >= 0) {
                printf("[Error] Negative quantities are not accepted. Enter %d to %d.\n",
                       minVal, maxVal);
            } else {
                printf("[Error] Value must be between %d and %d.\n", minVal, maxVal);
            }
            continue;
        }
        *outVal = (int)val;
        return 1;
    }
}

double readDoubleInRange(const char *prompt, double minVal, double maxVal) {
    char buf[128];
    while (1) {
        printf("%s", prompt);
        if (!readLine(buf, sizeof(buf))) {
            return -1.0;
        }
        trimString(buf);
        if (buf[0] == '\0') {
            printf("[Error] Input cannot be empty. Enter a number between %.2f and %.2f.\n",
                   minVal, maxVal);
            continue;
        }
        char *endPtr = NULL;
        double val = strtod(buf, &endPtr);
        if (*endPtr != '\0') {
            printf("[Error] Invalid numeric input. Please enter a valid number.\n");
            continue;
        }
        if (val < minVal || val > maxVal) {
            if (val < 0.0 && minVal >= 0.0) {
                printf("[Error] Negative values are not accepted. Enter a value between %.2f and %.2f.\n",
                       minVal, maxVal);
            } else {
                printf("[Error] Value must be between %.2f and %.2f.\n", minVal, maxVal);
            }
            continue;
        }
        return val;
    }
}

/* Returns 1 if user entered a valid value (stored in *outVal), 0 if user pressed Enter to skip */
int readOptionalDoubleInRange(const char *prompt, double minVal, double maxVal, double *outVal) {
    char buf[128];
    while (1) {
        printf("%s", prompt);
        if (!readLine(buf, sizeof(buf))) {
            return 0;
        }
        trimString(buf);
        if (buf[0] == '\0') {
            return 0;
        }
        char *endPtr = NULL;
        double val = strtod(buf, &endPtr);
        if (*endPtr != '\0') {
            printf("[Error] Invalid numeric input. Enter a valid number or press Enter to keep current.\n");
            continue;
        }
        if (val < minVal || val > maxVal) {
            if (val < 0.0 && minVal >= 0.0) {
                printf("[Error] Negative prices are not accepted. Enter %.2f to %.2f.\n",
                       minVal, maxVal);
            } else {
                printf("[Error] Value must be between %.2f and %.2f.\n", minVal, maxVal);
            }
            continue;
        }
        *outVal = val;
        return 1;
    }
}

void readValidatedString(const char *prompt, char *out, size_t size,
                         int allowSpaces, int allowEmpty) {
    char buf[256];
    while (1) {
        printf("%s", prompt);
        if (!readLine(buf, sizeof(buf))) {
            out[0] = '\0';
            return;
        }
        trimString(buf);
        if (!allowEmpty && buf[0] == '\0') {
            printf("[Error] Input cannot be empty.\n");
            continue;
        }
        if (strchr(buf, '|') != NULL) {
            printf("[Error] The '|' character is reserved for file storage and cannot be used.\n");
            continue;
        }
        if (!allowSpaces) {
            int hasSpace = 0;
            for (size_t i = 0; buf[i] != '\0'; i++) {
                if (isspace((unsigned char)buf[i])) {
                    hasSpace = 1;
                    break;
                }
            }
            if (hasSpace) {
                printf("[Error] Spaces are not allowed in this field.\n");
                continue;
            }
        }
        if (strlen(buf) >= size) {
            printf("[Error] Input too long (maximum %zu characters).\n", size - 1);
            continue;
        }
        strcpy(out, buf);
        return;
    }
}

void readValidatedPhone(const char *prompt, char *out, size_t size) {
    char buf[64];
    while (1) {
        printf("%s", prompt);
        if (!readLine(buf, sizeof(buf))) {
            out[0] = '\0';
            return;
        }
        trimString(buf);
        if (strlen(buf) >= size) {
            printf("[Error] Phone number too long.\n");
            continue;
        }
        int digitCount = 0;
        int valid = 1;
        for (size_t i = 0; buf[i] != '\0'; i++) {
            if (isdigit((unsigned char)buf[i])) {
                digitCount++;
            } else if (buf[i] == '+' && i == 0) {
                continue;
            } else if (buf[i] == '-' || buf[i] == ' ') {
                continue;
            } else {
                valid = 0;
                break;
            }
        }
        if (!valid || digitCount < 7 || digitCount > 15) {
            printf("[Error] Invalid phone number. Enter 7-15 digits (e.g., 0771234567).\n");
            continue;
        }
        strcpy(out, buf);
        return;
    }
}

void readValidDate(const char *prompt, char *dateOut, size_t size,
                   int allowDefault, const char *defaultDate) {
    char buf[64];
    while (1) {
        printf("%s", prompt);
        if (!readLine(buf, sizeof(buf))) {
            if (allowDefault && defaultDate != NULL) {
                snprintf(dateOut, size, "%s", defaultDate);
            } else {
                dateOut[0] = '\0';
            }
            return;
        }
        trimString(buf);
        if (buf[0] == '\0' && allowDefault && defaultDate != NULL) {
            snprintf(dateOut, size, "%s", defaultDate);
            return;
        }
        if (!parseDate(buf, NULL, NULL, NULL)) {
            printf("[Error] Invalid date. Use YYYY-MM-DD format (e.g., 2026-12-07).\n");
            continue;
        }
        snprintf(dateOut, size, "%s", buf);
        return;
    }
}

int readYesNo(const char *prompt) {
    char buf[32];
    while (1) {
        printf("%s", prompt);
        if (!readLine(buf, sizeof(buf))) {
            return 0;
        }
        trimString(buf);
        if (equalsIgnoreCase(buf, "Y") || equalsIgnoreCase(buf, "YES")) {
            return 1;
        }
        if (equalsIgnoreCase(buf, "N") || equalsIgnoreCase(buf, "NO")) {
            return 0;
        }
        printf("[Error] Please enter Y (Yes) or N (No).\n");
    }
}

/* ============================================================================
 * 8. LOOKUP & BUSINESS RULE HELPERS
 * ============================================================================ */

int findProductIndexById(const char *productId) {
    for (int i = 0; i < productCount; i++) {
        if (equalsIgnoreCase(products[i].productId, productId)) {
            return i;
        }
    }
    return -1;
}

int findCustomerIndexById(const char *customerId) {
    for (int i = 0; i < customerCount; i++) {
        if (equalsIgnoreCase(customers[i].customerId, customerId)) {
            return i;
        }
    }
    return -1;
}

int findSaleIndexById(const char *saleId) {
    for (int i = 0; i < saleCount; i++) {
        if (equalsIgnoreCase(sales[i].saleId, saleId)) {
            return i;
        }
    }
    return -1;
}

int countProductsInCategory(ProductCategory cat) {
    int count = 0;
    for (int i = 0; i < productCount; i++) {
        if (products[i].category == cat) {
            count++;
        }
    }
    return count;
}

int isLowStock(int quantity) {
    return quantity < LOW_STOCK_THRESHOLD;
}

const char *getStockStatusLabel(int quantity) {
    if (quantity == 0) return "OUT OF STOCK";
    if (quantity < LOW_STOCK_THRESHOLD) return "LOW STOCK";
    return "OK";
}

void generateNextProductId(char *out, size_t size) {
    do {
        snprintf(out, size, "PRD%03d", nextProductSeq++);
    } while (findProductIndexById(out) != -1);
}

void generateNextCustomerId(char *out, size_t size) {
    do {
        snprintf(out, size, "C%03d", nextCustomerSeq++);
    } while (findCustomerIndexById(out) != -1);
}

void generateNextSaleId(char *out, size_t size) {
    do {
        snprintf(out, size, "INV%04d", nextSaleSeq++);
    } while (findSaleIndexById(out) != -1);
}

/* ============================================================================
 * 9. FILE LOADING & SAVING FUNCTIONS
 * ============================================================================ */

void loadProducts(void) {
    FILE *fp = fopen(FILE_PRODUCTS, "r");
    productCount = 0;
    nextProductSeq = 1;
    if (fp == NULL) {
        return; /* First run: file does not exist yet */
    }

    char line[LINE_BUF_SIZE];
    while (fgets(line, sizeof(line), fp) != NULL && productCount < MAX_PRODUCTS) {
        trimString(line);
        if (line[0] == '\0' || line[0] == '#') continue;

        char *fields[6];
        if (splitPipeFields(line, fields, 5) < 5) continue;

        ProductCategory cat;
        if (!strToCategory(fields[2], &cat)) continue;

        double price = atof(fields[3]);
        int qty = atoi(fields[4]);
        if (price <= 0.0 || qty < 0) continue;

        /* Prevent duplicate Product IDs and enforce category capacity */
        if (findProductIndexById(fields[0]) != -1) continue;
        if (countProductsInCategory(cat) >= getCategoryCapacity(cat)) continue;

        Product *p = &products[productCount];
        snprintf(p->productId, sizeof(p->productId), "%s", fields[0]);
        snprintf(p->name, sizeof(p->name), "%s", fields[1]);
        p->category = cat;
        p->unitPrice = price;
        p->quantity = qty;
        productCount++;

        if ((p->productId[0] == 'P' || p->productId[0] == 'p') &&
            (p->productId[1] == 'R' || p->productId[1] == 'r') &&
            (p->productId[2] == 'D' || p->productId[2] == 'd')) {
            int seq = atoi(p->productId + 3);
            if (seq >= nextProductSeq) {
                nextProductSeq = seq + 1;
            }
        }
    }
    fclose(fp);
}

void loadCustomers(void) {
    FILE *fp = fopen(FILE_CUSTOMERS, "r");
    customerCount = 0;
    nextCustomerSeq = 1;
    if (fp == NULL) {
        return;
    }

    char line[LINE_BUF_SIZE];
    while (fgets(line, sizeof(line), fp) != NULL && customerCount < MAX_CUSTOMERS) {
        trimString(line);
        if (line[0] == '\0' || line[0] == '#') continue;

        char *fields[5];
        if (splitPipeFields(line, fields, 4) < 4) continue;

        CustomerType cType;
        if (!strToCustomerType(fields[3], &cType)) continue;
        if (findCustomerIndexById(fields[0]) != -1) continue;

        Customer *c = &customers[customerCount];
        snprintf(c->customerId, sizeof(c->customerId), "%s", fields[0]);
        snprintf(c->name, sizeof(c->name), "%s", fields[1]);
        snprintf(c->phone, sizeof(c->phone), "%s", fields[2]);
        c->type = cType;
        customerCount++;

        if (c->customerId[0] == 'C' || c->customerId[0] == 'c') {
            int seq = atoi(c->customerId + 1);
            if (seq >= nextCustomerSeq) {
                nextCustomerSeq = seq + 1;
            }
        }
    }
    fclose(fp);
}

void loadSales(void) {
    FILE *fp = fopen(FILE_SALES, "r");
    saleCount = 0;
    nextSaleSeq = 1;
    if (fp == NULL) {
        return;
    }

    char line[LINE_BUF_SIZE];
    while (fgets(line, sizeof(line), fp) != NULL && saleCount < MAX_SALES) {
        trimString(line);
        if (line[0] == '\0' || line[0] == '#') continue;

        char *fields[12];
        if (splitPipeFields(line, fields, 11) < 11) continue;

        CustomerType cType;
        if (!strToCustomerType(fields[4], &cType)) {
            cType = CUST_REGULAR;
        }

        Sale *s = &sales[saleCount];
        snprintf(s->saleId, sizeof(s->saleId), "%s", fields[0]);
        snprintf(s->saleDate, sizeof(s->saleDate), "%s", fields[1]);
        snprintf(s->customerId, sizeof(s->customerId), "%s", fields[2]);
        snprintf(s->customerName, sizeof(s->customerName), "%s", fields[3]);
        s->customerType = cType;
        s->itemCount = atoi(fields[5]);
        s->totalUnits = atoi(fields[6]);
        s->subtotal = atof(fields[7]);
        s->discountRate = atof(fields[8]);
        s->discountAmount = atof(fields[9]);
        s->finalAmount = atof(fields[10]);
        saleCount++;

        if ((s->saleId[0] == 'I' || s->saleId[0] == 'i') &&
            (s->saleId[1] == 'N' || s->saleId[1] == 'n') &&
            (s->saleId[2] == 'V' || s->saleId[2] == 'v')) {
            int seq = atoi(s->saleId + 3);
            if (seq >= nextSaleSeq) {
                nextSaleSeq = seq + 1;
            }
        }
    }
    fclose(fp);
}

void loadSaleItems(void) {
    FILE *fp = fopen(FILE_SALES_ITEMS, "r");
    saleItemCount = 0;
    if (fp == NULL) {
        return;
    }

    char line[LINE_BUF_SIZE];
    while (fgets(line, sizeof(line), fp) != NULL && saleItemCount < MAX_SALE_ITEMS) {
        trimString(line);
        if (line[0] == '\0' || line[0] == '#') continue;

        char *fields[8];
        if (splitPipeFields(line, fields, 7) < 7) continue;

        ProductCategory cat;
        if (!strToCategory(fields[3], &cat)) {
            cat = CAT_FOOD;
        }

        SaleItem *item = &saleItems[saleItemCount];
        snprintf(item->saleId, sizeof(item->saleId), "%s", fields[0]);
        snprintf(item->productId, sizeof(item->productId), "%s", fields[1]);
        snprintf(item->productName, sizeof(item->productName), "%s", fields[2]);
        item->category = cat;
        item->unitPrice = atof(fields[4]);
        item->quantity = atoi(fields[5]);
        item->lineTotal = atof(fields[6]);
        saleItemCount++;
    }
    fclose(fp);
}

void loadAllData(void) {
    loadProducts();
    loadCustomers();
    loadSales();
    loadSaleItems();
}

/* Safe atomic rewrite using temporary file + remove/rename (Windows-safe) */
static int replaceFileAtomically(const char *tmpPath, const char *targetPath) {
    remove(targetPath);
    if (rename(tmpPath, targetPath) != 0) {
        printf("[Error] Failed to update %s from temporary file.\n", targetPath);
        return 0;
    }
    return 1;
}

int saveProducts(void) {
    const char *tmpFile = "products.tmp";
    FILE *fp = fopen(tmpFile, "w");
    if (fp == NULL) {
        printf("[Error] Unable to open %s for writing.\n", tmpFile);
        return 0;
    }

    fprintf(fp, "# ProductID|Name|Category|UnitPrice|Quantity\n");
    for (int i = 0; i < productCount; i++) {
        fprintf(fp, "%s|%s|%s|%.2f|%d\n",
                products[i].productId,
                products[i].name,
                categoryToStr(products[i].category),
                products[i].unitPrice,
                products[i].quantity);
    }

    int err = ferror(fp);
    fclose(fp);
    if (err) {
        remove(tmpFile);
        printf("[Error] Write error while saving products.\n");
        return 0;
    }
    return replaceFileAtomically(tmpFile, FILE_PRODUCTS);
}

int saveCustomers(void) {
    const char *tmpFile = "customers.tmp";
    FILE *fp = fopen(tmpFile, "w");
    if (fp == NULL) {
        printf("[Error] Unable to open %s for writing.\n", tmpFile);
        return 0;
    }

    fprintf(fp, "# CustomerID|Name|Phone|CustomerType\n");
    for (int i = 0; i < customerCount; i++) {
        fprintf(fp, "%s|%s|%s|%s\n",
                customers[i].customerId,
                customers[i].name,
                customers[i].phone,
                customerTypeToStr(customers[i].type));
    }

    int err = ferror(fp);
    fclose(fp);
    if (err) {
        remove(tmpFile);
        printf("[Error] Write error while saving customers.\n");
        return 0;
    }
    return replaceFileAtomically(tmpFile, FILE_CUSTOMERS);
}

/* Saves only mutable state files; NEVER overwrites historical sales files */
void saveAllStateData(void) {
    saveProducts();
    saveCustomers();
}

static int fileNeedsHeader(const char *path) {
    FILE *checkFp = fopen(path, "r");
    if (checkFp == NULL) {
        return 1;
    }
    fseek(checkFp, 0, SEEK_END);
    long sz = ftell(checkFp);
    fclose(checkFp);
    return (sz <= 0);
}

/* Append-only persistence for sales history using "a" mode */
int appendSaleRecord(const Sale *s) {
    int needHeader = fileNeedsHeader(FILE_SALES);
    FILE *fp = fopen(FILE_SALES, "a");
    if (fp == NULL) {
        printf("[Error] Unable to open %s for appending.\n", FILE_SALES);
        return 0;
    }

    if (needHeader) {
        fprintf(fp, "# SaleID|SaleDate|CustomerID|CustomerName|CustomerType|ItemCount|TotalUnits|Subtotal|DiscountRate|DiscountAmount|FinalAmount\n");
    }

    fprintf(fp, "%s|%s|%s|%s|%s|%d|%d|%.2f|%.2f|%.2f|%.2f\n",
            s->saleId,
            s->saleDate,
            s->customerId,
            s->customerName,
            customerTypeToStr(s->customerType),
            s->itemCount,
            s->totalUnits,
            s->subtotal,
            s->discountRate,
            s->discountAmount,
            s->finalAmount);

    int err = ferror(fp);
    fclose(fp);
    if (err) {
        printf("[Error] Write error while appending sale record.\n");
        return 0;
    }
    return 1;
}

/* Append-only persistence for invoice line items using "a" mode */
int appendSaleItemRecord(const SaleItem *item) {
    int needHeader = fileNeedsHeader(FILE_SALES_ITEMS);
    FILE *fp = fopen(FILE_SALES_ITEMS, "a");
    if (fp == NULL) {
        printf("[Error] Unable to open %s for appending.\n", FILE_SALES_ITEMS);
        return 0;
    }

    if (needHeader) {
        fprintf(fp, "# SaleID|ProductID|ProductName|Category|UnitPrice|Quantity|LineTotal\n");
    }

    fprintf(fp, "%s|%s|%s|%s|%.2f|%d|%.2f\n",
            item->saleId,
            item->productId,
            item->productName,
            categoryToStr(item->category),
            item->unitPrice,
            item->quantity,
            item->lineTotal);

    int err = ferror(fp);
    fclose(fp);
    if (err) {
        printf("[Error] Write error while appending sale item record.\n");
        return 0;
    }
    return 1;
}

/* ============================================================================
 * 10. DISPLAY & HELPER FUNCTIONS
 * ============================================================================ */

void displayCategoryMenu(void) {
    printf("Select Product Category:\n");
    for (int i = 0; i < NUM_CATEGORIES; i++) {
        ProductCategory cat = (ProductCategory)i;
        int used = countProductsInCategory(cat);
        int cap = getCategoryCapacity(cat);
        printf("  %d. %-12s (Used: %3d / %3d)\n", i + 1, categoryToStr(cat), used, cap);
    }
}

void displayCustomerTypeMenu(void) {
    printf("Select Customer Type:\n");
    printf("  1. Gold     (15%% discount)\n");
    printf("  2. Silver   (10%% discount)\n");
    printf("  3. Regular  ( 0%% discount)\n");
    printf("  4. Employee (20%% discount)\n");
}

void printProductTableHeader(void) {
    printf("-----------------------------------------------------------------------------------------------\n");
    printf("%-9s | %-26s | %-12s | %-12s | %-6s | %-12s\n",
           "Prod ID", "Product Name", "Category", "Price (Rs.)", "Stock", "Status");
    printf("-----------------------------------------------------------------------------------------------\n");
}

void printProductRow(const Product *p) {
    printf("%-9s | %-26.26s | %-12s | %12.2f | %6d | %-12s\n",
           p->productId,
           p->name,
           categoryToStr(p->category),
           p->unitPrice,
           p->quantity,
           getStockStatusLabel(p->quantity));
}

void printCustomerList(void) {
    if (customerCount == 0) {
        printf("[Info] No customers registered yet.\n");
        return;
    }
    printf("\nRegistered Customers (%d):\n", customerCount);
    printf("--------------------------------------------------------------------------\n");
    printf("%-8s | %-24s | %-15s | %-10s | %-8s\n",
           "Cust ID", "Name", "Phone", "Type", "Discount");
    printf("--------------------------------------------------------------------------\n");
    for (int i = 0; i < customerCount; i++) {
        printf("%-8s | %-24.24s | %-15s | %-10s | %6.0f%%\n",
               customers[i].customerId,
               customers[i].name,
               customers[i].phone,
               customerTypeToStr(customers[i].type),
               getCustomerDiscountRate(customers[i].type));
    }
    printf("--------------------------------------------------------------------------\n");
}

/* Registers a new customer, persists customers.txt, and returns the new customer's index (or -1 on failure) */
int registerCustomerInteractive(void) {
    if (customerCount >= MAX_CUSTOMERS) {
        printf("[Error] Maximum customer storage capacity (%d) reached.\n", MAX_CUSTOMERS);
        return -1;
    }

    Customer c;
    memset(&c, 0, sizeof(c));
    generateNextCustomerId(c.customerId, sizeof(c.customerId));

    printf("\n--- Register New Customer (Assigned ID: %s) ---\n", c.customerId);
    readValidatedString("Enter Customer Name : ", c.name, sizeof(c.name), 1, 0);
    if (c.name[0] == '\0') return -1;

    readValidatedPhone("Enter Phone Number  : ", c.phone, sizeof(c.phone));
    if (c.phone[0] == '\0') return -1;

    displayCustomerTypeMenu();
    int typeOpt = readIntInRange("Enter Customer Type (1-4): ", 1, 4);
    if (typeOpt == -1) return -1;
    c.type = (CustomerType)(typeOpt - 1);

    customers[customerCount] = c;
    int newIdx = customerCount++;
    saveCustomers();

    printf("[Success] Customer '%s' registered with ID %s (%s - %.0f%% discount).\n",
           c.name, c.customerId, customerTypeToStr(c.type), getCustomerDiscountRate(c.type));
    return newIdx;
}

void printInvoiceBySaleIndex(int saleIdx) {
    if (saleIdx < 0 || saleIdx >= saleCount) {
        printf("[Error] Invalid invoice reference.\n");
        return;
    }

    const Sale *s = &sales[saleIdx];
    printf("\n================================================================================\n");
    printf("                        SUPERMARKET OFFICIAL TAX INVOICE                        \n");
    printf("================================================================================\n");
    printf("  Invoice ID    : %-20s     Sale Date     : %s\n", s->saleId, s->saleDate);
    printf("  Customer ID   : %-20s     Customer Type : %s (%.0f%% off)\n",
           s->customerId, customerTypeToStr(s->customerType), s->discountRate);
    printf("  Customer Name : %s\n", s->customerName);
    printf("--------------------------------------------------------------------------------\n");
    printf("%-3s | %-9s | %-22s | %-11s | %-10s | %-4s | %-11s\n",
           "#", "Prod ID", "Product Name", "Category", "Unit Price", "Qty", "Line Total");
    printf("--------------------------------------------------------------------------------\n");

    int lineNo = 0;
    for (int i = 0; i < saleItemCount; i++) {
        if (equalsIgnoreCase(saleItems[i].saleId, s->saleId)) {
            lineNo++;
            printf("%-3d | %-9s | %-22.22s | %-11s | %10.2f | %4d | %11.2f\n",
                   lineNo,
                   saleItems[i].productId,
                   saleItems[i].productName,
                   categoryToStr(saleItems[i].category),
                   saleItems[i].unitPrice,
                   saleItems[i].quantity,
                   saleItems[i].lineTotal);
        }
    }
    if (lineNo == 0) {
        printf("  (No itemized lines found in %s for this invoice)\n", FILE_SALES_ITEMS);
    }

    printf("--------------------------------------------------------------------------------\n");
    printf("  Total Line Items : %-4d    Total Units Purchased : %d\n", s->itemCount, s->totalUnits);
    printf("  Subtotal         : Rs. %12.2f\n", s->subtotal);
    printf("  Discount (%.0f%%)   : -Rs.%12.2f\n", s->discountRate, s->discountAmount);
    printf("  -------------------------------------\n");
    printf("  FINAL PAYABLE    : Rs. %12.2f\n", s->finalAmount);
    printf("================================================================================\n");
}

void displayPurchaseHistory(const char *filterCustomerId) {
    if (saleCount == 0) {
        printf("[Info] No sales transactions recorded yet.\n");
        return;
    }

    int matches = 0;
    double sumFinal = 0.0;
    int sumUnits = 0;

    printf("\nPurchase History%s:\n",
           filterCustomerId != NULL ? " (Filtered by Customer)" : " (All Transactions)");
    printf("--------------------------------------------------------------------------------------------------------\n");
    printf("%-9s | %-10s | %-8s | %-18s | %-8s | %-5s | %-11s | %-10s | %-11s\n",
           "Sale ID", "Date", "Cust ID", "Customer Name", "Type", "Units", "Subtotal", "Discount", "Final (Rs.)");
    printf("--------------------------------------------------------------------------------------------------------\n");

    for (int i = 0; i < saleCount; i++) {
        if (filterCustomerId != NULL &&
            !equalsIgnoreCase(sales[i].customerId, filterCustomerId)) {
            continue;
        }
        printf("%-9s | %-10s | %-8s | %-18.18s | %-8s | %5d | %11.2f | %10.2f | %11.2f\n",
               sales[i].saleId,
               sales[i].saleDate,
               sales[i].customerId,
               sales[i].customerName,
               customerTypeToStr(sales[i].customerType),
               sales[i].totalUnits,
               sales[i].subtotal,
               sales[i].discountAmount,
               sales[i].finalAmount);
        matches++;
        sumFinal += sales[i].finalAmount;
        sumUnits += sales[i].totalUnits;
    }

    printf("--------------------------------------------------------------------------------------------------------\n");
    if (matches == 0) {
        printf("[Info] No matching purchase records found.\n");
    } else {
        printf("Total Matching Transactions: %d | Total Units: %d | Total Revenue: Rs. %.2f\n",
               matches, sumUnits, sumFinal);
    }
}

/* ============================================================================
 * 11. CORE MENU OPERATIONS
 * ============================================================================ */

/* Operation 1: Add Product */
void addProduct(void) {
    printf("\n--- 1. ADD NEW PRODUCT ---\n");
    if (productCount >= MAX_PRODUCTS) {
        printf("[Error] Overall supermarket inventory capacity (%d products) is full.\n", MAX_PRODUCTS);
        return;
    }

    displayCategoryMenu();
    int catOpt = readIntInRange("Select Category (1-5): ", 1, NUM_CATEGORIES);
    if (catOpt == -1) return;
    ProductCategory cat = (ProductCategory)(catOpt - 1);

    int used = countProductsInCategory(cat);
    int cap = getCategoryCapacity(cat);
    if (used >= cap) {
        printf("[Error] Category '%s' has reached its maximum capacity (%d/%d products).\n",
               categoryToStr(cat), used, cap);
        return;
    }

    Product p;
    memset(&p, 0, sizeof(p));
    p.category = cat;

    /* Unique Product ID: user may enter custom ID or press Enter for auto-generated ID */
    char suggestedId[20];
    int previewSeq = nextProductSeq;
    do {
        snprintf(suggestedId, sizeof(suggestedId), "PRD%03d", previewSeq++);
    } while (findProductIndexById(suggestedId) != -1);

    while (1) {
        char idPrompt[96];
        snprintf(idPrompt, sizeof(idPrompt),
                 "Enter Product ID (no spaces, Enter for auto '%s'): ", suggestedId);
        readValidatedString(idPrompt, p.productId, sizeof(p.productId), 0, 1);
        if (p.productId[0] == '\0') {
            generateNextProductId(p.productId, sizeof(p.productId));
            break;
        }
        if (findProductIndexById(p.productId) != -1) {
            printf("[Error] Product ID '%s' already exists. Product IDs must be unique.\n",
                   p.productId);
            continue;
        }
        /* Keep auto-sequence ahead if user manually typed PRDxxx */
        if ((p.productId[0] == 'P' || p.productId[0] == 'p') &&
            (p.productId[1] == 'R' || p.productId[1] == 'r') &&
            (p.productId[2] == 'D' || p.productId[2] == 'd')) {
            int seq = atoi(p.productId + 3);
            if (seq >= nextProductSeq) {
                nextProductSeq = seq + 1;
            }
        }
        break;
    }

    readValidatedString("Enter Product Name : ", p.name, sizeof(p.name), 1, 0);
    if (p.name[0] == '\0') return;

    p.unitPrice = readDoubleInRange("Enter Unit Price (Rs., > 0): ", 0.01, 10000000.0);
    if (p.unitPrice < 0.0) return;

    p.quantity = readIntInRange("Enter Initial Stock Quantity (>= 0): ", 0, 1000000);
    if (p.quantity < 0) return;

    products[productCount++] = p;
    saveProducts();

    printf("\n[Success] Product added and saved to %s!\n", FILE_PRODUCTS);
    printf("          ID: %s | Name: %s | Category: %s | Price: Rs. %.2f | Stock: %d [%s]\n",
           p.productId, p.name, categoryToStr(p.category),
           p.unitPrice, p.quantity, getStockStatusLabel(p.quantity));
    if (isLowStock(p.quantity)) {
        printf("[Warning] Low stock alert: '%s' (%s) has only %d unit(s) (below threshold %d).\n",
               p.name, p.productId, p.quantity, LOW_STOCK_THRESHOLD);
    }
}

/* Operation 2: Update Product */
void updateProduct(void) {
    printf("\n--- 2. UPDATE PRODUCT DETAILS ---\n");
    if (productCount == 0) {
        printf("[Info] No products in inventory to update.\n");
        return;
    }

    char prodId[20];
    readValidatedString("Enter Product ID to update: ", prodId, sizeof(prodId), 0, 0);
    int idx = findProductIndexById(prodId);
    if (idx < 0) {
        printf("[Error] Product ID '%s' not found.\n", prodId);
        return;
    }

    Product *p = &products[idx];
    printf("\nCurrent Product Details:\n");
    printProductTableHeader();
    printProductRow(p);
    printf("-----------------------------------------------------------------------------------------------\n");
    printf("(Press Enter on any field to keep its current value)\n\n");

    char newName[60];
    readValidatedString("New Product Name (Enter to keep): ", newName, sizeof(newName), 1, 1);
    if (newName[0] != '\0') {
        strcpy(p->name, newName);
    }

    displayCategoryMenu();
    int newCatOpt = 0;
    if (readOptionalIntInRange("New Category (1-5, Enter to keep): ", 1, NUM_CATEGORIES, &newCatOpt)) {
        ProductCategory newCat = (ProductCategory)(newCatOpt - 1);
        if (newCat != p->category) {
            int used = countProductsInCategory(newCat);
            int cap = getCategoryCapacity(newCat);
            if (used >= cap) {
                printf("[Error] Cannot move to '%s' — category capacity (%d/%d) is full. Category unchanged.\n",
                       categoryToStr(newCat), used, cap);
            } else {
                p->category = newCat;
            }
        }
    }

    double newPrice = 0.0;
    if (readOptionalDoubleInRange("New Unit Price (Rs., > 0, Enter to keep): ",
                                  0.01, 10000000.0, &newPrice)) {
        p->unitPrice = newPrice;
    }

    int newQty = 0;
    if (readOptionalIntInRange("New Stock Quantity (>= 0, Enter to keep): ",
                               0, 1000000, &newQty)) {
        p->quantity = newQty;
    }

    saveProducts();
    printf("\n[Success] Product '%s' updated and saved to %s.\n", p->productId, FILE_PRODUCTS);
    printProductTableHeader();
    printProductRow(p);
    printf("-----------------------------------------------------------------------------------------------\n");
    if (isLowStock(p->quantity)) {
        printf("[Warning] Low stock alert: '%s' (%s) is below %d units (%d left).\n",
               p->name, p->productId, LOW_STOCK_THRESHOLD, p->quantity);
    }
}

/* Operation 3: Delete Product */
void deleteProduct(void) {
    printf("\n--- 3. DELETE PRODUCT ---\n");
    if (productCount == 0) {
        printf("[Info] No products in inventory to delete.\n");
        return;
    }

    char prodId[20];
    readValidatedString("Enter Product ID to delete: ", prodId, sizeof(prodId), 0, 0);
    int idx = findProductIndexById(prodId);
    if (idx < 0) {
        printf("[Error] Product ID '%s' not found.\n", prodId);
        return;
    }

    printf("\nProduct to Delete:\n");
    printProductTableHeader();
    printProductRow(&products[idx]);
    printf("-----------------------------------------------------------------------------------------------\n");

    if (!readYesNo("Are you sure you want to remove this product? (Y/N): ")) {
        printf("[Info] Deletion cancelled.\n");
        return;
    }

    char deletedId[20], deletedName[60];
    snprintf(deletedId, sizeof(deletedId), "%s", products[idx].productId);
    snprintf(deletedName, sizeof(deletedName), "%s", products[idx].name);

    for (int i = idx; i < productCount - 1; i++) {
        products[i] = products[i + 1];
    }
    productCount--;

    /* Rewrites remaining products to temp file and atomically replaces products.txt */
    saveProducts();
    printf("[Success] Product %s ('%s') deleted. Updated inventory saved to %s.\n",
           deletedId, deletedName, FILE_PRODUCTS);
    printf("          (Historical invoices in %s and %s remain preserved.)\n",
           FILE_SALES, FILE_SALES_ITEMS);
}

/* Operation 4: Search Product */
void searchProduct(void) {
    printf("\n--- 4. SEARCH PRODUCT ---\n");
    if (productCount == 0) {
        printf("[Info] Inventory is currently empty.\n");
        return;
    }

    printf("  1. Search by Product ID\n");
    printf("  2. Search by Product Name (partial match)\n");
    printf("  3. Filter by Category\n");
    printf("  4. Show Low-Stock Products (Stock < %d)\n", LOW_STOCK_THRESHOLD);
    int opt = readIntInRange("Select search option (1-4): ", 1, 4);
    if (opt == -1) return;

    int found = 0;

    if (opt == 1) {
        char prodId[20];
        readValidatedString("Enter Product ID: ", prodId, sizeof(prodId), 0, 0);
        int idx = findProductIndexById(prodId);
        if (idx < 0) {
            printf("[Info] No product found with ID '%s'.\n", prodId);
            return;
        }
        printf("\nProduct Found:\n");
        printProductTableHeader();
        printProductRow(&products[idx]);
        printf("-----------------------------------------------------------------------------------------------\n");
        if (isLowStock(products[idx].quantity)) {
            printf("[Warning] This product is currently LOW STOCK (%d unit(s) remaining).\n",
                   products[idx].quantity);
        }
    } else if (opt == 2) {
        char query[60];
        readValidatedString("Enter Product Name (or keyword): ", query, sizeof(query), 1, 0);
        printf("\nSearch Results for '%s':\n", query);
        printProductTableHeader();
        for (int i = 0; i < productCount; i++) {
            if (containsIgnoreCase(products[i].name, query)) {
                printProductRow(&products[i]);
                found++;
            }
        }
        printf("-----------------------------------------------------------------------------------------------\n");
        printf("Total Matches: %d\n", found);
    } else if (opt == 3) {
        displayCategoryMenu();
        int catOpt = readIntInRange("Select Category (1-5): ", 1, NUM_CATEGORIES);
        if (catOpt == -1) return;
        ProductCategory cat = (ProductCategory)(catOpt - 1);

        printf("\nProducts in Category '%s':\n", categoryToStr(cat));
        printProductTableHeader();
        for (int i = 0; i < productCount; i++) {
            if (products[i].category == cat) {
                printProductRow(&products[i]);
                found++;
            }
        }
        printf("-----------------------------------------------------------------------------------------------\n");
        printf("Total Products in %s: %d / %d capacity\n",
               categoryToStr(cat), found, getCategoryCapacity(cat));
    } else {
        printf("\nLow-Stock Products (Quantity < %d):\n", LOW_STOCK_THRESHOLD);
        printProductTableHeader();
        for (int i = 0; i < productCount; i++) {
            if (isLowStock(products[i].quantity)) {
                printProductRow(&products[i]);
                found++;
            }
        }
        printf("-----------------------------------------------------------------------------------------------\n");
        if (found == 0) {
            printf("[Info] All products are adequately stocked (>= %d units).\n", LOW_STOCK_THRESHOLD);
        } else {
            printf("Total Low-Stock Products: %d\n", found);
        }
    }
}

/* Operation 5: Restock Product */
void restockProduct(void) {
    printf("\n--- 5. RESTOCK PRODUCT ---\n");
    if (productCount == 0) {
        printf("[Info] No products in inventory to restock.\n");
        return;
    }

    /* Show low-stock items first as a helpful prompt */
    int lowCount = 0;
    for (int i = 0; i < productCount; i++) {
        if (isLowStock(products[i].quantity)) lowCount++;
    }
    if (lowCount > 0) {
        printf("[Alert] %d product(s) currently below low-stock threshold (%d):\n",
               lowCount, LOW_STOCK_THRESHOLD);
        for (int i = 0; i < productCount; i++) {
            if (isLowStock(products[i].quantity)) {
                printf("  - %-8s | %-24.24s | Stock: %d [%s]\n",
                       products[i].productId, products[i].name,
                       products[i].quantity, getStockStatusLabel(products[i].quantity));
            }
        }
        printf("\n");
    }

    char prodId[20];
    readValidatedString("Enter Product ID to restock: ", prodId, sizeof(prodId), 0, 0);
    int idx = findProductIndexById(prodId);
    if (idx < 0) {
        printf("[Error] Product ID '%s' not found.\n", prodId);
        return;
    }

    Product *p = &products[idx];
    printf("Selected: %s - %s (%s) | Current Stock: %d [%s]\n",
           p->productId, p->name, categoryToStr(p->category),
           p->quantity, getStockStatusLabel(p->quantity));

    int addQty = readIntInRange("Enter Quantity to Add (> 0): ", 1, 1000000);
    if (addQty < 1) return;

    int prevQty = p->quantity;
    p->quantity += addQty;
    saveProducts();

    printf("[Success] Restocked '%s' (%s): %d + %d = %d units [%s].\n",
           p->name, p->productId, prevQty, addQty, p->quantity,
           getStockStatusLabel(p->quantity));
    if (isLowStock(p->quantity)) {
        printf("[Warning] Stock is still below low-stock threshold (%d).\n", LOW_STOCK_THRESHOLD);
    }
}

/* Operation 6: Make Purchase */
void makePurchase(void) {
    printf("\n--- 6. MAKE PURCHASE (BILLING & INVENTORY DEDUCTION) ---\n");
    if (productCount == 0) {
        printf("[Error] Cannot process purchase — no products in inventory.\n");
        return;
    }
    if (saleCount >= MAX_SALES) {
        printf("[Error] Maximum sales transaction history (%d) reached.\n", MAX_SALES);
        return;
    }

    /* Step 1: Identify or register customer */
    char custId[20] = "WALKIN";
    char custName[60] = "Walk-in Customer";
    CustomerType custType = CUST_REGULAR;

    printf("Customer Selection:\n");
    printf("  1. Existing Registered Customer (by Customer ID)\n");
    printf("  2. Register New Customer Now\n");
    printf("  3. Walk-in Regular Customer (0%% discount)\n");
    int custOpt = readIntInRange("Select option (1-3): ", 1, 3);
    if (custOpt == -1) return;

    if (custOpt == 1) {
        if (customerCount == 0) {
            printf("[Info] No registered customers yet. Let's register a new customer.\n");
            int newIdx = registerCustomerInteractive();
            if (newIdx < 0) return;
            snprintf(custId, sizeof(custId), "%s", customers[newIdx].customerId);
            snprintf(custName, sizeof(custName), "%s", customers[newIdx].name);
            custType = customers[newIdx].type;
        } else {
            printCustomerList();
            char inputCustId[20];
            readValidatedString("Enter Customer ID: ", inputCustId, sizeof(inputCustId), 0, 0);
            int cIdx = findCustomerIndexById(inputCustId);
            if (cIdx < 0) {
                printf("[Error] Customer ID '%s' not found.\n", inputCustId);
                return;
            }
            snprintf(custId, sizeof(custId), "%s", customers[cIdx].customerId);
            snprintf(custName, sizeof(custName), "%s", customers[cIdx].name);
            custType = customers[cIdx].type;
        }
    } else if (custOpt == 2) {
        int newIdx = registerCustomerInteractive();
        if (newIdx < 0) return;
        snprintf(custId, sizeof(custId), "%s", customers[newIdx].customerId);
        snprintf(custName, sizeof(custName), "%s", customers[newIdx].name);
        custType = customers[newIdx].type;
    }

    double discountRate = getCustomerDiscountRate(custType);
    printf("\nBilling Customer: %s (%s) | Type: %s | Discount: %.0f%%\n",
           custName, custId, customerTypeToStr(custType), discountRate);

    /* Step 2: Build multi-item shopping cart with live stock validation */
    CartItem cart[MAX_CART_ITEMS];
    int cartCount = 0;

    printf("\nAdd items to cart (enter 'DONE' as Product ID to finish adding items):\n");
    while (cartCount < MAX_CART_ITEMS) {
        char prodId[20];
        readValidatedString("Enter Product ID (or 'DONE' to checkout / 'CANCEL' to abort): ",
                            prodId, sizeof(prodId), 0, 0);
        if (prodId[0] == '\0' || equalsIgnoreCase(prodId, "CANCEL")) {
            printf("[Info] Purchase cancelled. Inventory was not modified.\n");
            return;
        }
        if (equalsIgnoreCase(prodId, "DONE")) {
            if (cartCount == 0) {
                printf("[Error] Cart is empty. Add at least one product or type 'CANCEL'.\n");
                continue;
            }
            break;
        }

        int pIdx = findProductIndexById(prodId);
        if (pIdx < 0) {
            printf("[Error] Product ID '%s' not found.\n", prodId);
            continue;
        }

        Product *p = &products[pIdx];

        /* Check if already in cart so stock can never go negative across repeated adds */
        int existingCartIdx = -1;
        int alreadyInCart = 0;
        for (int i = 0; i < cartCount; i++) {
            if (cart[i].productIndex == pIdx) {
                existingCartIdx = i;
                alreadyInCart = cart[i].quantity;
                break;
            }
        }

        int remainingAvailable = p->quantity - alreadyInCart;
        if (remainingAvailable <= 0) {
            printf("[Error] Insufficient stock for '%s' (%s). Available: %d (In cart: %d).\n",
                   p->name, p->productId, p->quantity, alreadyInCart);
            continue;
        }

        printf("  -> %s | Category: %s | Price: Rs. %.2f | Available Stock: %d\n",
               p->name, categoryToStr(p->category), p->unitPrice, remainingAvailable);

        int qty = readIntInRange("  Enter Purchase Quantity (> 0): ", 1, 1000000);
        if (qty < 1) {
            printf("[Info] Purchase aborted.\n");
            return;
        }

        if (qty > remainingAvailable) {
            printf("[Error] Insufficient stock! Requested: %d, Available: %d. Stock cannot become negative.\n",
                   qty, remainingAvailable);
            continue;
        }

        if (existingCartIdx >= 0) {
            cart[existingCartIdx].quantity += qty;
            cart[existingCartIdx].lineTotal = cart[existingCartIdx].unitPrice * cart[existingCartIdx].quantity;
            printf("  [Cart Updated] %s -> Total Qty: %d | Line Total: Rs. %.2f\n",
                   p->name, cart[existingCartIdx].quantity, cart[existingCartIdx].lineTotal);
        } else {
            if (saleItemCount + cartCount >= MAX_SALE_ITEMS) {
                printf("[Error] Sale items history storage limit reached.\n");
                break;
            }
            CartItem *ci = &cart[cartCount++];
            ci->productIndex = pIdx;
            snprintf(ci->productId, sizeof(ci->productId), "%s", p->productId);
            snprintf(ci->productName, sizeof(ci->productName), "%s", p->name);
            ci->category = p->category;
            ci->unitPrice = p->unitPrice;
            ci->quantity = qty;
            ci->lineTotal = p->unitPrice * qty;
            printf("  [Added to Cart] %s x %d = Rs. %.2f\n", p->name, qty, ci->lineTotal);
        }

        if (cartCount < MAX_CART_ITEMS) {
            if (!readYesNo("Add another product to this purchase? (Y/N): ")) {
                break;
            }
        }
    }

    if (cartCount == 0) {
        printf("[Info] No items selected. Purchase cancelled.\n");
        return;
    }

    /* Step 3: Sale date & totals calculation */
    char today[12], saleDate[12];
    getCurrentDateStr(today, sizeof(today));
    char datePrompt[128];
    snprintf(datePrompt, sizeof(datePrompt),
             "Enter Sale Date (YYYY-MM-DD, Enter for today %s): ", today);
    readValidDate(datePrompt, saleDate, sizeof(saleDate), 1, today);

    double subtotal = 0.0;
    int totalUnits = 0;
    for (int i = 0; i < cartCount; i++) {
        subtotal += cart[i].lineTotal;
        totalUnits += cart[i].quantity;
    }
    double discountAmount = subtotal * (discountRate / 100.0);
    double finalAmount = subtotal - discountAmount;

    /* Step 4: Immediately deduct inventory (business rule) */
    for (int i = 0; i < cartCount; i++) {
        Product *p = &products[cart[i].productIndex];
        p->quantity -= cart[i].quantity;
        if (p->quantity < 0) p->quantity = 0; /* Defensive guard */
    }
    saveProducts(); /* Persist latest inventory without touching sales files */

    /* Step 5: Record sale and itemized lines (append-only) */
    Sale newSale;
    memset(&newSale, 0, sizeof(newSale));
    generateNextSaleId(newSale.saleId, sizeof(newSale.saleId));
    snprintf(newSale.saleDate, sizeof(newSale.saleDate), "%s", saleDate);
    snprintf(newSale.customerId, sizeof(newSale.customerId), "%s", custId);
    snprintf(newSale.customerName, sizeof(newSale.customerName), "%s", custName);
    newSale.customerType = custType;
    newSale.itemCount = cartCount;
    newSale.totalUnits = totalUnits;
    newSale.subtotal = subtotal;
    newSale.discountRate = discountRate;
    newSale.discountAmount = discountAmount;
    newSale.finalAmount = finalAmount;

    int saleIdx = saleCount++;
    sales[saleIdx] = newSale;
    appendSaleRecord(&newSale);

    for (int i = 0; i < cartCount; i++) {
        SaleItem si;
        memset(&si, 0, sizeof(si));
        snprintf(si.saleId, sizeof(si.saleId), "%s", newSale.saleId);
        snprintf(si.productId, sizeof(si.productId), "%s", cart[i].productId);
        snprintf(si.productName, sizeof(si.productName), "%s", cart[i].productName);
        si.category = cart[i].category;
        si.unitPrice = cart[i].unitPrice;
        si.quantity = cart[i].quantity;
        si.lineTotal = cart[i].lineTotal;

        if (saleItemCount < MAX_SALE_ITEMS) {
            saleItems[saleItemCount++] = si;
        }
        appendSaleItemRecord(&si);
    }

    printf("\n[Success] Purchase completed! Inventory updated and transaction appended to %s & %s.\n",
           FILE_SALES, FILE_SALES_ITEMS);

    /* Print immediate invoice */
    printInvoiceBySaleIndex(saleIdx);

    /* Low-stock alerts for any purchased items that dropped below 10 */
    int alerted = 0;
    for (int i = 0; i < cartCount; i++) {
        Product *p = &products[cart[i].productIndex];
        if (isLowStock(p->quantity)) {
            if (!alerted) {
                printf("\n[LOW STOCK ALERTS AFTER PURCHASE]\n");
                alerted = 1;
            }
            printf("  ! %s (%s) now has %d unit(s) remaining [%s]!\n",
                   p->productId, p->name, p->quantity, getStockStatusLabel(p->quantity));
        }
    }
}

/* Operation 7: Generate Invoice (plus Purchase History & Customer Management) */
void generateInvoiceMenu(void) {
    printf("\n--- 7. GENERATE INVOICE & PURCHASE HISTORY ---\n");
    printf("  1. Generate / Print Invoice by Sale ID\n");
    printf("  2. View All Purchase History\n");
    printf("  3. View Customer Purchase History (by Customer ID)\n");
    printf("  4. Register New Customer\n");
    printf("  5. View Registered Customers\n");

    int opt = readIntInRange("Select option (1-5): ", 1, 5);
    if (opt == -1) return;

    if (opt == 1) {
        if (saleCount == 0) {
            printf("[Info] No invoices available yet.\n");
            return;
        }
        displayPurchaseHistory(NULL);
        char saleId[20];
        readValidatedString("\nEnter Sale / Invoice ID to print (e.g., INV0001): ",
                            saleId, sizeof(saleId), 0, 0);
        int idx = findSaleIndexById(saleId);
        if (idx < 0) {
            printf("[Error] Invoice ID '%s' not found.\n", saleId);
            return;
        }
        printInvoiceBySaleIndex(idx);
    } else if (opt == 2) {
        displayPurchaseHistory(NULL);
    } else if (opt == 3) {
        if (saleCount == 0) {
            printf("[Info] No sales transactions recorded yet.\n");
            return;
        }
        if (customerCount > 0) {
            printCustomerList();
        }
        char custId[20];
        readValidatedString("Enter Customer ID (or WALKIN): ", custId, sizeof(custId), 0, 0);
        displayPurchaseHistory(custId);
    } else if (opt == 4) {
        registerCustomerInteractive();
    } else {
        printCustomerList();
    }
}

/* Operation 8: View Inventory */
void viewInventory(void) {
    printf("\n--- 8. VIEW INVENTORY ---\n");

    /* Category Capacity Summary */
    printf("\nCategory Capacity Utilization:\n");
    printf("------------------------------------------------------------------\n");
    printf("%-14s | %-10s | %-10s | %-10s | %-10s\n",
           "Category", "Products", "Capacity", "Remaining", "Low Stock");
    printf("------------------------------------------------------------------\n");

    int totalUnitsInStock = 0;
    int totalLowStockProducts = 0;
    double totalInventoryValue = 0.0;

    for (int c = 0; c < NUM_CATEGORIES; c++) {
        ProductCategory cat = (ProductCategory)c;
        int catCount = 0;
        int catLow = 0;
        for (int i = 0; i < productCount; i++) {
            if (products[i].category == cat) {
                catCount++;
                if (isLowStock(products[i].quantity)) catLow++;
            }
        }
        int cap = getCategoryCapacity(cat);
        printf("%-14s | %10d | %10d | %10d | %10d\n",
               categoryToStr(cat), catCount, cap, cap - catCount, catLow);
    }
    printf("------------------------------------------------------------------\n");

    if (productCount == 0) {
        printf("\n[Info] Inventory is currently empty. Use Option 1 to add products.\n");
        return;
    }

    printf("\nComplete Product Inventory (%d product(s)):\n", productCount);
    printProductTableHeader();
    for (int i = 0; i < productCount; i++) {
        printProductRow(&products[i]);
        totalUnitsInStock += products[i].quantity;
        totalInventoryValue += products[i].unitPrice * products[i].quantity;
        if (isLowStock(products[i].quantity)) {
            totalLowStockProducts++;
        }
    }
    printf("-----------------------------------------------------------------------------------------------\n");
    printf("Summary -> Total Products: %d / %d | Total Units in Stock: %d | Inventory Value: Rs. %.2f\n",
           productCount, MAX_PRODUCTS, totalUnitsInStock, totalInventoryValue);
    if (totalLowStockProducts > 0) {
        printf("[Warning] %d product(s) are currently LOW STOCK (< %d units)!\n",
               totalLowStockProducts, LOW_STOCK_THRESHOLD);
    } else {
        printf("[OK] All products have healthy stock levels (>= %d units).\n", LOW_STOCK_THRESHOLD);
    }
}

/* Operation 9: View Sales Statistics */
void viewSalesStatistics(void) {
    printf("\n--- 9. SALES STATISTICS & INVENTORY ALERTS ---\n");

    char today[12], targetDate[12];
    getCurrentDateStr(today, sizeof(today));
    char datePrompt[128];
    snprintf(datePrompt, sizeof(datePrompt),
             "Enter Date for Daily Revenue Report (YYYY-MM-DD, Enter for %s): ", today);
    readValidDate(datePrompt, targetDate, sizeof(targetDate), 1, today);

    /* Aggregate daily and all-time sales totals */
    double dailySubtotal = 0.0, dailyDiscounts = 0.0, dailyRevenue = 0.0;
    int dailyInvoices = 0, dailyUnitsSold = 0;

    double totalSubtotal = 0.0, totalDiscounts = 0.0, totalRevenue = 0.0;
    int totalUnitsSold = 0;

    int invoicesByCustType[NUM_CUSTOMER_TYPES] = {0};
    double revByCustType[NUM_CUSTOMER_TYPES] = {0.0};
    double discByCustType[NUM_CUSTOMER_TYPES] = {0.0};

    for (int i = 0; i < saleCount; i++) {
        const Sale *s = &sales[i];
        totalSubtotal += s->subtotal;
        totalDiscounts += s->discountAmount;
        totalRevenue += s->finalAmount;
        totalUnitsSold += s->totalUnits;

        invoicesByCustType[s->customerType]++;
        revByCustType[s->customerType] += s->finalAmount;
        discByCustType[s->customerType] += s->discountAmount;

        if (strcmp(s->saleDate, targetDate) == 0) {
            dailySubtotal += s->subtotal;
            dailyDiscounts += s->discountAmount;
            dailyRevenue += s->finalAmount;
            dailyUnitsSold += s->totalUnits;
            dailyInvoices++;
        }
    }

    /* Aggregate item-level sales for Most Popular Product & Category stats */
    ProductSalesAgg agg[MAX_PRODUCTS + MAX_SALES];
    int aggCount = 0;
    int unitsByCat[NUM_CATEGORIES] = {0};
    double grossByCat[NUM_CATEGORIES] = {0.0};

    for (int i = 0; i < saleItemCount; i++) {
        const SaleItem *item = &saleItems[i];
        unitsByCat[item->category] += item->quantity;
        grossByCat[item->category] += item->lineTotal;

        int foundIdx = -1;
        for (int j = 0; j < aggCount; j++) {
            if (equalsIgnoreCase(agg[j].productId, item->productId)) {
                foundIdx = j;
                break;
            }
        }
        if (foundIdx >= 0) {
            agg[foundIdx].totalUnitsSold += item->quantity;
            agg[foundIdx].totalRevenue += item->lineTotal;
        } else if (aggCount < (int)(sizeof(agg) / sizeof(agg[0]))) {
            snprintf(agg[aggCount].productId, sizeof(agg[aggCount].productId), "%s", item->productId);
            snprintf(agg[aggCount].productName, sizeof(agg[aggCount].productName), "%s", item->productName);
            agg[aggCount].category = item->category;
            agg[aggCount].totalUnitsSold = item->quantity;
            agg[aggCount].totalRevenue = item->lineTotal;
            aggCount++;
        }
    }

    /* Sort product aggregates descending by totalUnitsSold (tie-break by totalRevenue) */
    for (int i = 0; i < aggCount - 1; i++) {
        for (int j = i + 1; j < aggCount; j++) {
            if (agg[j].totalUnitsSold > agg[i].totalUnitsSold ||
                (agg[j].totalUnitsSold == agg[i].totalUnitsSold &&
                 agg[j].totalRevenue > agg[i].totalRevenue)) {
                ProductSalesAgg tmp = agg[i];
                agg[i] = agg[j];
                agg[j] = tmp;
            }
        }
    }

    /* Count registered customers by type */
    int custByType[NUM_CUSTOMER_TYPES] = {0};
    for (int i = 0; i < customerCount; i++) {
        custByType[customers[i].type]++;
    }

    /* Count low-stock products */
    int lowStockCount = 0;
    for (int i = 0; i < productCount; i++) {
        if (isLowStock(products[i].quantity)) {
            lowStockCount++;
        }
    }

    printf("\n===============================================================================\n");
    printf("               SUPERMARKET SALES & INVENTORY STATISTICS REPORT                 \n");
    printf("===============================================================================\n");
    printf("  Daily Revenue (%s)  : Rs. %12.2f  (%d invoice(s), %d unit(s) sold)\n",
           targetDate, dailyRevenue, dailyInvoices, dailyUnitsSold);
    printf("    (Subtotal: Rs. %.2f | Discounts Given: -Rs. %.2f)\n",
           dailySubtotal, dailyDiscounts);
    printf("-------------------------------------------------------------------------------\n");
    printf("  All-Time Total Revenue     : Rs. %12.2f  (%d invoice(s))\n",
           totalRevenue, saleCount);
    printf("    (Subtotal: Rs. %.2f | Total Discounts: -Rs. %.2f)\n",
           totalSubtotal, totalDiscounts);
    printf("  Total Units Sold (All-Time): %d unit(s)\n", totalUnitsSold);
    printf("  Active Products in Catalog : %d  |  Low-Stock Products (< %d): %d\n",
           productCount, LOW_STOCK_THRESHOLD, lowStockCount);
    printf("  Registered Customers       : %d\n", customerCount);
    printf("-------------------------------------------------------------------------------\n");

    if (aggCount > 0) {
        printf("  MOST POPULAR PRODUCT       : %s (%s - %s)\n",
               agg[0].productName, agg[0].productId, categoryToStr(agg[0].category));
        printf("                               Units Sold: %d | Gross Sales: Rs. %.2f\n",
               agg[0].totalUnitsSold, agg[0].totalRevenue);
    } else {
        printf("  MOST POPULAR PRODUCT       : N/A (no sales recorded yet)\n");
    }
    printf("===============================================================================\n");

    /* Top Selling Products */
    if (aggCount > 0) {
        int topN = aggCount < 5 ? aggCount : 5;
        printf("\nTop Selling Products (Top %d):\n", topN);
        printf("-------------------------------------------------------------------------------\n");
        printf("%-4s | %-9s | %-24s | %-12s | %-10s | %-12s\n",
               "Rank", "Prod ID", "Product Name", "Category", "Units Sold", "Gross (Rs.)");
        printf("-------------------------------------------------------------------------------\n");
        for (int i = 0; i < topN; i++) {
            printf("#%-3d | %-9s | %-24.24s | %-12s | %10d | %12.2f\n",
                   i + 1,
                   agg[i].productId,
                   agg[i].productName,
                   categoryToStr(agg[i].category),
                   agg[i].totalUnitsSold,
                   agg[i].totalRevenue);
        }
        printf("-------------------------------------------------------------------------------\n");
    }

    /* Category-wise Sales Breakdown */
    printf("\nSales by Product Category (All-Time Gross):\n");
    printf("-----------------------------------------------------------------------\n");
    printf("%-14s | %-12s | %-14s | %-16s\n",
           "Category", "Active Items", "Units Sold", "Gross Sales (Rs.)");
    printf("-----------------------------------------------------------------------\n");
    for (int c = 0; c < NUM_CATEGORIES; c++) {
        ProductCategory cat = (ProductCategory)c;
        printf("%-14s | %12d | %14d | %16.2f\n",
               categoryToStr(cat),
               countProductsInCategory(cat),
               unitsByCat[c],
               grossByCat[c]);
    }
    printf("-----------------------------------------------------------------------\n");

    /* Customer-type Breakdown */
    printf("\nSales by Customer Type (All-Time):\n");
    printf("------------------------------------------------------------------------------------\n");
    printf("%-10s | %-9s | %-10s | %-10s | %-14s | %-14s\n",
           "Type", "Discount", "Reg Custs", "Invoices", "Discounts(Rs.)", "Net Rev (Rs.)");
    printf("------------------------------------------------------------------------------------\n");
    for (int t = 0; t < NUM_CUSTOMER_TYPES; t++) {
        CustomerType ct = (CustomerType)t;
        printf("%-10s | %8.0f%% | %10d | %10d | %14.2f | %14.2f\n",
               customerTypeToStr(ct),
               getCustomerDiscountRate(ct),
               custByType[t],
               invoicesByCustType[t],
               discByCustType[t],
               revByCustType[t]);
    }
    printf("------------------------------------------------------------------------------------\n");

    /* Low-stock Products Table */
    printf("\nLow-Stock Products Alert List (Quantity < %d):\n", LOW_STOCK_THRESHOLD);
    if (lowStockCount == 0) {
        printf("  [OK] No low-stock products at this time.\n");
    } else {
        printProductTableHeader();
        for (int i = 0; i < productCount; i++) {
            if (isLowStock(products[i].quantity)) {
                printProductRow(&products[i]);
            }
        }
        printf("-----------------------------------------------------------------------------------------------\n");
    }
}

void displayMainMenu(void) {
    printf("\nSUPERMARKET MANAGEMENT SYSTEM\n");
    printf("=============================\n\n");
    printf("1. Add Product\n");
    printf("2. Update Product\n");
    printf("3. Delete Product\n");
    printf("4. Search Product\n");
    printf("5. Restock Product\n");
    printf("6. Make Purchase\n");
    printf("7. Generate Invoice\n");
    printf("8. View Inventory\n");
    printf("9. View Sales Statistics\n");
    printf("10. Exit\n");
}

/* ============================================================================
 * 12. MAIN FUNCTION
 * ============================================================================ */

int main(void) {
    loadAllData();

    printf("=================================================================\n");
    printf("       WELCOME TO SUPERMARKET INVENTORY & BILLING SYSTEM         \n");
    printf("=================================================================\n");
    printf("Restored Data -> Products: %d | Customers: %d | Sales: %d | Sale Items: %d\n",
           productCount, customerCount, saleCount, saleItemCount);

    int lowCount = 0;
    for (int i = 0; i < productCount; i++) {
        if (isLowStock(products[i].quantity)) lowCount++;
    }
    if (lowCount > 0) {
        printf("[Startup Alert] %d product(s) are currently LOW STOCK (< %d units)!\n",
               lowCount, LOW_STOCK_THRESHOLD);
    }

    int choice;
    do {
        displayMainMenu();
        choice = readIntInRange("\nEnter your choice (1-10): ", 1, 10);
        if (choice == -1) {
            /* Graceful exit on EOF */
            saveAllStateData();
            printf("\n[Info] End of input reached. Inventory and customer records saved.\n");
            break;
        }

        switch (choice) {
            case 1:  addProduct();          break;
            case 2:  updateProduct();       break;
            case 3:  deleteProduct();       break;
            case 4:  searchProduct();       break;
            case 5:  restockProduct();      break;
            case 6:  makePurchase();        break;
            case 7:  generateInvoiceMenu(); break;
            case 8:  viewInventory();       break;
            case 9:  viewSalesStatistics(); break;
            case 10:
                saveAllStateData();
                printf("\n[Success] All state records saved safely.\n");
                printf("          State files   : %s, %s\n", FILE_PRODUCTS, FILE_CUSTOMERS);
                printf("          History files : %s, %s (preserved append-only)\n",
                       FILE_SALES, FILE_SALES_ITEMS);
                printf("Goodbye!\n");
                break;
        }
    } while (choice != 10);

    return 0;
}
