/*
 * ============================================================================
 * Paper 10 - Electricity and Water Billing Management System
 * C Programming Final Practical Examination
 * ============================================================================
 * Features:
 *   - Progressive Slab Tariff Rates:
 *       Electricity:
 *         First 30 units        (1-30)  : Rs. 10.00 / unit
 *         Next  60 units        (31-90) : Rs. 15.00 / unit
 *         Above 90 units        (>90)   : Rs. 25.00 / unit
 *       Water:
 *         First 10 units        (1-10)  : Rs. 20.00 / unit
 *         Next  20 units        (11-30) : Rs. 30.00 / unit
 *         Above 30 units        (>30)   : Rs. 50.00 / unit
 *   - 4 Customer Categories with Fixed Monthly Charges & Discounts:
 *       Domestic   : Rs. 100.00 fixed charge,  0% discount
 *       Commercial : Rs. 300.00 fixed charge,  5% discount
 *       Industrial : Rs. 500.00 fixed charge, 10% discount
 *       Government : Rs. 150.00 fixed charge, 15% discount
 *   - Business Rules:
 *       * Automatic unique customer account number generation (ACC1001, ...)
 *       * Meter readings cannot be negative
 *       * New meter readings cannot be less than previous readings
 *       * Duplicate monthly readings for the same customer/month are blocked
 *       * Duplicate bills for the same customer and billing month are blocked
 *       * Payments must be > 0 and cannot exceed the bill's outstanding balance
 *       * Unpaid and partially paid bills remain outstanding until fully paid
 *       * Overdue bills are identified when past their due date
 *   - Full Text File Persistence:
 *       customers.txt   (state file, atomic temp-file rewrite)
 *       electricity.txt (append-only monthly electricity reading history)
 *       water.txt       (append-only monthly water reading history)
 *       bills.txt       (append on creation; atomic update on payment, preserving all bills)
 *       payments.txt    (append-only payment history using "a" mode)
 * ============================================================================
 */

#include <ctype.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

/* ============================================================================
 * 1. CONSTANTS & CONFIGURATION
 * ============================================================================ */

#define MAX_CUSTOMERS 1000
#define MAX_READINGS 5000
#define MAX_BILLS 5000
#define MAX_PAYMENTS 10000

#define NUM_CUSTOMER_CATEGORIES 4

/* Electricity Progressive Tariff Configuration */
#define ELEC_BAND1_LIMIT 30.0
#define ELEC_BAND2_LIMIT 60.0
#define ELEC_BAND1_RATE 10.0
#define ELEC_BAND2_RATE 15.0
#define ELEC_BAND3_RATE 25.0

/* Water Progressive Tariff Configuration */
#define WATER_BAND1_LIMIT 10.0
#define WATER_BAND2_LIMIT 20.0
#define WATER_BAND1_RATE 20.0
#define WATER_BAND2_RATE 30.0
#define WATER_BAND3_RATE 50.0

/* Customer Category Fixed Monthly Charges (Rs.) */
#define FIXED_DOMESTIC 100.0
#define FIXED_COMMERCIAL 300.0
#define FIXED_INDUSTRIAL 500.0
#define FIXED_GOVERNMENT 150.0

/* Customer Category Discounts (%) */
#define DISCOUNT_DOMESTIC 0.0
#define DISCOUNT_COMMERCIAL 5.0
#define DISCOUNT_INDUSTRIAL 10.0
#define DISCOUNT_GOVERNMENT 15.0

/* Billing Due Period & Tolerance */
#define DEFAULT_DUE_DAYS 15
#define MONEY_EPSILON 0.005

/* Data File Paths */
#define FILE_CUSTOMERS "customers.txt"
#define FILE_ELECTRICITY "electricity.txt"
#define FILE_WATER "water.txt"
#define FILE_BILLS "bills.txt"
#define FILE_PAYMENTS "payments.txt"

#define LINE_BUF_SIZE 1024

/* ============================================================================
 * 2. ENUMERATIONS & STRUCTURES
 * ============================================================================ */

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

typedef struct {
    char accountNo[20];
    char name[60];
    CustomerCategory category;
    char address[100];
    char phone[25];
    char elecMeterNo[24];
    char waterMeterNo[24];
    double lastElecReading;
    double lastWaterReading;
    char registeredDate[12]; /* YYYY-MM-DD */
} Customer;

typedef struct {
    char readingId[20];
    char accountNo[20];
    char billingMonth[8]; /* YYYY-MM */
    char readingDate[12]; /* YYYY-MM-DD */
    double prevReading;
    double currReading;
    double unitsConsumed;
} MeterReading;

typedef struct {
    char billId[20];
    char accountNo[20];
    CustomerCategory category;
    char billingMonth[8]; /* YYYY-MM */
    char billDate[12];    /* YYYY-MM-DD */
    char dueDate[12];     /* YYYY-MM-DD */
    double elecUnits;
    double waterUnits;
    double elecCharge;
    double waterCharge;
    double fixedCharge;
    double grossAmount;
    double discountRate;
    double discountAmount;
    double totalBill;
    double paidAmount;
    double outstandingBalance;
    BillStatus status;
} MonthlyBill;

typedef struct {
    char paymentId[20];
    char billId[20];
    char accountNo[20];
    char billingMonth[8]; /* YYYY-MM */
    char paymentDate[12]; /* YYYY-MM-DD */
    double amountPaid;
    double balanceAfter;
    char method[24];
    char reference[48];
} PaymentRecord;

typedef struct {
    double band1Units;
    double band1Charge;
    double band2Units;
    double band2Charge;
    double band3Units;
    double band3Charge;
    double totalCharge;
} TariffBreakdown;

/* ============================================================================
 * 3. GLOBAL STATE ARRAYS
 * ============================================================================ */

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

static int nextAccountSeq = 1001;
static int nextElecReadSeq = 1;
static int nextWaterReadSeq = 1;
static int nextBillSeq = 1;
static int nextPaymentSeq = 1;

/* ============================================================================
 * 4. FUNCTION DECLARATIONS
 * ============================================================================ */

/* Conversion & Configuration Helpers */
const char *categoryToStr(CustomerCategory cat);
int strToCategory(const char *str, CustomerCategory *out);
double getCategoryFixedCharge(CustomerCategory cat);
double getCategoryDiscountRate(CustomerCategory cat);
const char *billStatusToStr(BillStatus status);
int strToBillStatus(const char *str, BillStatus *out);
double roundCurrency(double value);

/* String, Date & Month Utilities */
void trimWhitespace(char *str);
int equalsIgnoreCase(const char *a, const char *b);
int containsIgnoreCase(const char *haystack, const char *needle);
int splitPipeFields(char *line, char *fields[], int maxFields);
int isLeapYear(int year);
int daysInMonth(int year, int month);
int parseDate(const char *str, int *y, int *m, int *d);
long dateToSerialDays(int y, int m, int d);
void serialDaysToDate(long serial, int *y, int *m, int *d);
int addDaysToDate(const char *dateStr, int daysToAdd, char *outBuf, size_t outSize);
int dateDiffDays(const char *fromDate, const char *toDate, long *outDays);
int parseYearMonth(const char *str, int *y, int *m);
int compareYearMonth(const char *ymA, const char *ymB);
void getCurrentDateStr(char *buf, size_t size);
void getCurrentYearMonthStr(char *buf, size_t size);
int extractTrailingNumber(const char *id, const char *prefix);

/* Safe Console Input Utilities */
int readLine(char *buf, size_t size);
int readIntInRange(const char *prompt, int minVal, int maxVal);
int readDoubleInRange(const char *prompt, double minVal, double maxVal, double *outVal);
int readValidatedString(const char *prompt, char *out, size_t size, int allowEmpty);
int readValidatedPhone(const char *prompt, char *out, size_t size);
int readValidDate(const char *prompt, char *out, size_t size, const char *defaultDate);
int readValidYearMonth(const char *prompt, char *out, size_t size, const char *defaultYM);
int readYesNo(const char *prompt);
void pauseForEnter(void);

/* Tariff Calculation & Business Rule Helpers */
TariffBreakdown calculateElectricityTariff(double units);
TariffBreakdown calculateWaterTariff(double units);
int findCustomerByAccount(const char *accountNo);
int findElecReadingByAccountMonth(const char *accountNo, const char *billingMonth);
int findWaterReadingByAccountMonth(const char *accountNo, const char *billingMonth);
int findBillById(const char *billId);
int findBillByAccountMonth(const char *accountNo, const char *billingMonth);
int getLatestElecReadingIndex(const char *accountNo);
int getLatestWaterReadingIndex(const char *accountNo);
int isBillOverdue(const MonthlyBill *bill, const char *refDate, long *daysOverdueOut);
double getCustomerTotalOutstanding(const char *accountNo);

/* File Loading & Saving Functions */
int fileNeedsHeader(const char *filename);
void loadCustomers(void);
void loadElectricityReadings(void);
void loadWaterReadings(void);
void loadBills(void);
void loadPayments(void);
void loadAllData(void);
int saveCustomers(void);
int saveBills(void);
int appendElectricityReading(const MeterReading *rec);
int appendWaterReading(const MeterReading *rec);
int appendBillRecord(const MonthlyBill *bill);
int appendPaymentRecord(const PaymentRecord *pay);
void saveAllStateData(void);

/* Display Helpers */
void printDivider(char ch, int width);
void displayTariffAndCategoryTable(void);
void displayCustomerSummaryTable(void);
void printDetailedBill(const MonthlyBill *bill, const char *refDate);
void printPaymentReceipt(const PaymentRecord *pay, const MonthlyBill *bill, const Customer *cust);
void printReadingRecord(const char *utilityName, const MeterReading *rec, const Customer *cust);

/* Core Menu Operations */
void displayMainMenu(void);
void registerCustomer(void);
void recordElectricityReading(void);
void recordWaterReading(void);
void generateMonthlyBill(void);
void viewCustomerBillMenu(void);
void makePayment(void);
void viewPaymentHistoryMenu(void);
void viewOutstandingBills(void);
void viewMonthlyStatistics(void);

/* ============================================================================
 * 5. CONVERSION & CONFIGURATION HELPERS
 * ============================================================================ */

const char *categoryToStr(CustomerCategory cat) {
    switch (cat) {
        case CAT_DOMESTIC:   return "Domestic";
        case CAT_COMMERCIAL: return "Commercial";
        case CAT_INDUSTRIAL: return "Industrial";
        case CAT_GOVERNMENT: return "Government";
        default:             return "Unknown";
    }
}

int strToCategory(const char *str, CustomerCategory *out) {
    if (!str || !out) return 0;
    if (equalsIgnoreCase(str, "Domestic")) {
        *out = CAT_DOMESTIC;
        return 1;
    }
    if (equalsIgnoreCase(str, "Commercial")) {
        *out = CAT_COMMERCIAL;
        return 1;
    }
    if (equalsIgnoreCase(str, "Industrial")) {
        *out = CAT_INDUSTRIAL;
        return 1;
    }
    if (equalsIgnoreCase(str, "Government")) {
        *out = CAT_GOVERNMENT;
        return 1;
    }
    return 0;
}

double getCategoryFixedCharge(CustomerCategory cat) {
    switch (cat) {
        case CAT_DOMESTIC:   return FIXED_DOMESTIC;
        case CAT_COMMERCIAL: return FIXED_COMMERCIAL;
        case CAT_INDUSTRIAL: return FIXED_INDUSTRIAL;
        case CAT_GOVERNMENT: return FIXED_GOVERNMENT;
        default:             return FIXED_DOMESTIC;
    }
}

double getCategoryDiscountRate(CustomerCategory cat) {
    switch (cat) {
        case CAT_DOMESTIC:   return DISCOUNT_DOMESTIC;
        case CAT_COMMERCIAL: return DISCOUNT_COMMERCIAL;
        case CAT_INDUSTRIAL: return DISCOUNT_INDUSTRIAL;
        case CAT_GOVERNMENT: return DISCOUNT_GOVERNMENT;
        default:             return 0.0;
    }
}

const char *billStatusToStr(BillStatus status) {
    switch (status) {
        case BILL_UNPAID:  return "UNPAID";
        case BILL_PARTIAL: return "PARTIAL";
        case BILL_PAID:    return "PAID";
        default:           return "UNKNOWN";
    }
}

int strToBillStatus(const char *str, BillStatus *out) {
    if (!str || !out) return 0;
    if (equalsIgnoreCase(str, "UNPAID")) {
        *out = BILL_UNPAID;
        return 1;
    }
    if (equalsIgnoreCase(str, "PARTIAL")) {
        *out = BILL_PARTIAL;
        return 1;
    }
    if (equalsIgnoreCase(str, "PAID")) {
        *out = BILL_PAID;
        return 1;
    }
    return 0;
}

double roundCurrency(double value) {
    double rounded = floor(value * 100.0 + 0.5) / 100.0;
    if (fabs(rounded) < 0.005) {
        return 0.0;
    }
    return rounded;
}

/* ============================================================================
 * 6. STRING, DATE & MONTH UTILITIES
 * ============================================================================ */

void trimWhitespace(char *str) {
    size_t len;
    char *start;
    if (!str) return;
    start = str;
    while (*start && isspace((unsigned char)*start)) {
        start++;
    }
    if (start != str) {
        memmove(str, start, strlen(start) + 1);
    }
    len = strlen(str);
    while (len > 0 && isspace((unsigned char)str[len - 1])) {
        str[--len] = '\0';
    }
}

int equalsIgnoreCase(const char *a, const char *b) {
    if (!a || !b) return 0;
    while (*a && *b) {
        if (tolower((unsigned char)*a) != tolower((unsigned char)*b)) {
            return 0;
        }
        a++;
        b++;
    }
    return (*a == '\0' && *b == '\0');
}

int containsIgnoreCase(const char *haystack, const char *needle) {
    size_t nLen;
    if (!haystack || !needle) return 0;
    nLen = strlen(needle);
    if (nLen == 0) return 1;
    for (; *haystack; haystack++) {
        size_t i = 0;
        while (i < nLen && haystack[i] &&
               tolower((unsigned char)haystack[i]) == tolower((unsigned char)needle[i])) {
            i++;
        }
        if (i == nLen) return 1;
    }
    return 0;
}

int splitPipeFields(char *line, char *fields[], int maxFields) {
    int count = 0;
    char *p = line;
    if (!line || maxFields <= 0) return 0;
    while (count < maxFields) {
        fields[count++] = p;
        char *sep = strchr(p, '|');
        if (!sep) break;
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
    int year, month, day;
    if (!str || strlen(str) != 10) return 0;
    if (str[4] != '-' || str[7] != '-') return 0;
    for (int i = 0; i < 10; i++) {
        if (i == 4 || i == 7) continue;
        if (!isdigit((unsigned char)str[i])) return 0;
    }
    year = (str[0] - '0') * 1000 + (str[1] - '0') * 100 +
           (str[2] - '0') * 10 + (str[3] - '0');
    month = (str[5] - '0') * 10 + (str[6] - '0');
    day = (str[8] - '0') * 10 + (str[9] - '0');

    if (year < 1900 || year > 2100) return 0;
    if (month < 1 || month > 12) return 0;
    if (day < 1 || day > daysInMonth(year, month)) return 0;

    if (y) *y = year;
    if (m) *m = month;
    if (d) *d = day;
    return 1;
}

/* Howard Hinnant's civil-from-days / days-from-civil algorithm */
long dateToSerialDays(int y, int m, int d) {
    long yr = (long)y - (m <= 2 ? 1 : 0);
    long era = (yr >= 0 ? yr : yr - 399) / 400;
    long yoe = yr - era * 400;
    long doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
    long doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    return era * 146097 + doe - 719468;
}

void serialDaysToDate(long serial, int *y, int *m, int *d) {
    long z = serial + 719468;
    long era = (z >= 0 ? z : z - 146096) / 146097;
    long doe = z - era * 146097;
    long yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
    long yr = yoe + era * 400;
    long doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
    long mp = (5 * doy + 2) / 153;
    int day = (int)(doy - (153 * mp + 2) / 5 + 1);
    int month = (int)(mp + (mp < 10 ? 3 : -9));
    int year = (int)(yr + (month <= 2 ? 1 : 0));

    if (y) *y = year;
    if (m) *m = month;
    if (d) *d = day;
}

int addDaysToDate(const char *dateStr, int daysToAdd, char *outBuf, size_t outSize) {
    int y, m, d;
    if (!parseDate(dateStr, &y, &m, &d) || !outBuf || outSize < 11) {
        return 0;
    }
    long serial = dateToSerialDays(y, m, d) + daysToAdd;
    serialDaysToDate(serial, &y, &m, &d);
    snprintf(outBuf, outSize, "%04d-%02d-%02d", y, m, d);
    return 1;
}

int dateDiffDays(const char *fromDate, const char *toDate, long *outDays) {
    int y1, m1, d1, y2, m2, d2;
    if (!parseDate(fromDate, &y1, &m1, &d1) || !parseDate(toDate, &y2, &m2, &d2)) {
        return 0;
    }
    if (outDays) {
        *outDays = dateToSerialDays(y2, m2, d2) - dateToSerialDays(y1, m1, d1);
    }
    return 1;
}

int parseYearMonth(const char *str, int *y, int *m) {
    int year, month;
    if (!str || strlen(str) != 7) return 0;
    if (str[4] != '-') return 0;
    for (int i = 0; i < 7; i++) {
        if (i == 4) continue;
        if (!isdigit((unsigned char)str[i])) return 0;
    }
    year = (str[0] - '0') * 1000 + (str[1] - '0') * 100 +
           (str[2] - '0') * 10 + (str[3] - '0');
    month = (str[5] - '0') * 10 + (str[6] - '0');
    if (year < 1900 || year > 2100) return 0;
    if (month < 1 || month > 12) return 0;
    if (y) *y = year;
    if (m) *m = month;
    return 1;
}

int compareYearMonth(const char *ymA, const char *ymB) {
    int yA = 0, mA = 0, yB = 0, mB = 0;
    if (!parseYearMonth(ymA, &yA, &mA) || !parseYearMonth(ymB, &yB, &mB)) {
        return strcmp(ymA ? ymA : "", ymB ? ymB : "");
    }
    if (yA != yB) return (yA < yB) ? -1 : 1;
    if (mA != mB) return (mA < mB) ? -1 : 1;
    return 0;
}

void getCurrentDateStr(char *buf, size_t size) {
    time_t now = time(NULL);
    struct tm *tmInfo = localtime(&now);
    if (tmInfo) {
        snprintf(buf, size, "%04d-%02d-%02d",
                 tmInfo->tm_year + 1900, tmInfo->tm_mon + 1, tmInfo->tm_mday);
    } else {
        snprintf(buf, size, "2026-01-01");
    }
}

void getCurrentYearMonthStr(char *buf, size_t size) {
    time_t now = time(NULL);
    struct tm *tmInfo = localtime(&now);
    if (tmInfo) {
        snprintf(buf, size, "%04d-%02d", tmInfo->tm_year + 1900, tmInfo->tm_mon + 1);
    } else {
        snprintf(buf, size, "2026-01");
    }
}

int extractTrailingNumber(const char *id, const char *prefix) {
    size_t pLen;
    if (!id || !prefix) return -1;
    pLen = strlen(prefix);
    if (strlen(id) <= pLen) return -1;
    for (size_t i = 0; i < pLen; i++) {
        if (tolower((unsigned char)id[i]) != tolower((unsigned char)prefix[i])) {
            return -1;
        }
    }
    const char *numPart = id + pLen;
    for (size_t i = 0; numPart[i]; i++) {
        if (!isdigit((unsigned char)numPart[i])) return -1;
    }
    return atoi(numPart);
}

/* ============================================================================
 * 7. SAFE CONSOLE INPUT UTILITIES
 * ============================================================================ */

int readLine(char *buf, size_t size) {
    if (!buf || size == 0) return 0;
    if (fgets(buf, (int)size, stdin) == NULL) {
        buf[0] = '\0';
        return 0;
    }
    size_t len = strlen(buf);
    if (len > 0 && buf[len - 1] == '\n') {
        buf[len - 1] = '\0';
    } else {
        int ch;
        while ((ch = getchar()) != '\n' && ch != EOF) {
            /* Discard excess characters on the line */
        }
    }
    trimWhitespace(buf);
    return 1;
}

int readIntInRange(const char *prompt, int minVal, int maxVal) {
    char buf[128];
    while (1) {
        printf("%s", prompt);
        if (!readLine(buf, sizeof(buf))) {
            return -1; /* EOF */
        }
        if (buf[0] == '\0') {
            printf("  [Error] Input cannot be empty. Enter a number between %d and %d.\n",
                   minVal, maxVal);
            continue;
        }
        char *endPtr = NULL;
        long val = strtol(buf, &endPtr, 10);
        if (endPtr == buf || *endPtr != '\0') {
            printf("  [Error] Invalid integer. Please enter digits only.\n");
            continue;
        }
        if (val < minVal || val > maxVal) {
            printf("  [Error] Value must be between %d and %d.\n", minVal, maxVal);
            continue;
        }
        return (int)val;
    }
}

int readDoubleInRange(const char *prompt, double minVal, double maxVal, double *outVal) {
    char buf[128];
    while (1) {
        printf("%s", prompt);
        if (!readLine(buf, sizeof(buf))) {
            return 0; /* EOF */
        }
        if (buf[0] == '\0') {
            printf("  [Error] Input cannot be empty. Enter a number between %.2f and %.2f.\n",
                   minVal, maxVal);
            continue;
        }
        char *endPtr = NULL;
        double val = strtod(buf, &endPtr);
        if (endPtr == buf || *endPtr != '\0' || isnan(val) || isinf(val)) {
            printf("  [Error] Invalid numeric value. Please try again.\n");
            continue;
        }
        if (val < minVal || val > maxVal) {
            printf("  [Error] Value must be between %.2f and %.2f.\n", minVal, maxVal);
            continue;
        }
        if (outVal) *outVal = val;
        return 1;
    }
}

int readValidatedString(const char *prompt, char *out, size_t size, int allowEmpty) {
    char buf[LINE_BUF_SIZE];
    while (1) {
        printf("%s", prompt);
        if (!readLine(buf, sizeof(buf))) {
            return 0; /* EOF */
        }
        if (!allowEmpty && buf[0] == '\0') {
            printf("  [Error] This field cannot be empty.\n");
            continue;
        }
        if (strchr(buf, '|') != NULL) {
            printf("  [Error] The '|' character is reserved and not allowed.\n");
            continue;
        }
        if (strlen(buf) >= size) {
            printf("  [Error] Input too long (maximum %zu characters).\n", size - 1);
            continue;
        }
        strcpy(out, buf);
        return 1;
    }
}

int readValidatedPhone(const char *prompt, char *out, size_t size) {
    char buf[64];
    while (1) {
        printf("%s", prompt);
        if (!readLine(buf, sizeof(buf))) {
            return 0;
        }
        if (buf[0] == '\0') {
            printf("  [Error] Phone number cannot be empty.\n");
            continue;
        }
        int digits = 0;
        int valid = 1;
        for (size_t i = 0; buf[i]; i++) {
            unsigned char ch = (unsigned char)buf[i];
            if (isdigit(ch)) {
                digits++;
            } else if (ch != '+' && ch != '-' && ch != ' ') {
                valid = 0;
                break;
            }
        }
        if (!valid || digits < 7 || digits > 15 || strlen(buf) >= size) {
            printf("  [Error] Enter a valid phone number (7-15 digits; +, -, spaces allowed).\n");
            continue;
        }
        strcpy(out, buf);
        return 1;
    }
}

int readValidDate(const char *prompt, char *out, size_t size, const char *defaultDate) {
    char buf[64];
    while (1) {
        if (defaultDate && defaultDate[0] != '\0') {
            printf("%s [Enter for %s]: ", prompt, defaultDate);
        } else {
            printf("%s (YYYY-MM-DD): ", prompt);
        }
        if (!readLine(buf, sizeof(buf))) {
            return 0;
        }
        if (buf[0] == '\0' && defaultDate && defaultDate[0] != '\0') {
            snprintf(out, size, "%s", defaultDate);
            return 1;
        }
        if (!parseDate(buf, NULL, NULL, NULL)) {
            printf("  [Error] Invalid date. Use strict YYYY-MM-DD format (e.g., 2026-12-07).\n");
            continue;
        }
        snprintf(out, size, "%s", buf);
        return 1;
    }
}

int readValidYearMonth(const char *prompt, char *out, size_t size, const char *defaultYM) {
    char buf[64];
    while (1) {
        if (defaultYM && defaultYM[0] != '\0') {
            printf("%s [Enter for %s]: ", prompt, defaultYM);
        } else {
            printf("%s (YYYY-MM): ", prompt);
        }
        if (!readLine(buf, sizeof(buf))) {
            return 0;
        }
        if (buf[0] == '\0' && defaultYM && defaultYM[0] != '\0') {
            snprintf(out, size, "%s", defaultYM);
            return 1;
        }
        if (!parseYearMonth(buf, NULL, NULL)) {
            printf("  [Error] Invalid billing month. Use strict YYYY-MM format (e.g., 2026-12).\n");
            continue;
        }
        snprintf(out, size, "%s", buf);
        return 1;
    }
}

int readYesNo(const char *prompt) {
    char buf[32];
    while (1) {
        printf("%s (Y/N): ", prompt);
        if (!readLine(buf, sizeof(buf))) {
            return 0;
        }
        if (equalsIgnoreCase(buf, "Y") || equalsIgnoreCase(buf, "YES")) {
            return 1;
        }
        if (equalsIgnoreCase(buf, "N") || equalsIgnoreCase(buf, "NO")) {
            return 0;
        }
        printf("  [Error] Please enter Y or N.\n");
    }
}

void pauseForEnter(void) {
    char dummy[16];
    printf("\nPress Enter to return to the main menu...");
    readLine(dummy, sizeof(dummy));
}

/* ============================================================================
 * 8. TARIFF CALCULATION & BUSINESS RULE HELPERS
 * ============================================================================ */

/*
 * Progressive Electricity Tariff:
 *   Band 1: First 30 units (1 - 30)   @ Rs. 10.00 / unit
 *   Band 2: Next  60 units (31 - 90)  @ Rs. 15.00 / unit
 *   Band 3: Above 90 units (> 90)     @ Rs. 25.00 / unit
 */
TariffBreakdown calculateElectricityTariff(double units) {
    TariffBreakdown tb;
    memset(&tb, 0, sizeof(tb));
    if (units <= 0.0) {
        return tb;
    }

    tb.band1Units = (units > ELEC_BAND1_LIMIT) ? ELEC_BAND1_LIMIT : units;
    double rem1 = units - tb.band1Units;
    tb.band2Units = (rem1 > ELEC_BAND2_LIMIT) ? ELEC_BAND2_LIMIT : rem1;
    tb.band3Units = rem1 - tb.band2Units;

    tb.band1Charge = roundCurrency(tb.band1Units * ELEC_BAND1_RATE);
    tb.band2Charge = roundCurrency(tb.band2Units * ELEC_BAND2_RATE);
    tb.band3Charge = roundCurrency(tb.band3Units * ELEC_BAND3_RATE);
    tb.totalCharge = roundCurrency(tb.band1Charge + tb.band2Charge + tb.band3Charge);
    return tb;
}

/*
 * Progressive Water Tariff:
 *   Band 1: First 10 units (1 - 10)   @ Rs. 20.00 / unit
 *   Band 2: Next  20 units (11 - 30)  @ Rs. 30.00 / unit
 *   Band 3: Above 30 units (> 30)     @ Rs. 50.00 / unit
 */
TariffBreakdown calculateWaterTariff(double units) {
    TariffBreakdown tb;
    memset(&tb, 0, sizeof(tb));
    if (units <= 0.0) {
        return tb;
    }

    tb.band1Units = (units > WATER_BAND1_LIMIT) ? WATER_BAND1_LIMIT : units;
    double rem1 = units - tb.band1Units;
    tb.band2Units = (rem1 > WATER_BAND2_LIMIT) ? WATER_BAND2_LIMIT : rem1;
    tb.band3Units = rem1 - tb.band2Units;

    tb.band1Charge = roundCurrency(tb.band1Units * WATER_BAND1_RATE);
    tb.band2Charge = roundCurrency(tb.band2Units * WATER_BAND2_RATE);
    tb.band3Charge = roundCurrency(tb.band3Units * WATER_BAND3_RATE);
    tb.totalCharge = roundCurrency(tb.band1Charge + tb.band2Charge + tb.band3Charge);
    return tb;
}

int findCustomerByAccount(const char *accountNo) {
    for (int i = 0; i < customerCount; i++) {
        if (equalsIgnoreCase(customers[i].accountNo, accountNo)) {
            return i;
        }
    }
    return -1;
}

int findElecReadingByAccountMonth(const char *accountNo, const char *billingMonth) {
    for (int i = 0; i < elecReadingCount; i++) {
        if (equalsIgnoreCase(elecReadings[i].accountNo, accountNo) &&
            strcmp(elecReadings[i].billingMonth, billingMonth) == 0) {
            return i;
        }
    }
    return -1;
}

int findWaterReadingByAccountMonth(const char *accountNo, const char *billingMonth) {
    for (int i = 0; i < waterReadingCount; i++) {
        if (equalsIgnoreCase(waterReadings[i].accountNo, accountNo) &&
            strcmp(waterReadings[i].billingMonth, billingMonth) == 0) {
            return i;
        }
    }
    return -1;
}

int findBillById(const char *billId) {
    for (int i = 0; i < billCount; i++) {
        if (equalsIgnoreCase(bills[i].billId, billId)) {
            return i;
        }
    }
    return -1;
}

int findBillByAccountMonth(const char *accountNo, const char *billingMonth) {
    for (int i = 0; i < billCount; i++) {
        if (equalsIgnoreCase(bills[i].accountNo, accountNo) &&
            strcmp(bills[i].billingMonth, billingMonth) == 0) {
            return i;
        }
    }
    return -1;
}

int getLatestElecReadingIndex(const char *accountNo) {
    int latestIdx = -1;
    for (int i = 0; i < elecReadingCount; i++) {
        if (equalsIgnoreCase(elecReadings[i].accountNo, accountNo)) {
            if (latestIdx == -1 ||
                compareYearMonth(elecReadings[i].billingMonth,
                                 elecReadings[latestIdx].billingMonth) >= 0) {
                latestIdx = i;
            }
        }
    }
    return latestIdx;
}

int getLatestWaterReadingIndex(const char *accountNo) {
    int latestIdx = -1;
    for (int i = 0; i < waterReadingCount; i++) {
        if (equalsIgnoreCase(waterReadings[i].accountNo, accountNo)) {
            if (latestIdx == -1 ||
                compareYearMonth(waterReadings[i].billingMonth,
                                 waterReadings[latestIdx].billingMonth) >= 0) {
                latestIdx = i;
            }
        }
    }
    return latestIdx;
}

int isBillOverdue(const MonthlyBill *bill, const char *refDate, long *daysOverdueOut) {
    long diff = 0;
    if (daysOverdueOut) *daysOverdueOut = 0;
    if (!bill || bill->status == BILL_PAID || bill->outstandingBalance <= MONEY_EPSILON) {
        return 0;
    }
    if (!dateDiffDays(bill->dueDate, refDate, &diff)) {
        return 0;
    }
    if (diff > 0) {
        if (daysOverdueOut) *daysOverdueOut = diff;
        return 1;
    }
    return 0;
}

double getCustomerTotalOutstanding(const char *accountNo) {
    double total = 0.0;
    for (int i = 0; i < billCount; i++) {
        if (equalsIgnoreCase(bills[i].accountNo, accountNo) &&
            bills[i].status != BILL_PAID) {
            total += bills[i].outstandingBalance;
        }
    }
    return roundCurrency(total);
}

/* ============================================================================
 * 9. FILE LOADING & SAVING FUNCTIONS
 * ============================================================================ */

int fileNeedsHeader(const char *filename) {
    FILE *fp = fopen(filename, "r");
    if (!fp) return 1;
    int ch = fgetc(fp);
    fclose(fp);
    return (ch == EOF);
}

void loadCustomers(void) {
    FILE *fp = fopen(FILE_CUSTOMERS, "r");
    if (!fp) return;

    char line[LINE_BUF_SIZE];
    while (fgets(line, sizeof(line), fp) && customerCount < MAX_CUSTOMERS) {
        trimWhitespace(line);
        if (line[0] == '\0' || line[0] == '#') continue;

        char *fields[12];
        int n = splitPipeFields(line, fields, 12);
        if (n < 10) continue;

        Customer c;
        memset(&c, 0, sizeof(c));
        CustomerCategory cat;
        if (!strToCategory(fields[2], &cat)) continue;

        snprintf(c.accountNo, sizeof(c.accountNo), "%s", fields[0]);
        snprintf(c.name, sizeof(c.name), "%s", fields[1]);
        c.category = cat;
        snprintf(c.address, sizeof(c.address), "%s", fields[3]);
        snprintf(c.phone, sizeof(c.phone), "%s", fields[4]);
        snprintf(c.elecMeterNo, sizeof(c.elecMeterNo), "%s", fields[5]);
        snprintf(c.waterMeterNo, sizeof(c.waterMeterNo), "%s", fields[6]);
        c.lastElecReading = atof(fields[7]);
        c.lastWaterReading = atof(fields[8]);
        snprintf(c.registeredDate, sizeof(c.registeredDate), "%s", fields[9]);

        if (c.lastElecReading < 0.0) c.lastElecReading = 0.0;
        if (c.lastWaterReading < 0.0) c.lastWaterReading = 0.0;

        customers[customerCount++] = c;

        int seq = extractTrailingNumber(c.accountNo, "ACC");
        if (seq >= nextAccountSeq) {
            nextAccountSeq = seq + 1;
        }
    }
    fclose(fp);
}

static void loadMeterReadingsFromFile(const char *filename,
                                      MeterReading *arr,
                                      int *count,
                                      const char *idPrefix,
                                      int *nextSeq) {
    FILE *fp = fopen(filename, "r");
    if (!fp) return;

    char line[LINE_BUF_SIZE];
    while (fgets(line, sizeof(line), fp) && *count < MAX_READINGS) {
        trimWhitespace(line);
        if (line[0] == '\0' || line[0] == '#') continue;

        char *fields[10];
        int n = splitPipeFields(line, fields, 10);
        if (n < 7) continue;

        MeterReading r;
        memset(&r, 0, sizeof(r));
        snprintf(r.readingId, sizeof(r.readingId), "%s", fields[0]);
        snprintf(r.accountNo, sizeof(r.accountNo), "%s", fields[1]);
        snprintf(r.billingMonth, sizeof(r.billingMonth), "%s", fields[2]);
        snprintf(r.readingDate, sizeof(r.readingDate), "%s", fields[3]);
        r.prevReading = atof(fields[4]);
        r.currReading = atof(fields[5]);
        r.unitsConsumed = atof(fields[6]);

        arr[(*count)++] = r;

        int seq = extractTrailingNumber(r.readingId, idPrefix);
        if (seq >= *nextSeq) {
            *nextSeq = seq + 1;
        }
    }
    fclose(fp);
}

void loadElectricityReadings(void) {
    loadMeterReadingsFromFile(FILE_ELECTRICITY, elecReadings, &elecReadingCount,
                              "EL", &nextElecReadSeq);
}

void loadWaterReadings(void) {
    loadMeterReadingsFromFile(FILE_WATER, waterReadings, &waterReadingCount,
                              "WT", &nextWaterReadSeq);
}

void loadBills(void) {
    FILE *fp = fopen(FILE_BILLS, "r");
    if (!fp) return;

    char line[LINE_BUF_SIZE];
    while (fgets(line, sizeof(line), fp) && billCount < MAX_BILLS) {
        trimWhitespace(line);
        if (line[0] == '\0' || line[0] == '#') continue;

        char *fields[20];
        int n = splitPipeFields(line, fields, 20);
        if (n < 18) continue;

        MonthlyBill b;
        memset(&b, 0, sizeof(b));
        CustomerCategory cat;
        BillStatus st;
        if (!strToCategory(fields[2], &cat)) continue;
        if (!strToBillStatus(fields[17], &st)) continue;

        snprintf(b.billId, sizeof(b.billId), "%s", fields[0]);
        snprintf(b.accountNo, sizeof(b.accountNo), "%s", fields[1]);
        b.category = cat;
        snprintf(b.billingMonth, sizeof(b.billingMonth), "%s", fields[3]);
        snprintf(b.billDate, sizeof(b.billDate), "%s", fields[4]);
        snprintf(b.dueDate, sizeof(b.dueDate), "%s", fields[5]);
        b.elecUnits = atof(fields[6]);
        b.waterUnits = atof(fields[7]);
        b.elecCharge = atof(fields[8]);
        b.waterCharge = atof(fields[9]);
        b.fixedCharge = atof(fields[10]);
        b.grossAmount = atof(fields[11]);
        b.discountRate = atof(fields[12]);
        b.discountAmount = atof(fields[13]);
        b.totalBill = atof(fields[14]);
        b.paidAmount = atof(fields[15]);
        b.outstandingBalance = atof(fields[16]);
        b.status = st;

        bills[billCount++] = b;

        int seq = extractTrailingNumber(b.billId, "BILL");
        if (seq >= nextBillSeq) {
            nextBillSeq = seq + 1;
        }
    }
    fclose(fp);
}

void loadPayments(void) {
    FILE *fp = fopen(FILE_PAYMENTS, "r");
    if (!fp) return;

    char line[LINE_BUF_SIZE];
    while (fgets(line, sizeof(line), fp) && paymentCount < MAX_PAYMENTS) {
        trimWhitespace(line);
        if (line[0] == '\0' || line[0] == '#') continue;

        char *fields[12];
        int n = splitPipeFields(line, fields, 12);
        if (n < 9) continue;

        PaymentRecord p;
        memset(&p, 0, sizeof(p));
        snprintf(p.paymentId, sizeof(p.paymentId), "%s", fields[0]);
        snprintf(p.billId, sizeof(p.billId), "%s", fields[1]);
        snprintf(p.accountNo, sizeof(p.accountNo), "%s", fields[2]);
        snprintf(p.billingMonth, sizeof(p.billingMonth), "%s", fields[3]);
        snprintf(p.paymentDate, sizeof(p.paymentDate), "%s", fields[4]);
        p.amountPaid = atof(fields[5]);
        p.balanceAfter = atof(fields[6]);
        snprintf(p.method, sizeof(p.method), "%s", fields[7]);
        snprintf(p.reference, sizeof(p.reference), "%s", fields[8]);

        payments[paymentCount++] = p;

        int seq = extractTrailingNumber(p.paymentId, "PAY");
        if (seq >= nextPaymentSeq) {
            nextPaymentSeq = seq + 1;
        }
    }
    fclose(fp);
}

void loadAllData(void) {
    customerCount = 0;
    elecReadingCount = 0;
    waterReadingCount = 0;
    billCount = 0;
    paymentCount = 0;

    loadCustomers();
    loadElectricityReadings();
    loadWaterReadings();
    loadBills();
    loadPayments();

    /* Synchronize customer latest meter readings with historical reading logs */
    for (int i = 0; i < customerCount; i++) {
        int eIdx = getLatestElecReadingIndex(customers[i].accountNo);
        if (eIdx != -1 && elecReadings[eIdx].currReading > customers[i].lastElecReading) {
            customers[i].lastElecReading = elecReadings[eIdx].currReading;
        }
        int wIdx = getLatestWaterReadingIndex(customers[i].accountNo);
        if (wIdx != -1 && waterReadings[wIdx].currReading > customers[i].lastWaterReading) {
            customers[i].lastWaterReading = waterReadings[wIdx].currReading;
        }
    }
}

int saveCustomers(void) {
    const char *tmpFile = "customers.tmp";
    FILE *fp = fopen(tmpFile, "w");
    if (!fp) {
        printf("  [Error] Unable to open %s for writing.\n", tmpFile);
        return 0;
    }

    fprintf(fp, "# AccountNo|Name|Category|Address|Phone|ElecMeterNo|WaterMeterNo|LastElecReading|LastWaterReading|RegisteredDate\n");
    for (int i = 0; i < customerCount; i++) {
        const Customer *c = &customers[i];
        fprintf(fp, "%s|%s|%s|%s|%s|%s|%s|%.2f|%.2f|%s\n",
                c->accountNo, c->name, categoryToStr(c->category),
                c->address, c->phone, c->elecMeterNo, c->waterMeterNo,
                c->lastElecReading, c->lastWaterReading, c->registeredDate);
    }

    int err = ferror(fp);
    if (fclose(fp) != 0 || err) {
        remove(tmpFile);
        printf("  [Error] Failed while saving %s.\n", FILE_CUSTOMERS);
        return 0;
    }
    remove(FILE_CUSTOMERS);
    if (rename(tmpFile, FILE_CUSTOMERS) != 0) {
        printf("  [Error] Failed to replace %s.\n", FILE_CUSTOMERS);
        return 0;
    }
    return 1;
}

int saveBills(void) {
    const char *tmpFile = "bills.tmp";
    FILE *fp = fopen(tmpFile, "w");
    if (!fp) {
        printf("  [Error] Unable to open %s for writing.\n", tmpFile);
        return 0;
    }

    fprintf(fp, "# BillID|AccountNo|Category|BillingMonth|BillDate|DueDate|ElecUnits|WaterUnits|ElecCharge|WaterCharge|FixedCharge|GrossAmount|DiscountRate|DiscountAmount|TotalBill|PaidAmount|OutstandingBalance|Status\n");
    for (int i = 0; i < billCount; i++) {
        const MonthlyBill *b = &bills[i];
        fprintf(fp, "%s|%s|%s|%s|%s|%s|%.2f|%.2f|%.2f|%.2f|%.2f|%.2f|%.2f|%.2f|%.2f|%.2f|%.2f|%s\n",
                b->billId, b->accountNo, categoryToStr(b->category),
                b->billingMonth, b->billDate, b->dueDate,
                b->elecUnits, b->waterUnits,
                b->elecCharge, b->waterCharge, b->fixedCharge,
                b->grossAmount, b->discountRate, b->discountAmount,
                b->totalBill, b->paidAmount, b->outstandingBalance,
                billStatusToStr(b->status));
    }

    int err = ferror(fp);
    if (fclose(fp) != 0 || err) {
        remove(tmpFile);
        printf("  [Error] Failed while saving %s.\n", FILE_BILLS);
        return 0;
    }
    remove(FILE_BILLS);
    if (rename(tmpFile, FILE_BILLS) != 0) {
        printf("  [Error] Failed to replace %s.\n", FILE_BILLS);
        return 0;
    }
    return 1;
}

static int appendMeterReadingToFile(const char *filename, const MeterReading *rec) {
    int needHeader = fileNeedsHeader(filename);
    FILE *fp = fopen(filename, "a");
    if (!fp) {
        printf("  [Error] Unable to open %s for appending.\n", filename);
        return 0;
    }
    if (needHeader) {
        fprintf(fp, "# ReadingID|AccountNo|BillingMonth|ReadingDate|PrevReading|CurrReading|UnitsConsumed\n");
    }
    fprintf(fp, "%s|%s|%s|%s|%.2f|%.2f|%.2f\n",
            rec->readingId, rec->accountNo, rec->billingMonth, rec->readingDate,
            rec->prevReading, rec->currReading, rec->unitsConsumed);

    int err = ferror(fp);
    if (fclose(fp) != 0 || err) {
        printf("  [Error] Failed while appending to %s.\n", filename);
        return 0;
    }
    return 1;
}

int appendElectricityReading(const MeterReading *rec) {
    return appendMeterReadingToFile(FILE_ELECTRICITY, rec);
}

int appendWaterReading(const MeterReading *rec) {
    return appendMeterReadingToFile(FILE_WATER, rec);
}

int appendBillRecord(const MonthlyBill *b) {
    int needHeader = fileNeedsHeader(FILE_BILLS);
    FILE *fp = fopen(FILE_BILLS, "a");
    if (!fp) {
        printf("  [Error] Unable to open %s for appending.\n", FILE_BILLS);
        return 0;
    }
    if (needHeader) {
        fprintf(fp, "# BillID|AccountNo|Category|BillingMonth|BillDate|DueDate|ElecUnits|WaterUnits|ElecCharge|WaterCharge|FixedCharge|GrossAmount|DiscountRate|DiscountAmount|TotalBill|PaidAmount|OutstandingBalance|Status\n");
    }
    fprintf(fp, "%s|%s|%s|%s|%s|%s|%.2f|%.2f|%.2f|%.2f|%.2f|%.2f|%.2f|%.2f|%.2f|%.2f|%.2f|%s\n",
            b->billId, b->accountNo, categoryToStr(b->category),
            b->billingMonth, b->billDate, b->dueDate,
            b->elecUnits, b->waterUnits,
            b->elecCharge, b->waterCharge, b->fixedCharge,
            b->grossAmount, b->discountRate, b->discountAmount,
            b->totalBill, b->paidAmount, b->outstandingBalance,
            billStatusToStr(b->status));

    int err = ferror(fp);
    if (fclose(fp) != 0 || err) {
        printf("  [Error] Failed while appending to %s.\n", FILE_BILLS);
        return 0;
    }
    return 1;
}

int appendPaymentRecord(const PaymentRecord *p) {
    int needHeader = fileNeedsHeader(FILE_PAYMENTS);
    FILE *fp = fopen(FILE_PAYMENTS, "a");
    if (!fp) {
        printf("  [Error] Unable to open %s for appending.\n", FILE_PAYMENTS);
        return 0;
    }
    if (needHeader) {
        fprintf(fp, "# PaymentID|BillID|AccountNo|BillingMonth|PaymentDate|AmountPaid|BalanceAfter|Method|Reference\n");
    }
    fprintf(fp, "%s|%s|%s|%s|%s|%.2f|%.2f|%s|%s\n",
            p->paymentId, p->billId, p->accountNo, p->billingMonth,
            p->paymentDate, p->amountPaid, p->balanceAfter,
            p->method, p->reference);

    int err = ferror(fp);
    if (fclose(fp) != 0 || err) {
        printf("  [Error] Failed while appending to %s.\n", FILE_PAYMENTS);
        return 0;
    }
    return 1;
}

void saveAllStateData(void) {
    /*
     * Save mutable state files (customers.txt & bills.txt) atomically.
     * Historical append-only logs (electricity.txt, water.txt, payments.txt)
     * are preserved untouched.
     */
    saveCustomers();
    if (billCount > 0) {
        saveBills();
    }
}

/* ============================================================================
 * 10. DISPLAY HELPERS
 * ============================================================================ */

void printDivider(char ch, int width) {
    for (int i = 0; i < width; i++) {
        putchar(ch);
    }
    putchar('\n');
}

void displayTariffAndCategoryTable(void) {
    printf("\n--- Progressive Utility Tariff Rates ---\n");
    printf("  Electricity : First %.0f units @ Rs. %.2f | Next %.0f units (31-90) @ Rs. %.2f | Above 90 @ Rs. %.2f\n",
           ELEC_BAND1_LIMIT, ELEC_BAND1_RATE,
           ELEC_BAND2_LIMIT, ELEC_BAND2_RATE,
           ELEC_BAND3_RATE);
    printf("  Water       : First %.0f units @ Rs. %.2f | Next %.0f units (11-30) @ Rs. %.2f | Above 30 @ Rs. %.2f\n",
           WATER_BAND1_LIMIT, WATER_BAND1_RATE,
           WATER_BAND2_LIMIT, WATER_BAND2_RATE,
           WATER_BAND3_RATE);

    printf("\n--- Customer Categories, Fixed Monthly Charges & Discounts ---\n");
    printf("  %-4s %-14s %20s %12s\n", "No.", "Category", "Fixed Charge (Rs.)", "Discount");
    printDivider('-', 56);
    for (int i = 0; i < NUM_CUSTOMER_CATEGORIES; i++) {
        CustomerCategory cat = (CustomerCategory)i;
        printf("  %-4d %-14s %20.2f %11.0f%%\n",
               i + 1, categoryToStr(cat),
               getCategoryFixedCharge(cat),
               getCategoryDiscountRate(cat));
    }
}

void displayCustomerSummaryTable(void) {
    if (customerCount == 0) {
        printf("\n  No customers registered yet.\n");
        return;
    }
    printf("\n%-10s %-22s %-12s %-14s %10s %10s %13s\n",
           "Account", "Customer Name", "Category", "Phone",
           "Last Elec", "Last Water", "Outstanding");
    printDivider('-', 97);
    for (int i = 0; i < customerCount; i++) {
        const Customer *c = &customers[i];
        double outBal = getCustomerTotalOutstanding(c->accountNo);
        printf("%-10s %-22.22s %-12s %-14.14s %10.2f %10.2f %13.2f\n",
               c->accountNo, c->name, categoryToStr(c->category), c->phone,
               c->lastElecReading, c->lastWaterReading, outBal);
    }
}

void printDetailedBill(const MonthlyBill *bill, const char *refDate) {
    int cIdx = findCustomerByAccount(bill->accountNo);
    const char *custName = (cIdx != -1) ? customers[cIdx].name : "Unknown Customer";
    const char *custAddr = (cIdx != -1) ? customers[cIdx].address : "-";
    const char *elecMeter = (cIdx != -1) ? customers[cIdx].elecMeterNo : "-";
    const char *waterMeter = (cIdx != -1) ? customers[cIdx].waterMeterNo : "-";

    TariffBreakdown elecTb = calculateElectricityTariff(bill->elecUnits);
    TariffBreakdown waterTb = calculateWaterTariff(bill->waterUnits);

    long daysOverdue = 0;
    int overdue = (refDate && refDate[0] != '\0') ? isBillOverdue(bill, refDate, &daysOverdue) : 0;

    printf("\n");
    printDivider('=', 74);
    printf("              COMBINED ELECTRICITY & WATER MONTHLY BILL\n");
    printDivider('=', 74);
    printf("  Bill ID        : %-18s  Billing Month : %s\n", bill->billId, bill->billingMonth);
    printf("  Bill Date      : %-18s  Due Date      : %s\n", bill->billDate, bill->dueDate);
    printf("  Account No.    : %-18s  Category      : %s\n",
           bill->accountNo, categoryToStr(bill->category));
    printf("  Customer Name  : %s\n", custName);
    printf("  Address        : %s\n", custAddr);
    printf("  Elec Meter No. : %-18s  Water Meter   : %s\n", elecMeter, waterMeter);
    printDivider('-', 74);

    printf("  1. ELECTRICITY CHARGES (Total Consumption: %.2f units)\n", bill->elecUnits);
    printf("     Band 1 (First 30 units  @ Rs. %5.2f) : %8.2f x %5.2f = Rs. %10.2f\n",
           ELEC_BAND1_RATE, elecTb.band1Units, ELEC_BAND1_RATE, elecTb.band1Charge);
    printf("     Band 2 (Next  60 units  @ Rs. %5.2f) : %8.2f x %5.2f = Rs. %10.2f\n",
           ELEC_BAND2_RATE, elecTb.band2Units, ELEC_BAND2_RATE, elecTb.band2Charge);
    printf("     Band 3 (Above 90 units  @ Rs. %5.2f) : %8.2f x %5.2f = Rs. %10.2f\n",
           ELEC_BAND3_RATE, elecTb.band3Units, ELEC_BAND3_RATE, elecTb.band3Charge);
    printf("     Electricity Subtotal                                  = Rs. %10.2f\n",
           bill->elecCharge);

    printDivider('-', 74);
    printf("  2. WATER CHARGES (Total Consumption: %.2f units)\n", bill->waterUnits);
    printf("     Band 1 (First 10 units  @ Rs. %5.2f) : %8.2f x %5.2f = Rs. %10.2f\n",
           WATER_BAND1_RATE, waterTb.band1Units, WATER_BAND1_RATE, waterTb.band1Charge);
    printf("     Band 2 (Next  20 units  @ Rs. %5.2f) : %8.2f x %5.2f = Rs. %10.2f\n",
           WATER_BAND2_RATE, waterTb.band2Units, WATER_BAND2_RATE, waterTb.band2Charge);
    printf("     Band 3 (Above 30 units  @ Rs. %5.2f) : %8.2f x %5.2f = Rs. %10.2f\n",
           WATER_BAND3_RATE, waterTb.band3Units, WATER_BAND3_RATE, waterTb.band3Charge);
    printf("     Water Subtotal                                        = Rs. %10.2f\n",
           bill->waterCharge);

    printDivider('-', 74);
    printf("  3. BILL SUMMARY\n");
    printf("     Electricity Charges                                   : Rs. %10.2f\n", bill->elecCharge);
    printf("     Water Charges                                         : Rs. %10.2f\n", bill->waterCharge);
    printf("     Fixed Monthly Charge (%-10s)                     : Rs. %10.2f\n",
           categoryToStr(bill->category), bill->fixedCharge);
    printf("     Gross Amount                                          : Rs. %10.2f\n", bill->grossAmount);
    printf("     Category Discount (%4.1f%%)                             : Rs. -%9.2f\n",
           bill->discountRate, bill->discountAmount);
    printDivider('-', 74);
    printf("     TOTAL MONTHLY BILL                                    : Rs. %10.2f\n", bill->totalBill);
    printf("     Amount Paid to Date                                   : Rs. %10.2f\n", bill->paidAmount);
    printf("     OUTSTANDING BALANCE                                   : Rs. %10.2f\n",
           bill->outstandingBalance);
    if (overdue) {
        printf("     Status                                                : %s (OVERDUE by %ld days)\n",
               billStatusToStr(bill->status), daysOverdue);
    } else {
        printf("     Status                                                : %s\n",
               billStatusToStr(bill->status));
    }
    printDivider('=', 74);
}

void printPaymentReceipt(const PaymentRecord *pay, const MonthlyBill *bill, const Customer *cust) {
    printf("\n");
    printDivider('=', 66);
    printf("                   UTILITY PAYMENT RECEIPT\n");
    printDivider('=', 66);
    printf("  Payment ID      : %s\n", pay->paymentId);
    printf("  Payment Date    : %s\n", pay->paymentDate);
    printf("  Account No.     : %s\n", pay->accountNo);
    printf("  Customer Name   : %s (%s)\n",
           cust ? cust->name : "Unknown",
           cust ? categoryToStr(cust->category) : "-");
    printf("  Bill ID         : %s (Month: %s)\n", pay->billId, pay->billingMonth);
    printf("  Payment Method  : %s\n", pay->method);
    printf("  Reference       : %s\n", pay->reference[0] ? pay->reference : "-");
    printDivider('-', 66);
    printf("  Total Bill Amount      : Rs. %10.2f\n", bill ? bill->totalBill : 0.0);
    printf("  Amount Paid Now        : Rs. %10.2f\n", pay->amountPaid);
    printf("  Total Paid on Bill     : Rs. %10.2f\n", bill ? bill->paidAmount : pay->amountPaid);
    printf("  Remaining Balance      : Rs. %10.2f\n", pay->balanceAfter);
    printf("  Bill Status            : %s\n", bill ? billStatusToStr(bill->status) : "-");
    printDivider('=', 66);
}

void printReadingRecord(const char *utilityName, const MeterReading *rec, const Customer *cust) {
    printf("\n  [%s Reading Recorded]\n", utilityName);
    printf("  Reading ID     : %s\n", rec->readingId);
    printf("  Account No.    : %s (%s)\n", rec->accountNo, cust ? cust->name : "Unknown");
    printf("  Billing Month  : %s  | Reading Date: %s\n", rec->billingMonth, rec->readingDate);
    printf("  Previous Read  : %.2f\n", rec->prevReading);
    printf("  Current Read   : %.2f\n", rec->currReading);
    printf("  Units Consumed : %.2f units\n", rec->unitsConsumed);
}

/* ============================================================================
 * 11. CORE MENU OPERATIONS
 * ============================================================================ */

void displayMainMenu(void) {
    printf("\n");
    printf("UTILITY BILLING MANAGEMENT SYSTEM\n");
    printf("=================================\n\n");
    printf("1. Register Customer\n");
    printf("2. Record Electricity Reading\n");
    printf("3. Record Water Reading\n");
    printf("4. Generate Monthly Bill\n");
    printf("5. View Customer Bill\n");
    printf("6. Make Payment\n");
    printf("7. View Payment History\n");
    printf("8. View Outstanding Bills\n");
    printf("9. View Monthly Statistics\n");
    printf("10. Exit\n");
}

/* --- Option 1: Register Customer & Generate Account Number --- */
void registerCustomer(void) {
    if (customerCount >= MAX_CUSTOMERS) {
        printf("\n  [Error] Maximum customer capacity (%d) reached.\n", MAX_CUSTOMERS);
        return;
    }

    printf("\n--- Register New Utility Customer ---\n");
    displayTariffAndCategoryTable();

    Customer c;
    memset(&c, 0, sizeof(c));

    /* Auto-generate unique customer account number */
    char autoAcc[20];
    do {
        snprintf(autoAcc, sizeof(autoAcc), "ACC%04d", nextAccountSeq++);
    } while (findCustomerByAccount(autoAcc) != -1);

    snprintf(c.accountNo, sizeof(c.accountNo), "%s", autoAcc);
    printf("\n  Generated Account Number: %s\n", c.accountNo);

    if (!readValidatedString("  Customer Full Name       : ", c.name, sizeof(c.name), 0)) return;

    int catChoice = readIntInRange("  Select Category (1=Domestic, 2=Commercial, 3=Industrial, 4=Government): ",
                                   1, NUM_CUSTOMER_CATEGORIES);
    if (catChoice == -1) return;
    c.category = (CustomerCategory)(catChoice - 1);

    if (!readValidatedString("  Service Address          : ", c.address, sizeof(c.address), 0)) return;
    if (!readValidatedPhone("  Contact Phone            : ", c.phone, sizeof(c.phone))) return;

    /* Default meter serial numbers derived from account sequence */
    int accNum = extractTrailingNumber(c.accountNo, "ACC");
    if (accNum < 0) accNum = customerCount + 1001;

    char defaultElecMeter[24];
    char defaultWaterMeter[24];
    snprintf(defaultElecMeter, sizeof(defaultElecMeter), "EM-%04d", accNum);
    snprintf(defaultWaterMeter, sizeof(defaultWaterMeter), "WM-%04d", accNum);

    char inputBuf[24];
    printf("  Electricity Meter No. [Enter for %s]: ", defaultElecMeter);
    if (!readValidatedString("", inputBuf, sizeof(inputBuf), 1)) return;
    snprintf(c.elecMeterNo, sizeof(c.elecMeterNo), "%s",
             inputBuf[0] ? inputBuf : defaultElecMeter);

    printf("  Water Meter No.       [Enter for %s]: ", defaultWaterMeter);
    if (!readValidatedString("", inputBuf, sizeof(inputBuf), 1)) return;
    snprintf(c.waterMeterNo, sizeof(c.waterMeterNo), "%s",
             inputBuf[0] ? inputBuf : defaultWaterMeter);

    if (!readDoubleInRange("  Initial Electricity Meter Reading (>= 0): ",
                           0.0, 10000000.0, &c.lastElecReading)) return;
    if (!readDoubleInRange("  Initial Water Meter Reading       (>= 0): ",
                           0.0, 10000000.0, &c.lastWaterReading)) return;

    char today[12];
    getCurrentDateStr(today, sizeof(today));
    if (!readValidDate("  Registration Date", c.registeredDate, sizeof(c.registeredDate), today)) {
        return;
    }

    customers[customerCount++] = c;
    if (saveCustomers()) {
        printf("\n  [Success] Customer registered and saved to %s.\n", FILE_CUSTOMERS);
        printf("            Account No.  : %s\n", c.accountNo);
        printf("            Customer     : %s (%s)\n", c.name, categoryToStr(c.category));
        printf("            Fixed Charge : Rs. %.2f | Discount: %.0f%%\n",
               getCategoryFixedCharge(c.category), getCategoryDiscountRate(c.category));
        printf("            Meters       : Elec=%s (%.2f) | Water=%s (%.2f)\n",
               c.elecMeterNo, c.lastElecReading, c.waterMeterNo, c.lastWaterReading);
    }
}

/* --- Option 2: Record Monthly Electricity Meter Reading --- */
void recordElectricityReading(void) {
    if (customerCount == 0) {
        printf("\n  [Notice] No customers registered yet. Register a customer first (Option 1).\n");
        return;
    }
    if (elecReadingCount >= MAX_READINGS) {
        printf("\n  [Error] Maximum electricity reading capacity (%d) reached.\n", MAX_READINGS);
        return;
    }

    printf("\n--- Record Monthly Electricity Meter Reading ---\n");
    displayCustomerSummaryTable();

    char accountNo[20];
    if (!readValidatedString("\n  Enter Customer Account No.: ", accountNo, sizeof(accountNo), 0)) {
        return;
    }
    int cIdx = findCustomerByAccount(accountNo);
    if (cIdx == -1) {
        printf("  [Error] Customer account '%s' not found.\n", accountNo);
        return;
    }

    Customer *cust = &customers[cIdx];
    printf("  Customer        : %s (%s)\n", cust->name, categoryToStr(cust->category));
    printf("  Elec Meter No.  : %s\n", cust->elecMeterNo);
    printf("  Previous Reading: %.2f units\n", cust->lastElecReading);

    int latestIdx = getLatestElecReadingIndex(cust->accountNo);
    if (latestIdx != -1) {
        printf("  Last Recorded   : %s (Date: %s, Reading: %.2f)\n",
               elecReadings[latestIdx].billingMonth,
               elecReadings[latestIdx].readingDate,
               elecReadings[latestIdx].currReading);
    }

    char defaultYM[8], billingMonth[8];
    getCurrentYearMonthStr(defaultYM, sizeof(defaultYM));
    if (!readValidYearMonth("  Billing Month (YYYY-MM)", billingMonth, sizeof(billingMonth), defaultYM)) {
        return;
    }

    /* Business rule: prevent duplicate electricity reading for same customer & month */
    if (findElecReadingByAccountMonth(cust->accountNo, billingMonth) != -1) {
        printf("  [Error] Electricity reading for %s in month %s is already recorded.\n",
               cust->accountNo, billingMonth);
        return;
    }

    /* Business rule: maintain chronological monthly reading progression */
    if (latestIdx != -1 && compareYearMonth(billingMonth, elecReadings[latestIdx].billingMonth) < 0) {
        printf("  [Error] Billing month %s cannot precede the last recorded reading month (%s).\n",
               billingMonth, elecReadings[latestIdx].billingMonth);
        return;
    }

    char today[12], readingDate[12];
    getCurrentDateStr(today, sizeof(today));
    if (!readValidDate("  Reading Date", readingDate, sizeof(readingDate), today)) {
        return;
    }

    double newReading = 0.0;
    while (1) {
        if (!readDoubleInRange("  Enter New Electricity Meter Reading: ",
                               -10000000.0, 10000000.0, &newReading)) {
            return;
        }
        /* Business rule: meter readings cannot be negative */
        if (newReading < 0.0) {
            printf("  [Error] Meter reading cannot be negative.\n");
            continue;
        }
        /* Business rule: new reading cannot be less than previous reading */
        if (newReading < cust->lastElecReading) {
            printf("  [Error] New reading (%.2f) cannot be less than previous reading (%.2f).\n",
                   newReading, cust->lastElecReading);
            continue;
        }
        break;
    }

    MeterReading rec;
    memset(&rec, 0, sizeof(rec));
    snprintf(rec.readingId, sizeof(rec.readingId), "EL%04d", nextElecReadSeq++);
    snprintf(rec.accountNo, sizeof(rec.accountNo), "%s", cust->accountNo);
    snprintf(rec.billingMonth, sizeof(rec.billingMonth), "%s", billingMonth);
    snprintf(rec.readingDate, sizeof(rec.readingDate), "%s", readingDate);
    rec.prevReading = cust->lastElecReading;
    rec.currReading = newReading;
    rec.unitsConsumed = roundCurrency(newReading - cust->lastElecReading);

    elecReadings[elecReadingCount++] = rec;
    cust->lastElecReading = newReading;

    if (appendElectricityReading(&rec) && saveCustomers()) {
        TariffBreakdown tb = calculateElectricityTariff(rec.unitsConsumed);
        printReadingRecord("Electricity", &rec, cust);
        printf("  Estimated Elec Charge (Progressive): Rs. %.2f\n", tb.totalCharge);
        printf("  [Success] Saved to %s and updated %s.\n", FILE_ELECTRICITY, FILE_CUSTOMERS);
    }
}

/* --- Option 3: Record Monthly Water Meter Reading --- */
void recordWaterReading(void) {
    if (customerCount == 0) {
        printf("\n  [Notice] No customers registered yet. Register a customer first (Option 1).\n");
        return;
    }
    if (waterReadingCount >= MAX_READINGS) {
        printf("\n  [Error] Maximum water reading capacity (%d) reached.\n", MAX_READINGS);
        return;
    }

    printf("\n--- Record Monthly Water Meter Reading ---\n");
    displayCustomerSummaryTable();

    char accountNo[20];
    if (!readValidatedString("\n  Enter Customer Account No.: ", accountNo, sizeof(accountNo), 0)) {
        return;
    }
    int cIdx = findCustomerByAccount(accountNo);
    if (cIdx == -1) {
        printf("  [Error] Customer account '%s' not found.\n", accountNo);
        return;
    }

    Customer *cust = &customers[cIdx];
    printf("  Customer        : %s (%s)\n", cust->name, categoryToStr(cust->category));
    printf("  Water Meter No. : %s\n", cust->waterMeterNo);
    printf("  Previous Reading: %.2f units\n", cust->lastWaterReading);

    int latestIdx = getLatestWaterReadingIndex(cust->accountNo);
    if (latestIdx != -1) {
        printf("  Last Recorded   : %s (Date: %s, Reading: %.2f)\n",
               waterReadings[latestIdx].billingMonth,
               waterReadings[latestIdx].readingDate,
               waterReadings[latestIdx].currReading);
    }

    char defaultYM[8], billingMonth[8];
    getCurrentYearMonthStr(defaultYM, sizeof(defaultYM));
    if (!readValidYearMonth("  Billing Month (YYYY-MM)", billingMonth, sizeof(billingMonth), defaultYM)) {
        return;
    }

    /* Business rule: prevent duplicate water reading for same customer & month */
    if (findWaterReadingByAccountMonth(cust->accountNo, billingMonth) != -1) {
        printf("  [Error] Water reading for %s in month %s is already recorded.\n",
               cust->accountNo, billingMonth);
        return;
    }

    /* Business rule: maintain chronological monthly reading progression */
    if (latestIdx != -1 && compareYearMonth(billingMonth, waterReadings[latestIdx].billingMonth) < 0) {
        printf("  [Error] Billing month %s cannot precede the last recorded reading month (%s).\n",
               billingMonth, waterReadings[latestIdx].billingMonth);
        return;
    }

    char today[12], readingDate[12];
    getCurrentDateStr(today, sizeof(today));
    if (!readValidDate("  Reading Date", readingDate, sizeof(readingDate), today)) {
        return;
    }

    double newReading = 0.0;
    while (1) {
        if (!readDoubleInRange("  Enter New Water Meter Reading: ",
                               -10000000.0, 10000000.0, &newReading)) {
            return;
        }
        /* Business rule: meter readings cannot be negative */
        if (newReading < 0.0) {
            printf("  [Error] Meter reading cannot be negative.\n");
            continue;
        }
        /* Business rule: new reading cannot be less than previous reading */
        if (newReading < cust->lastWaterReading) {
            printf("  [Error] New reading (%.2f) cannot be less than previous reading (%.2f).\n",
                   newReading, cust->lastWaterReading);
            continue;
        }
        break;
    }

    MeterReading rec;
    memset(&rec, 0, sizeof(rec));
    snprintf(rec.readingId, sizeof(rec.readingId), "WT%04d", nextWaterReadSeq++);
    snprintf(rec.accountNo, sizeof(rec.accountNo), "%s", cust->accountNo);
    snprintf(rec.billingMonth, sizeof(rec.billingMonth), "%s", billingMonth);
    snprintf(rec.readingDate, sizeof(rec.readingDate), "%s", readingDate);
    rec.prevReading = cust->lastWaterReading;
    rec.currReading = newReading;
    rec.unitsConsumed = roundCurrency(newReading - cust->lastWaterReading);

    waterReadings[waterReadingCount++] = rec;
    cust->lastWaterReading = newReading;

    if (appendWaterReading(&rec) && saveCustomers()) {
        TariffBreakdown tb = calculateWaterTariff(rec.unitsConsumed);
        printReadingRecord("Water", &rec, cust);
        printf("  Estimated Water Charge (Progressive): Rs. %.2f\n", tb.totalCharge);
        printf("  [Success] Saved to %s and updated %s.\n", FILE_WATER, FILE_CUSTOMERS);
    }
}

/* --- Option 4: Generate Combined Monthly Bill --- */
void generateMonthlyBill(void) {
    if (customerCount == 0) {
        printf("\n  [Notice] No customers registered yet.\n");
        return;
    }
    if (billCount >= MAX_BILLS) {
        printf("\n  [Error] Maximum bill capacity (%d) reached.\n", MAX_BILLS);
        return;
    }

    printf("\n--- Generate Combined Monthly Utility Bill ---\n");
    displayCustomerSummaryTable();

    char accountNo[20];
    if (!readValidatedString("\n  Enter Customer Account No.: ", accountNo, sizeof(accountNo), 0)) {
        return;
    }
    int cIdx = findCustomerByAccount(accountNo);
    if (cIdx == -1) {
        printf("  [Error] Customer account '%s' not found.\n", accountNo);
        return;
    }
    const Customer *cust = &customers[cIdx];

    char defaultYM[8], billingMonth[8];
    getCurrentYearMonthStr(defaultYM, sizeof(defaultYM));
    if (!readValidYearMonth("  Billing Month (YYYY-MM)", billingMonth, sizeof(billingMonth), defaultYM)) {
        return;
    }

    /* Business rule: prevent duplicate bill for same customer and same month */
    int existingBillIdx = findBillByAccountMonth(cust->accountNo, billingMonth);
    if (existingBillIdx != -1) {
        printf("  [Error] Duplicate Bill Blocked: Customer %s (%s) already has bill %s for month %s.\n",
               cust->accountNo, cust->name, bills[existingBillIdx].billId, billingMonth);
        return;
    }

    int eIdx = findElecReadingByAccountMonth(cust->accountNo, billingMonth);
    int wIdx = findWaterReadingByAccountMonth(cust->accountNo, billingMonth);

    if (eIdx == -1 && wIdx == -1) {
        printf("  [Error] No electricity or water meter readings found for %s in month %s.\n",
               cust->accountNo, billingMonth);
        printf("          Please record meter readings first (Options 2 & 3).\n");
        return;
    }

    double elecUnits = 0.0;
    double waterUnits = 0.0;

    if (eIdx != -1) {
        elecUnits = elecReadings[eIdx].unitsConsumed;
    } else {
        printf("  [Warning] No electricity reading found for %s in %s.\n",
               cust->accountNo, billingMonth);
        if (!readYesNo("  Continue billing with 0.00 electricity units?")) {
            printf("  [Cancelled] Bill generation cancelled. Record electricity reading first.\n");
            return;
        }
    }

    if (wIdx != -1) {
        waterUnits = waterReadings[wIdx].unitsConsumed;
    } else {
        printf("  [Warning] No water reading found for %s in %s.\n",
               cust->accountNo, billingMonth);
        if (!readYesNo("  Continue billing with 0.00 water units?")) {
            printf("  [Cancelled] Bill generation cancelled. Record water reading first.\n");
            return;
        }
    }

    char today[12], billDate[12], defaultDueDate[12], dueDate[12];
    getCurrentDateStr(today, sizeof(today));
    if (!readValidDate("  Bill Issue Date", billDate, sizeof(billDate), today)) {
        return;
    }
    if (!addDaysToDate(billDate, DEFAULT_DUE_DAYS, defaultDueDate, sizeof(defaultDueDate))) {
        snprintf(defaultDueDate, sizeof(defaultDueDate), "%s", billDate);
    }

    while (1) {
        if (!readValidDate("  Payment Due Date", dueDate, sizeof(dueDate), defaultDueDate)) {
            return;
        }
        long diff = 0;
        if (dateDiffDays(billDate, dueDate, &diff) && diff < 0) {
            printf("  [Error] Due date (%s) cannot be earlier than bill issue date (%s).\n",
                   dueDate, billDate);
            continue;
        }
        break;
    }

    TariffBreakdown elecTb = calculateElectricityTariff(elecUnits);
    TariffBreakdown waterTb = calculateWaterTariff(waterUnits);

    MonthlyBill b;
    memset(&b, 0, sizeof(b));
    snprintf(b.billId, sizeof(b.billId), "BILL%04d", nextBillSeq++);
    snprintf(b.accountNo, sizeof(b.accountNo), "%s", cust->accountNo);
    b.category = cust->category;
    snprintf(b.billingMonth, sizeof(b.billingMonth), "%s", billingMonth);
    snprintf(b.billDate, sizeof(b.billDate), "%s", billDate);
    snprintf(b.dueDate, sizeof(b.dueDate), "%s", dueDate);
    b.elecUnits = elecUnits;
    b.waterUnits = waterUnits;
    b.elecCharge = elecTb.totalCharge;
    b.waterCharge = waterTb.totalCharge;
    b.fixedCharge = getCategoryFixedCharge(cust->category);
    b.grossAmount = roundCurrency(b.elecCharge + b.waterCharge + b.fixedCharge);
    b.discountRate = getCategoryDiscountRate(cust->category);
    b.discountAmount = roundCurrency(b.grossAmount * (b.discountRate / 100.0));
    b.totalBill = roundCurrency(b.grossAmount - b.discountAmount);
    b.paidAmount = 0.0;
    b.outstandingBalance = b.totalBill;
    b.status = (b.outstandingBalance <= MONEY_EPSILON) ? BILL_PAID : BILL_UNPAID;

    bills[billCount++] = b;
    if (appendBillRecord(&b)) {
        printDetailedBill(&b, today);
        printf("  [Success] Bill %s generated and appended to %s.\n", b.billId, FILE_BILLS);
    }
}

/* --- Option 5: View Customer Bill / Search Previous Bills --- */
void viewCustomerBillMenu(void) {
    if (billCount == 0 && customerCount == 0) {
        printf("\n  [Notice] No customers or bills available yet.\n");
        return;
    }

    printf("\n--- View & Search Customer Bills ---\n");
    printf("  1. Search by Bill ID\n");
    printf("  2. Search by Customer Account Number (Previous Bill History)\n");
    printf("  3. Search by Customer Name\n");
    printf("  4. List Bills by Billing Month (YYYY-MM)\n");
    printf("  5. Return to Main Menu\n");

    int choice = readIntInRange("  Select search option (1-5): ", 1, 5);
    if (choice == -1 || choice == 5) return;

    char today[12];
    getCurrentDateStr(today, sizeof(today));

    if (choice == 1) {
        char billId[20];
        if (!readValidatedString("  Enter Bill ID (e.g., BILL0001): ", billId, sizeof(billId), 0)) {
            return;
        }
        int bIdx = findBillById(billId);
        if (bIdx == -1) {
            printf("  [Error] Bill '%s' not found.\n", billId);
            return;
        }
        printDetailedBill(&bills[bIdx], today);

        /* Show payments linked to this bill */
        int pFound = 0;
        printf("\n  Payments Applied to %s:\n", bills[bIdx].billId);
        for (int i = 0; i < paymentCount; i++) {
            if (equalsIgnoreCase(payments[i].billId, bills[bIdx].billId)) {
                if (!pFound) {
                    printf("  %-10s %-12s %12s %12s %-14s %s\n",
                           "PayID", "Date", "Paid (Rs.)", "Bal After", "Method", "Reference");
                    printDivider('-', 74);
                }
                printf("  %-10s %-12s %12.2f %12.2f %-14s %s\n",
                       payments[i].paymentId, payments[i].paymentDate,
                       payments[i].amountPaid, payments[i].balanceAfter,
                       payments[i].method, payments[i].reference);
                pFound = 1;
            }
        }
        if (!pFound) {
            printf("  No payments recorded for this bill yet.\n");
        }
    } else if (choice == 2) {
        displayCustomerSummaryTable();
        char accountNo[20];
        if (!readValidatedString("\n  Enter Customer Account No.: ", accountNo, sizeof(accountNo), 0)) {
            return;
        }
        int cIdx = findCustomerByAccount(accountNo);
        if (cIdx == -1) {
            printf("  [Error] Customer account '%s' not found.\n", accountNo);
            return;
        }
        const Customer *cust = &customers[cIdx];
        printf("\n  Customer Profile: %s | %s | %s | Phone: %s\n",
               cust->accountNo, cust->name, categoryToStr(cust->category), cust->phone);
        printf("  Meters          : Elec=%s (Last: %.2f) | Water=%s (Last: %.2f)\n",
               cust->elecMeterNo, cust->lastElecReading,
               cust->waterMeterNo, cust->lastWaterReading);

        printf("\n  %-10s %-8s %-11s %8s %8s %11s %11s %11s %-8s\n",
               "BillID", "Month", "Due Date", "Elec(U)", "Water(U)",
               "Total(Rs.)", "Paid(Rs.)", "Bal(Rs.)", "Status");
        printDivider('-', 96);

        int count = 0;
        double sumBilled = 0.0, sumPaid = 0.0, sumOut = 0.0;
        for (int i = 0; i < billCount; i++) {
            if (equalsIgnoreCase(bills[i].accountNo, cust->accountNo)) {
                const MonthlyBill *b = &bills[i];
                long daysOver = 0;
                int overdue = isBillOverdue(b, today, &daysOver);
                printf("  %-10s %-8s %-11s %8.2f %8.2f %11.2f %11.2f %11.2f %-8s%s\n",
                       b->billId, b->billingMonth, b->dueDate,
                       b->elecUnits, b->waterUnits,
                       b->totalBill, b->paidAmount, b->outstandingBalance,
                       billStatusToStr(b->status),
                       overdue ? " [OVERDUE]" : "");
                sumBilled += b->totalBill;
                sumPaid += b->paidAmount;
                sumOut += b->outstandingBalance;
                count++;
            }
        }
        if (count == 0) {
            printf("  No bills generated for %s yet.\n", cust->accountNo);
        } else {
            printDivider('-', 96);
            printf("  Total Bills: %d | Total Billed: Rs. %.2f | Paid: Rs. %.2f | Outstanding: Rs. %.2f\n",
                   count, sumBilled, sumPaid, sumOut);

            char detailId[20];
            if (readValidatedString("\n  Enter Bill ID for detailed slab breakdown (or Enter to skip): ",
                                    detailId, sizeof(detailId), 1) && detailId[0] != '\0') {
                int bIdx = findBillById(detailId);
                if (bIdx != -1 && equalsIgnoreCase(bills[bIdx].accountNo, cust->accountNo)) {
                    printDetailedBill(&bills[bIdx], today);
                } else {
                    printf("  [Error] Bill '%s' not found for account %s.\n", detailId, cust->accountNo);
                }
            }
        }
    } else if (choice == 3) {
        char query[60];
        if (!readValidatedString("  Enter customer name (partial match allowed): ",
                                 query, sizeof(query), 0)) {
            return;
        }
        int matchedCustomers = 0;
        for (int i = 0; i < customerCount; i++) {
            if (containsIgnoreCase(customers[i].name, query)) {
                matchedCustomers++;
                printf("\n  [%s] %s (%s) | Outstanding: Rs. %.2f\n",
                       customers[i].accountNo, customers[i].name,
                       categoryToStr(customers[i].category),
                       getCustomerTotalOutstanding(customers[i].accountNo));
                int cBills = 0;
                for (int j = 0; j < billCount; j++) {
                    if (equalsIgnoreCase(bills[j].accountNo, customers[i].accountNo)) {
                        printf("     -> %s | Month: %s | Total: Rs. %.2f | Paid: Rs. %.2f | Bal: Rs. %.2f | %s\n",
                               bills[j].billId, bills[j].billingMonth,
                               bills[j].totalBill, bills[j].paidAmount,
                               bills[j].outstandingBalance, billStatusToStr(bills[j].status));
                        cBills++;
                    }
                }
                if (cBills == 0) {
                    printf("     -> No bills generated yet.\n");
                }
            }
        }
        if (matchedCustomers == 0) {
            printf("  No customers matched '%s'.\n", query);
        }
    } else if (choice == 4) {
        char defaultYM[8], targetYM[8];
        getCurrentYearMonthStr(defaultYM, sizeof(defaultYM));
        if (!readValidYearMonth("  Enter Billing Month (YYYY-MM)", targetYM, sizeof(targetYM), defaultYM)) {
            return;
        }
        printf("\n  Bills for Billing Month: %s\n", targetYM);
        printf("  %-10s %-10s %-18s %-11s %11s %11s %11s %-8s\n",
               "BillID", "Account", "Customer", "Due Date",
               "Total(Rs.)", "Paid(Rs.)", "Bal(Rs.)", "Status");
        printDivider('-', 98);
        int found = 0;
        for (int i = 0; i < billCount; i++) {
            if (strcmp(bills[i].billingMonth, targetYM) == 0) {
                int cIdx = findCustomerByAccount(bills[i].accountNo);
                const char *name = (cIdx != -1) ? customers[cIdx].name : "Unknown";
                printf("  %-10s %-10s %-18.18s %-11s %11.2f %11.2f %11.2f %-8s\n",
                       bills[i].billId, bills[i].accountNo, name, bills[i].dueDate,
                       bills[i].totalBill, bills[i].paidAmount,
                       bills[i].outstandingBalance, billStatusToStr(bills[i].status));
                found++;
            }
        }
        if (found == 0) {
            printf("  No bills found for month %s.\n", targetYM);
        }
    }
}

/* --- Option 6: Make Payment --- */
void makePayment(void) {
    if (billCount == 0) {
        printf("\n  [Notice] No bills exist in the system yet.\n");
        return;
    }
    if (paymentCount >= MAX_PAYMENTS) {
        printf("\n  [Error] Maximum payment history capacity (%d) reached.\n", MAX_PAYMENTS);
        return;
    }

    printf("\n--- Record Customer Payment ---\n");

    /* List all currently unpaid/partial bills for quick reference */
    int openCount = 0;
    printf("\n  Open (Unpaid / Partially Paid) Bills:\n");
    printf("  %-10s %-10s %-18s %-8s %-11s %11s %11s %-8s\n",
           "BillID", "Account", "Customer", "Month", "Due Date",
           "Total(Rs.)", "Bal(Rs.)", "Status");
    printDivider('-', 95);
    for (int i = 0; i < billCount; i++) {
        if (bills[i].status != BILL_PAID && bills[i].outstandingBalance > MONEY_EPSILON) {
            int cIdx = findCustomerByAccount(bills[i].accountNo);
            const char *name = (cIdx != -1) ? customers[cIdx].name : "Unknown";
            printf("  %-10s %-10s %-18.18s %-8s %-11s %11.2f %11.2f %-8s\n",
                   bills[i].billId, bills[i].accountNo, name,
                   bills[i].billingMonth, bills[i].dueDate,
                   bills[i].totalBill, bills[i].outstandingBalance,
                   billStatusToStr(bills[i].status));
            openCount++;
        }
    }
    if (openCount == 0) {
        printf("  All generated bills are fully paid!\n");
        return;
    }

    char billId[20];
    if (!readValidatedString("\n  Enter Bill ID to pay: ", billId, sizeof(billId), 0)) {
        return;
    }
    int bIdx = findBillById(billId);
    if (bIdx == -1) {
        printf("  [Error] Bill '%s' not found.\n", billId);
        return;
    }

    MonthlyBill *bill = &bills[bIdx];
    if (bill->status == BILL_PAID || bill->outstandingBalance <= MONEY_EPSILON) {
        printf("  [Notice] Bill %s is already fully paid (Outstanding Balance: Rs. 0.00).\n",
               bill->billId);
        return;
    }

    int cIdx = findCustomerByAccount(bill->accountNo);
    const Customer *cust = (cIdx != -1) ? &customers[cIdx] : NULL;

    printf("  Customer            : %s (%s)\n",
           cust ? cust->name : "Unknown", bill->accountNo);
    printf("  Billing Month       : %s | Due Date: %s\n", bill->billingMonth, bill->dueDate);
    printf("  Total Bill          : Rs. %.2f\n", bill->totalBill);
    printf("  Already Paid        : Rs. %.2f\n", bill->paidAmount);
    printf("  Outstanding Balance : Rs. %.2f\n", bill->outstandingBalance);

    double payAmt = 0.0;
    while (1) {
        if (!readDoubleInRange("  Enter Payment Amount (Rs.): ", 0.0, 100000000.0, &payAmt)) {
            return;
        }
        payAmt = roundCurrency(payAmt);
        if (payAmt <= 0.0) {
            printf("  [Error] Payment amount must be greater than Rs. 0.00.\n");
            continue;
        }
        /* Business rule: cannot pay more than outstanding balance */
        if (payAmt > bill->outstandingBalance + MONEY_EPSILON) {
            printf("  [Error] Payment (Rs. %.2f) exceeds outstanding balance (Rs. %.2f). Overpayment is not allowed.\n",
                   payAmt, bill->outstandingBalance);
            continue;
        }
        if (payAmt > bill->outstandingBalance) {
            payAmt = bill->outstandingBalance;
        }
        break;
    }

    char today[12], payDate[12];
    getCurrentDateStr(today, sizeof(today));
    if (!readValidDate("  Payment Date", payDate, sizeof(payDate), today)) {
        return;
    }

    int methodChoice = readIntInRange("  Payment Method (1=Cash, 2=Card, 3=Bank Transfer, 4=Online): ", 1, 4);
    if (methodChoice == -1) return;
    const char *methodNames[4] = {"Cash", "Card", "Bank Transfer", "Online"};

    char reference[48];
    if (!readValidatedString("  Receipt / Transaction Reference (Enter for None): ",
                             reference, sizeof(reference), 1)) {
        return;
    }
    if (reference[0] == '\0') {
        snprintf(reference, sizeof(reference), "N/A");
    }

    /* Update bill balances and status */
    bill->paidAmount = roundCurrency(bill->paidAmount + payAmt);
    bill->outstandingBalance = roundCurrency(bill->totalBill - bill->paidAmount);
    if (bill->outstandingBalance <= MONEY_EPSILON) {
        bill->outstandingBalance = 0.0;
        bill->paidAmount = bill->totalBill;
        bill->status = BILL_PAID;
    } else {
        bill->status = BILL_PARTIAL;
    }

    /* Record immutable payment entry */
    PaymentRecord pay;
    memset(&pay, 0, sizeof(pay));
    snprintf(pay.paymentId, sizeof(pay.paymentId), "PAY%04d", nextPaymentSeq++);
    snprintf(pay.billId, sizeof(pay.billId), "%s", bill->billId);
    snprintf(pay.accountNo, sizeof(pay.accountNo), "%s", bill->accountNo);
    snprintf(pay.billingMonth, sizeof(pay.billingMonth), "%s", bill->billingMonth);
    snprintf(pay.paymentDate, sizeof(pay.paymentDate), "%s", payDate);
    pay.amountPaid = payAmt;
    pay.balanceAfter = bill->outstandingBalance;
    snprintf(pay.method, sizeof(pay.method), "%s", methodNames[methodChoice - 1]);
    snprintf(pay.reference, sizeof(pay.reference), "%s", reference);

    payments[paymentCount++] = pay;

    if (appendPaymentRecord(&pay) && saveBills()) {
        printPaymentReceipt(&pay, bill, cust);
        printf("  [Success] Payment appended to %s and outstanding balance updated in %s.\n",
               FILE_PAYMENTS, FILE_BILLS);
    }
}

/* --- Option 7: View Payment History --- */
void viewPaymentHistoryMenu(void) {
    if (paymentCount == 0) {
        printf("\n  [Notice] No payment records found yet.\n");
        return;
    }

    printf("\n--- View Payment History ---\n");
    printf("  1. View All Payments\n");
    printf("  2. Filter by Customer Account Number\n");
    printf("  3. Filter by Bill ID\n");
    printf("  4. Filter by Billing Month (YYYY-MM)\n");
    printf("  5. Return to Main Menu\n");

    int choice = readIntInRange("  Select option (1-5): ", 1, 5);
    if (choice == -1 || choice == 5) return;

    char filterVal[24] = "";
    if (choice == 2) {
        if (!readValidatedString("  Enter Customer Account No.: ", filterVal, sizeof(filterVal), 0)) {
            return;
        }
    } else if (choice == 3) {
        if (!readValidatedString("  Enter Bill ID: ", filterVal, sizeof(filterVal), 0)) {
            return;
        }
    } else if (choice == 4) {
        char defaultYM[8];
        getCurrentYearMonthStr(defaultYM, sizeof(defaultYM));
        if (!readValidYearMonth("  Enter Billing Month (YYYY-MM)", filterVal, sizeof(filterVal), defaultYM)) {
            return;
        }
    }

    printf("\n  %-9s %-9s %-9s %-8s %-11s %11s %11s %-13s %s\n",
           "PayID", "BillID", "Account", "Month", "Pay Date",
           "Paid (Rs.)", "Bal After", "Method", "Reference");
    printDivider('-', 104);

    int shown = 0;
    double totalCollected = 0.0;
    for (int i = 0; i < paymentCount; i++) {
        const PaymentRecord *p = &payments[i];
        int match = 0;
        if (choice == 1) match = 1;
        else if (choice == 2 && equalsIgnoreCase(p->accountNo, filterVal)) match = 1;
        else if (choice == 3 && equalsIgnoreCase(p->billId, filterVal)) match = 1;
        else if (choice == 4 && strcmp(p->billingMonth, filterVal) == 0) match = 1;

        if (match) {
            printf("  %-9s %-9s %-9s %-8s %-11s %11.2f %11.2f %-13s %s\n",
                   p->paymentId, p->billId, p->accountNo, p->billingMonth,
                   p->paymentDate, p->amountPaid, p->balanceAfter,
                   p->method, p->reference);
            totalCollected += p->amountPaid;
            shown++;
        }
    }

    if (shown == 0) {
        printf("  No matching payment records found.\n");
    } else {
        printDivider('-', 104);
        printf("  Records Shown: %d | Total Collected: Rs. %.2f\n",
               shown, roundCurrency(totalCollected));
    }
}

/* --- Option 8: View Outstanding & Overdue Bills --- */
void viewOutstandingBills(void) {
    if (billCount == 0) {
        printf("\n  [Notice] No bills have been generated yet.\n");
        return;
    }

    printf("\n--- Outstanding & Overdue Utility Bills ---\n");
    char today[12], refDate[12];
    getCurrentDateStr(today, sizeof(today));
    if (!readValidDate("  Reference Date for Overdue Check", refDate, sizeof(refDate), today)) {
        return;
    }

    printf("\n  %-9s %-9s %-18s %-10s %-8s %-11s %11s %11s %-16s\n",
           "BillID", "Account", "Customer", "Category", "Month",
           "Due Date", "Total(Rs.)", "Bal(Rs.)", "Payment Status");
    printDivider('-', 114);

    int unpaidBillCount = 0;
    int overdueBillCount = 0;
    double totalOutstanding = 0.0;
    double totalOverdue = 0.0;

    int customerHasUnpaid[MAX_CUSTOMERS];
    int customerHasOverdue[MAX_CUSTOMERS];
    memset(customerHasUnpaid, 0, sizeof(customerHasUnpaid));
    memset(customerHasOverdue, 0, sizeof(customerHasOverdue));

    for (int i = 0; i < billCount; i++) {
        const MonthlyBill *b = &bills[i];
        if (b->status == BILL_PAID || b->outstandingBalance <= MONEY_EPSILON) {
            continue;
        }
        int cIdx = findCustomerByAccount(b->accountNo);
        const char *name = (cIdx != -1) ? customers[cIdx].name : "Unknown";

        long daysOver = 0;
        int overdue = isBillOverdue(b, refDate, &daysOver);
        char statusTag[28];
        if (overdue) {
            snprintf(statusTag, sizeof(statusTag), "OVERDUE (%ldd)", daysOver);
            overdueBillCount++;
            totalOverdue += b->outstandingBalance;
            if (cIdx != -1) customerHasOverdue[cIdx] = 1;
        } else {
            snprintf(statusTag, sizeof(statusTag), "%s (Current)", billStatusToStr(b->status));
        }

        if (cIdx != -1) customerHasUnpaid[cIdx] = 1;
        unpaidBillCount++;
        totalOutstanding += b->outstandingBalance;

        printf("  %-9s %-9s %-18.18s %-10s %-8s %-11s %11.2f %11.2f %-16s\n",
               b->billId, b->accountNo, name, categoryToStr(b->category),
               b->billingMonth, b->dueDate, b->totalBill,
               b->outstandingBalance, statusTag);
    }

    if (unpaidBillCount == 0) {
        printf("  No outstanding bills! Every bill is fully settled.\n");
        return;
    }

    int unpaidCustomers = 0;
    int overdueCustomers = 0;
    for (int i = 0; i < customerCount; i++) {
        if (customerHasUnpaid[i]) unpaidCustomers++;
        if (customerHasOverdue[i]) overdueCustomers++;
    }

    printDivider('-', 114);
    printf("  Reference Date            : %s\n", refDate);
    printf("  Outstanding Bills         : %d (Overdue: %d)\n", unpaidBillCount, overdueBillCount);
    printf("  Unpaid Customers          : %d (With Overdue Bills: %d)\n",
           unpaidCustomers, overdueCustomers);
    printf("  Total Outstanding Balance : Rs. %.2f\n", roundCurrency(totalOutstanding));
    printf("  Total Overdue Balance     : Rs. %.2f\n", roundCurrency(totalOverdue));
}

/* --- Option 9: View Monthly & Overall Statistics --- */
void viewMonthlyStatistics(void) {
    printf("\n--- Utility Billing Monthly Statistics ---\n");

    char defaultYM[8], targetYM[8];
    getCurrentYearMonthStr(defaultYM, sizeof(defaultYM));
    if (!readValidYearMonth("  Enter Target Month (YYYY-MM)", targetYM, sizeof(targetYM), defaultYM)) {
        return;
    }

    char today[12];
    getCurrentDateStr(today, sizeof(today));

    /* Monthly accumulators */
    int mBills = 0, mPaidBills = 0, mPartialBills = 0, mUnpaidBills = 0, mOverdueBills = 0;
    double mElecUnits = 0.0, mWaterUnits = 0.0;
    double mElecCharges = 0.0, mWaterCharges = 0.0, mFixedCharges = 0.0;
    double mGross = 0.0, mDiscounts = 0.0, mTotalBilled = 0.0;
    double mCollectedForBills = 0.0, mOutstanding = 0.0;

    /* Category-wise monthly stats */
    int catCustCount[NUM_CUSTOMER_CATEGORIES] = {0};
    int catBillCount[NUM_CUSTOMER_CATEGORIES] = {0};
    double catElecUnits[NUM_CUSTOMER_CATEGORIES] = {0};
    double catWaterUnits[NUM_CUSTOMER_CATEGORIES] = {0};
    double catBilled[NUM_CUSTOMER_CATEGORIES] = {0};
    double catCollected[NUM_CUSTOMER_CATEGORIES] = {0};
    double catOutstanding[NUM_CUSTOMER_CATEGORIES] = {0};

    for (int i = 0; i < customerCount; i++) {
        catCustCount[customers[i].category]++;
    }

    int mUnpaidCust[MAX_CUSTOMERS];
    int allUnpaidCust[MAX_CUSTOMERS];
    memset(mUnpaidCust, 0, sizeof(mUnpaidCust));
    memset(allUnpaidCust, 0, sizeof(allUnpaidCust));

    /* Highest consumers for the target month */
    int topElecBillIdx = -1;
    int topWaterBillIdx = -1;

    /* All-time accumulators */
    double allElecUnits = 0.0, allWaterUnits = 0.0;
    double allBilled = 0.0, allCollected = 0.0, allOutstanding = 0.0;

    for (int i = 0; i < billCount; i++) {
        const MonthlyBill *b = &bills[i];
        int cIdx = findCustomerByAccount(b->accountNo);

        allElecUnits += b->elecUnits;
        allWaterUnits += b->waterUnits;
        allBilled += b->totalBill;
        allCollected += b->paidAmount;
        allOutstanding += b->outstandingBalance;
        if (b->status != BILL_PAID && b->outstandingBalance > MONEY_EPSILON && cIdx != -1) {
            allUnpaidCust[cIdx] = 1;
        }

        if (strcmp(b->billingMonth, targetYM) == 0) {
            mBills++;
            mElecUnits += b->elecUnits;
            mWaterUnits += b->waterUnits;
            mElecCharges += b->elecCharge;
            mWaterCharges += b->waterCharge;
            mFixedCharges += b->fixedCharge;
            mGross += b->grossAmount;
            mDiscounts += b->discountAmount;
            mTotalBilled += b->totalBill;
            mCollectedForBills += b->paidAmount;
            mOutstanding += b->outstandingBalance;

            if (b->status == BILL_PAID) mPaidBills++;
            else if (b->status == BILL_PARTIAL) mPartialBills++;
            else mUnpaidBills++;

            if (b->status != BILL_PAID && b->outstandingBalance > MONEY_EPSILON) {
                if (cIdx != -1) mUnpaidCust[cIdx] = 1;
                if (isBillOverdue(b, today, NULL)) mOverdueBills++;
            }

            catBillCount[b->category]++;
            catElecUnits[b->category] += b->elecUnits;
            catWaterUnits[b->category] += b->waterUnits;
            catBilled[b->category] += b->totalBill;
            catCollected[b->category] += b->paidAmount;
            catOutstanding[b->category] += b->outstandingBalance;

            if (topElecBillIdx == -1 || b->elecUnits > bills[topElecBillIdx].elecUnits) {
                topElecBillIdx = i;
            }
            if (topWaterBillIdx == -1 || b->waterUnits > bills[topWaterBillIdx].waterUnits) {
                topWaterBillIdx = i;
            }
        }
    }

    /* Cash collected during the target calendar month (by paymentDate prefix YYYY-MM) */
    double cashPaymentsInMonth = 0.0;
    int paymentsInMonthCount = 0;
    for (int i = 0; i < paymentCount; i++) {
        if (strncmp(payments[i].paymentDate, targetYM, 7) == 0) {
            cashPaymentsInMonth += payments[i].amountPaid;
            paymentsInMonthCount++;
        }
    }

    int mUnpaidCustomerCount = 0;
    int allUnpaidCustomerCount = 0;
    for (int i = 0; i < customerCount; i++) {
        if (mUnpaidCust[i]) mUnpaidCustomerCount++;
        if (allUnpaidCust[i]) allUnpaidCustomerCount++;
    }

    printf("\n");
    printDivider('=', 84);
    printf("              UTILITY BILLING STATISTICS REPORT (MONTH: %s)\n", targetYM);
    printDivider('=', 84);
    printf("  Registered Customers : %d (Domestic: %d | Commercial: %d | Industrial: %d | Govt: %d)\n",
           customerCount, catCustCount[0], catCustCount[1], catCustCount[2], catCustCount[3]);
    printf("  Bills Generated (%s) : %d (Paid: %d | Partial: %d | Unpaid: %d | Overdue: %d)\n",
           targetYM, mBills, mPaidBills, mPartialBills, mUnpaidBills, mOverdueBills);
    printDivider('-', 84);
    printf("  MONTHLY CONSUMPTION & CHARGES (%s)\n", targetYM);
    printf("    Electricity Consumption : %10.2f units  -> Charges : Rs. %12.2f\n",
           mElecUnits, roundCurrency(mElecCharges));
    printf("    Water Consumption       : %10.2f units  -> Charges : Rs. %12.2f\n",
           mWaterUnits, roundCurrency(mWaterCharges));
    printf("    Fixed Monthly Charges   :                            Rs. %12.2f\n",
           roundCurrency(mFixedCharges));
    printf("    Gross Billed Amount     :                            Rs. %12.2f\n",
           roundCurrency(mGross));
    printf("    Total Discounts Given   :                            Rs. -%11.2f\n",
           roundCurrency(mDiscounts));
    printf("    Net Monthly Billed      :                            Rs. %12.2f\n",
           roundCurrency(mTotalBilled));
    printf("    Revenue Collected (for %s bills)                   : Rs. %12.2f\n",
           targetYM, roundCurrency(mCollectedForBills));
    printf("    Cash Payments Received in %s (%d txns)             : Rs. %12.2f\n",
           targetYM, paymentsInMonthCount, roundCurrency(cashPaymentsInMonth));
    printf("    Outstanding Balance (%s bills)                     : Rs. %12.2f\n",
           targetYM, roundCurrency(mOutstanding));
    printf("    Unpaid Customers (%s)                              : %d\n",
           targetYM, mUnpaidCustomerCount);

    printDivider('-', 84);
    printf("  CATEGORY-WISE BREAKDOWN FOR %s\n", targetYM);
    printf("  %-12s %6s %6s %10s %10s %12s %12s %12s\n",
           "Category", "Custs", "Bills", "Elec(U)", "Water(U)",
           "Billed(Rs.)", "Paid(Rs.)", "Outst.(Rs.)");
    printDivider('-', 84);
    for (int i = 0; i < NUM_CUSTOMER_CATEGORIES; i++) {
        printf("  %-12s %6d %6d %10.2f %10.2f %12.2f %12.2f %12.2f\n",
               categoryToStr((CustomerCategory)i),
               catCustCount[i], catBillCount[i],
               catElecUnits[i], catWaterUnits[i],
               roundCurrency(catBilled[i]),
               roundCurrency(catCollected[i]),
               roundCurrency(catOutstanding[i]));
    }

    if (topElecBillIdx != -1 || topWaterBillIdx != -1) {
        printDivider('-', 84);
        printf("  HIGHEST CONSUMERS (%s)\n", targetYM);
        if (topElecBillIdx != -1) {
            int cIdx = findCustomerByAccount(bills[topElecBillIdx].accountNo);
            printf("    Highest Electricity : %s (%s) - %.2f units (Rs. %.2f)\n",
                   bills[topElecBillIdx].accountNo,
                   (cIdx != -1) ? customers[cIdx].name : "Unknown",
                   bills[topElecBillIdx].elecUnits, bills[topElecBillIdx].elecCharge);
        }
        if (topWaterBillIdx != -1) {
            int cIdx = findCustomerByAccount(bills[topWaterBillIdx].accountNo);
            printf("    Highest Water       : %s (%s) - %.2f units (Rs. %.2f)\n",
                   bills[topWaterBillIdx].accountNo,
                   (cIdx != -1) ? customers[cIdx].name : "Unknown",
                   bills[topWaterBillIdx].waterUnits, bills[topWaterBillIdx].waterCharge);
        }
    }

    printDivider('-', 84);
    printf("  CUMULATIVE ALL-TIME TOTALS\n");
    printf("    Total Readings Logged : Electricity=%d | Water=%d\n",
           elecReadingCount, waterReadingCount);
    printf("    Total Consumption     : Electricity=%.2f units | Water=%.2f units\n",
           allElecUnits, allWaterUnits);
    printf("    Total Bills Generated : %d | Total Payments Logged: %d\n",
           billCount, paymentCount);
    printf("    Total Billed          : Rs. %.2f\n", roundCurrency(allBilled));
    printf("    Total Revenue Paid    : Rs. %.2f\n", roundCurrency(allCollected));
    printf("    Total Outstanding     : Rs. %.2f (Unpaid Customers: %d)\n",
           roundCurrency(allOutstanding), allUnpaidCustomerCount);
    printDivider('=', 84);
}

/* ============================================================================
 * 12. MAIN FUNCTION
 * ============================================================================ */

int main(void) {
    loadAllData();

    printDivider('=', 74);
    printf("     Paper 10 - Electricity & Water Billing Management System (C)\n");
    printDivider('=', 74);
    printf("  Restored Data -> Customers: %d | Elec Readings: %d | Water Readings: %d\n",
           customerCount, elecReadingCount, waterReadingCount);
    printf("                   Bills: %d | Payments: %d\n",
           billCount, paymentCount);
    printDivider('=', 74);

    int choice = 0;
    do {
        displayMainMenu();
        choice = readIntInRange("\nEnter your choice (1-10): ", 1, 10);
        if (choice == -1) {
            printf("\n[EOF received] Saving state data and exiting...\n");
            saveAllStateData();
            break;
        }

        switch (choice) {
            case 1:
                registerCustomer();
                break;
            case 2:
                recordElectricityReading();
                break;
            case 3:
                recordWaterReading();
                break;
            case 4:
                generateMonthlyBill();
                break;
            case 5:
                viewCustomerBillMenu();
                break;
            case 6:
                makePayment();
                break;
            case 7:
                viewPaymentHistoryMenu();
                break;
            case 8:
                viewOutstandingBills();
                break;
            case 9:
                viewMonthlyStatistics();
                break;
            case 10:
                saveAllStateData();
                printf("\n[Saved] Customer records and bills saved safely.\n");
                printf("        Historical logs (%s, %s, %s) preserved.\n",
                       FILE_ELECTRICITY, FILE_WATER, FILE_PAYMENTS);
                printf("Thank you for using the Utility Billing Management System. Goodbye!\n");
                break;
            default:
                break;
        }
    } while (choice != 10);

    return 0;
}
