/*
 * ============================================================================
 * Paper 06 - Bank Account and Transaction Management System
 * C Programming Final Practical Examination
 * ============================================================================
 * Features:
 *   - 3 Account Types with Minimum Balances, Daily Limits & Interest Rates:
 *       Savings       (Min: Rs.  1,000 | Max Daily Withdrawal: Rs.  50,000 | Rate: 4%)
 *       Current       (Min: Rs.  5,000 | Max Daily Withdrawal: Rs. 100,000 | Rate: 1%)
 *       Fixed Deposit (Min: Rs. 10,000 | Withdrawal blocked before maturity | Rate: 8%)
 *   - 3 Customer Types:
 *       Premium        (Base annual interest rate)
 *       Regular        (Base annual interest rate)
 *       Senior Citizen (+1% additional annual interest across all account types)
 *   - Business Rules:
 *       * Account numbers and customer IDs must be unique
 *       * Deposits must be strictly greater than zero
 *       * Withdrawals cannot exceed available balance or daily withdrawal limit
 *       * Minimum balance must be maintained on all active accounts
 *       * Fund transfers update both accounts atomically (no partial records on failure)
 *       * Fixed deposits cannot be withdrawn or closed before maturity
 *   - Full Text File Persistence:
 *       customers.txt      (state file, atomic temp-file rewrite)
 *       accounts.txt       (state file, atomic temp-file rewrite)
 *       fixed_deposits.txt (state file, atomic temp-file rewrite)
 *       transactions.txt   (append-only transaction history using "a" mode)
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

#define MAX_CUSTOMERS 1000
#define MAX_ACCOUNTS 2000
#define MAX_TRANSACTIONS 10000
#define MAX_FIXED_DEPOSITS 1000

#define NUM_ACCOUNT_TYPES 3
#define NUM_CUSTOMER_TYPES 3

#define MIN_BAL_SAVINGS 1000.0
#define MIN_BAL_CURRENT 5000.0
#define MIN_BAL_FIXED_DEPOSIT 10000.0

#define MAX_DAILY_WITHDRAW_SAVINGS 50000.0
#define MAX_DAILY_WITHDRAW_CURRENT 100000.0
#define MAX_DAILY_WITHDRAW_FD 0.0

#define RATE_SAVINGS 4.0
#define RATE_CURRENT 1.0
#define RATE_FIXED_DEPOSIT 8.0
#define SENIOR_BONUS_RATE 1.0

#define MAX_TRANSACTION_AMOUNT 1000000000.0
#define MONEY_EPS 1e-6

#define FILE_CUSTOMERS "customers.txt"
#define FILE_ACCOUNTS "accounts.txt"
#define FILE_TRANSACTIONS "transactions.txt"
#define FILE_FIXED_DEPOSITS "fixed_deposits.txt"

#define LINE_BUF_SIZE 1024

/* ============================================================================
 * 2. ENUMERATIONS & STRUCTURES
 * ============================================================================ */

typedef enum {
    ACC_SAVINGS = 0,
    ACC_CURRENT = 1,
    ACC_FIXED_DEPOSIT = 2
} AccountType;

typedef enum {
    CUST_PREMIUM = 0,
    CUST_REGULAR = 1,
    CUST_SENIOR_CITIZEN = 2
} CustomerType;

typedef enum {
    STATUS_ACTIVE = 0,
    STATUS_CLOSED = 1
} AccountStatus;

typedef enum {
    FD_ACTIVE = 0,
    FD_MATURED = 1,
    FD_CLOSED = 2
} FDStatus;

typedef enum {
    TXN_DEPOSIT = 0,
    TXN_WITHDRAWAL = 1,
    TXN_TRANSFER_OUT = 2,
    TXN_TRANSFER_IN = 3,
    TXN_INTEREST = 4,
    TXN_OPENING = 5,
    TXN_CLOSING = 6
} TransactionType;

typedef struct {
    char customerId[20];
    char name[60];
    char nic[25];
    char phone[25];
    char address[100];
    CustomerType type;
    char registeredDate[12]; /* YYYY-MM-DD */
} Customer;

typedef struct {
    char accountNumber[24];
    char customerId[20];
    AccountType type;
    double balance;
    double minBalance;
    double maxDailyWithdrawal;
    double interestRate;      /* Effective annual interest rate (%) */
    double dailyWithdrawn;    /* Withdrawn total on lastWithdrawalDate */
    char lastWithdrawalDate[12]; /* YYYY-MM-DD or NONE */
    char openDate[12];        /* YYYY-MM-DD */
    AccountStatus status;
    char closeDate[12];       /* YYYY-MM-DD or NONE */
} Account;

typedef struct {
    char fdId[20];
    char accountNumber[24];
    char customerId[20];
    double principalAmount;
    double interestRate;      /* Effective annual interest rate (%) */
    int termMonths;
    char startDate[12];       /* YYYY-MM-DD */
    char maturityDate[12];    /* YYYY-MM-DD */
    double maturityAmount;
    FDStatus status;
} FixedDeposit;

typedef struct {
    char transactionId[24];
    char accountNumber[24];
    char relatedAccount[24];  /* Counterparty account for transfers, else NONE */
    TransactionType type;
    double amount;
    double balanceBefore;
    double balanceAfter;
    char date[12];            /* YYYY-MM-DD */
    char timeStr[10];         /* HH:MM:SS */
    char remarks[120];
} Transaction;

/* ============================================================================
 * 3. GLOBAL STATE ARRAYS
 * ============================================================================ */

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

/* ============================================================================
 * 4. FUNCTION DECLARATIONS
 * ============================================================================ */

/* Conversion & Configuration Helpers */
const char *accountTypeToStr(AccountType type);
int strToAccountType(const char *str, AccountType *out);
double getAccountMinBalance(AccountType type);
double getAccountMaxDailyWithdrawal(AccountType type);
double getAccountBaseInterestRate(AccountType type);

const char *customerTypeToStr(CustomerType type);
int strToCustomerType(const char *str, CustomerType *out);
double getCustomerInterestBonus(CustomerType type);
double getEffectiveInterestRate(AccountType accType, CustomerType custType);

const char *accountStatusToStr(AccountStatus status);
int strToAccountStatus(const char *str, AccountStatus *out);

const char *fdStatusToStr(FDStatus status);
int strToFDStatus(const char *str, FDStatus *out);

const char *transactionTypeToStr(TransactionType type);
int strToTransactionType(const char *str, TransactionType *out);

/* String, Date & Time Utilities */
void trimString(char *str);
int equalsIgnoreCase(const char *a, const char *b);
int containsIgnoreCase(const char *haystack, const char *needle);
int splitPipeFields(char *line, char *fields[], int maxFields);
int isLeapYear(int year);
int daysInMonth(int year, int month);
int parseDate(const char *dateStr, int *y, int *m, int *d);
int compareDates(const char *d1, const char *d2);
long dateToSerialDays(int year, int month, int day);
long daysBetweenDates(const char *startDate, const char *endDate);
void addMonthsToDate(const char *startDate, int months, char *outDate, size_t size);
void getTodayDate(char *buf, size_t size);
void getCurrentTimeStr(char *buf, size_t size);

/* Safe Console Input Utilities */
int readLine(const char *prompt, char *buf, size_t size);
int readIntInRange(const char *prompt, int minVal, int maxVal);
int readDoubleInRange(const char *prompt, double minVal, double maxVal, double *outVal);
int readValidatedString(const char *prompt, char *buf, size_t size, int allowEmpty);
int readValidatedPhone(const char *prompt, char *buf, size_t size);
int readValidDate(const char *prompt, char *buf, size_t size, const char *defaultDate);
int readYesNo(const char *prompt);

/* ID Generators & Lookup Helpers */
void generateCustomerId(char *buf, size_t size);
void generateAccountNumber(char *buf, size_t size);
void generateFDId(char *buf, size_t size);
void generateTransactionId(char *buf, size_t size);

int findCustomerById(const char *customerId);
int findAccountByNumber(const char *accountNumber);
int findFDByAccountNumber(const char *accountNumber);
double getDailyWithdrawnAmount(const char *accountNumber, const char *date);
double calculateSimpleAnnualInterest(double balance, double annualRate);
double calculateFDMaturityAmount(double principal, double annualRate, int termMonths);

/* File Loading & Saving Functions */
void loadCustomers(void);
void loadAccounts(void);
void loadFixedDeposits(void);
void loadTransactions(void);
void loadAllData(void);

int saveCustomers(void);
int saveAccounts(void);
int saveFixedDeposits(void);
int saveAllStateData(void);
int appendTransactionRecord(const Transaction *txn);
int appendTransferTransactionPair(const Transaction *outTxn, const Transaction *inTxn);

/* Display & Receipt Helpers */
void printAccountConfigTable(void);
void printCustomerSummary(const Customer *c);
void printAccountRow(const Account *acc);
void printAccountDetails(const Account *acc);
void printTransactionReceipt(const Transaction *txn, const Account *acc, const Customer *cust);
void printTransferReceipt(const Transaction *outTxn, const Transaction *inTxn,
                          const Account *srcAcc, const Account *dstAcc);

/* Core Menu Operations */
int registerCustomerInteractive(char *createdCustomerId, size_t idBufSize);
void createAccountForCustomer(void);
void closeAccount(void);
void listAllCustomers(void);
void createAccountMenu(void);

void depositMoney(void);
void withdrawMoney(void);
void transferMoney(void);
void checkBalance(void);
void searchAccountMenu(void);
void viewTransactionHistory(void);
void calculateInterestMenu(void);
void viewBankStatistics(void);
void displayMainMenu(void);

/* ============================================================================
 * 5. CONVERSION & CONFIGURATION HELPERS
 * ============================================================================ */

const char *accountTypeToStr(AccountType type) {
    switch (type) {
        case ACC_SAVINGS:       return "Savings";
        case ACC_CURRENT:       return "Current";
        case ACC_FIXED_DEPOSIT: return "Fixed Deposit";
        default:                return "Unknown";
    }
}

int strToAccountType(const char *str, AccountType *out) {
    if (equalsIgnoreCase(str, "Savings"))       { *out = ACC_SAVINGS;       return 1; }
    if (equalsIgnoreCase(str, "Current"))       { *out = ACC_CURRENT;       return 1; }
    if (equalsIgnoreCase(str, "Fixed Deposit")) { *out = ACC_FIXED_DEPOSIT; return 1; }
    return 0;
}

double getAccountMinBalance(AccountType type) {
    switch (type) {
        case ACC_SAVINGS:       return MIN_BAL_SAVINGS;
        case ACC_CURRENT:       return MIN_BAL_CURRENT;
        case ACC_FIXED_DEPOSIT: return MIN_BAL_FIXED_DEPOSIT;
        default:                return 0.0;
    }
}

double getAccountMaxDailyWithdrawal(AccountType type) {
    switch (type) {
        case ACC_SAVINGS:       return MAX_DAILY_WITHDRAW_SAVINGS;
        case ACC_CURRENT:       return MAX_DAILY_WITHDRAW_CURRENT;
        case ACC_FIXED_DEPOSIT: return MAX_DAILY_WITHDRAW_FD;
        default:                return 0.0;
    }
}

double getAccountBaseInterestRate(AccountType type) {
    switch (type) {
        case ACC_SAVINGS:       return RATE_SAVINGS;
        case ACC_CURRENT:       return RATE_CURRENT;
        case ACC_FIXED_DEPOSIT: return RATE_FIXED_DEPOSIT;
        default:                return 0.0;
    }
}

const char *customerTypeToStr(CustomerType type) {
    switch (type) {
        case CUST_PREMIUM:        return "Premium";
        case CUST_REGULAR:        return "Regular";
        case CUST_SENIOR_CITIZEN: return "Senior Citizen";
        default:                  return "Unknown";
    }
}

int strToCustomerType(const char *str, CustomerType *out) {
    if (equalsIgnoreCase(str, "Premium"))        { *out = CUST_PREMIUM;        return 1; }
    if (equalsIgnoreCase(str, "Regular"))        { *out = CUST_REGULAR;        return 1; }
    if (equalsIgnoreCase(str, "Senior Citizen")) { *out = CUST_SENIOR_CITIZEN; return 1; }
    return 0;
}

double getCustomerInterestBonus(CustomerType type) {
    return (type == CUST_SENIOR_CITIZEN) ? SENIOR_BONUS_RATE : 0.0;
}

double getEffectiveInterestRate(AccountType accType, CustomerType custType) {
    return getAccountBaseInterestRate(accType) + getCustomerInterestBonus(custType);
}

const char *accountStatusToStr(AccountStatus status) {
    switch (status) {
        case STATUS_ACTIVE: return "ACTIVE";
        case STATUS_CLOSED: return "CLOSED";
        default:            return "UNKNOWN";
    }
}

int strToAccountStatus(const char *str, AccountStatus *out) {
    if (equalsIgnoreCase(str, "ACTIVE")) { *out = STATUS_ACTIVE; return 1; }
    if (equalsIgnoreCase(str, "CLOSED")) { *out = STATUS_CLOSED; return 1; }
    return 0;
}

const char *fdStatusToStr(FDStatus status) {
    switch (status) {
        case FD_ACTIVE:  return "ACTIVE";
        case FD_MATURED: return "MATURED";
        case FD_CLOSED:  return "CLOSED";
        default:         return "UNKNOWN";
    }
}

int strToFDStatus(const char *str, FDStatus *out) {
    if (equalsIgnoreCase(str, "ACTIVE"))  { *out = FD_ACTIVE;  return 1; }
    if (equalsIgnoreCase(str, "MATURED")) { *out = FD_MATURED; return 1; }
    if (equalsIgnoreCase(str, "CLOSED"))  { *out = FD_CLOSED;  return 1; }
    return 0;
}

const char *transactionTypeToStr(TransactionType type) {
    switch (type) {
        case TXN_DEPOSIT:      return "DEPOSIT";
        case TXN_WITHDRAWAL:   return "WITHDRAWAL";
        case TXN_TRANSFER_OUT: return "TRANSFER_OUT";
        case TXN_TRANSFER_IN:  return "TRANSFER_IN";
        case TXN_INTEREST:     return "INTEREST";
        case TXN_OPENING:      return "OPENING_DEPOSIT";
        case TXN_CLOSING:      return "ACCOUNT_CLOSURE";
        default:               return "UNKNOWN";
    }
}

int strToTransactionType(const char *str, TransactionType *out) {
    if (equalsIgnoreCase(str, "DEPOSIT"))         { *out = TXN_DEPOSIT;      return 1; }
    if (equalsIgnoreCase(str, "WITHDRAWAL"))      { *out = TXN_WITHDRAWAL;   return 1; }
    if (equalsIgnoreCase(str, "TRANSFER_OUT"))    { *out = TXN_TRANSFER_OUT; return 1; }
    if (equalsIgnoreCase(str, "TRANSFER_IN"))     { *out = TXN_TRANSFER_IN;  return 1; }
    if (equalsIgnoreCase(str, "INTEREST"))        { *out = TXN_INTEREST;     return 1; }
    if (equalsIgnoreCase(str, "OPENING_DEPOSIT")) { *out = TXN_OPENING;      return 1; }
    if (equalsIgnoreCase(str, "ACCOUNT_CLOSURE")) { *out = TXN_CLOSING;      return 1; }
    return 0;
}

/* ============================================================================
 * 6. STRING, DATE & TIME UTILITIES
 * ============================================================================ */

void trimString(char *str) {
    char *start = str;
    size_t len;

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
    size_t nLen = strlen(needle);
    if (nLen == 0) {
        return 1;
    }
    for (const char *p = haystack; *p != '\0'; p++) {
        size_t i = 0;
        while (i < nLen && p[i] != '\0' &&
               tolower((unsigned char)p[i]) == tolower((unsigned char)needle[i])) {
            i++;
        }
        if (i == nLen) {
            return 1;
        }
    }
    return 0;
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
    if (month < 1 || month > 12) {
        return 0;
    }
    if (month == 2 && isLeapYear(year)) {
        return 29;
    }
    return days[month - 1];
}

int parseDate(const char *dateStr, int *y, int *m, int *d) {
    int year, month, day;

    if (strlen(dateStr) != 10 || dateStr[4] != '-' || dateStr[7] != '-') {
        return 0;
    }
    for (int i = 0; i < 10; i++) {
        if (i == 4 || i == 7) {
            continue;
        }
        if (!isdigit((unsigned char)dateStr[i])) {
            return 0;
        }
    }
    if (sscanf(dateStr, "%4d-%2d-%2d", &year, &month, &day) != 3) {
        return 0;
    }
    if (year < 1900 || year > 2200 || month < 1 || month > 12) {
        return 0;
    }
    if (day < 1 || day > daysInMonth(year, month)) {
        return 0;
    }

    if (y) *y = year;
    if (m) *m = month;
    if (d) *d = day;
    return 1;
}

int compareDates(const char *d1, const char *d2) {
    /* ISO YYYY-MM-DD strings compare chronologically via strcmp */
    return strcmp(d1, d2);
}

/* Howard Hinnant's civil-date algorithm: exact days since 1970-01-01 */
long dateToSerialDays(int year, int month, int day) {
    int y = year - (month <= 2 ? 1 : 0);
    int era = (y >= 0 ? y : y - 399) / 400;
    unsigned yoe = (unsigned)(y - era * 400);
    unsigned doy = (153 * (unsigned)(month + (month > 2 ? -3 : 9)) + 2) / 5 + (unsigned)day - 1;
    unsigned doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    return (long)era * 146097L + (long)doe - 719468L;
}

long daysBetweenDates(const char *startDate, const char *endDate) {
    int y1, m1, d1, y2, m2, d2;
    if (!parseDate(startDate, &y1, &m1, &d1) || !parseDate(endDate, &y2, &m2, &d2)) {
        return 0;
    }
    return dateToSerialDays(y2, m2, d2) - dateToSerialDays(y1, m1, d1);
}

void addMonthsToDate(const char *startDate, int months, char *outDate, size_t size) {
    int y, m, d;
    if (!parseDate(startDate, &y, &m, &d)) {
        snprintf(outDate, size, "%s", startDate);
        return;
    }
    int totalMonths = (y * 12 + (m - 1)) + months;
    int newY = totalMonths / 12;
    int newM = (totalMonths % 12) + 1;
    int maxDay = daysInMonth(newY, newM);
    int newD = (d > maxDay) ? maxDay : d;
    snprintf(outDate, size, "%04d-%02d-%02d", newY, newM, newD);
}

void getTodayDate(char *buf, size_t size) {
    time_t now = time(NULL);
    struct tm *lt = localtime(&now);
    if (lt != NULL) {
        snprintf(buf, size, "%04d-%02d-%02d",
                 lt->tm_year + 1900, lt->tm_mon + 1, lt->tm_mday);
    } else {
        snprintf(buf, size, "2026-01-01");
    }
}

void getCurrentTimeStr(char *buf, size_t size) {
    time_t now = time(NULL);
    struct tm *lt = localtime(&now);
    if (lt != NULL) {
        snprintf(buf, size, "%02d:%02d:%02d",
                 lt->tm_hour, lt->tm_min, lt->tm_sec);
    } else {
        snprintf(buf, size, "00:00:00");
    }
}

/* ============================================================================
 * 7. SAFE CONSOLE INPUT UTILITIES
 * ============================================================================ */

int readLine(const char *prompt, char *buf, size_t size) {
    if (prompt != NULL) {
        printf("%s", prompt);
        fflush(stdout);
    }
    if (fgets(buf, (int)size, stdin) == NULL) {
        return 0;
    }
    size_t len = strlen(buf);
    if (len > 0 && buf[len - 1] == '\n') {
        buf[len - 1] = '\0';
    } else {
        int ch;
        while ((ch = getchar()) != '\n' && ch != EOF) {
            /* Discard overflow characters on the line */
        }
    }
    trimString(buf);
    return 1;
}

int readIntInRange(const char *prompt, int minVal, int maxVal) {
    char buf[128];
    while (1) {
        if (!readLine(prompt, buf, sizeof(buf))) {
            return -1;
        }
        if (buf[0] == '\0') {
            printf("  [Error] Input cannot be empty. Enter an integer (%d-%d).\n",
                   minVal, maxVal);
            continue;
        }
        char *endPtr = NULL;
        long val = strtol(buf, &endPtr, 10);
        if (*endPtr != '\0') {
            printf("  [Error] Invalid number '%s'. Enter an integer (%d-%d).\n",
                   buf, minVal, maxVal);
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
        if (!readLine(prompt, buf, sizeof(buf))) {
            return 0;
        }
        if (buf[0] == '\0') {
            printf("  [Error] Input cannot be empty. Enter a numeric amount.\n");
            continue;
        }
        char *endPtr = NULL;
        double val = strtod(buf, &endPtr);
        if (*endPtr != '\0') {
            printf("  [Error] Invalid numeric value '%s'. Please enter numbers only.\n", buf);
            continue;
        }
        if (val + MONEY_EPS < minVal || val - MONEY_EPS > maxVal) {
            printf("  [Error] Amount must be between Rs. %.2f and Rs. %.2f.\n", minVal, maxVal);
            continue;
        }
        *outVal = val;
        return 1;
    }
}

int readValidatedString(const char *prompt, char *buf, size_t size, int allowEmpty) {
    char tmp[LINE_BUF_SIZE];
    while (1) {
        if (!readLine(prompt, tmp, sizeof(tmp))) {
            return 0;
        }
        if (!allowEmpty && tmp[0] == '\0') {
            printf("  [Error] This field cannot be empty.\n");
            continue;
        }
        if (strchr(tmp, '|') != NULL) {
            printf("  [Error] The '|' character is reserved for file storage and not allowed.\n");
            continue;
        }
        if (strlen(tmp) >= size) {
            printf("  [Error] Input is too long (maximum %zu characters).\n", size - 1);
            continue;
        }
        strcpy(buf, tmp);
        return 1;
    }
}

int readValidatedPhone(const char *prompt, char *buf, size_t size) {
    char tmp[64];
    while (1) {
        if (!readLine(prompt, tmp, sizeof(tmp))) {
            return 0;
        }
        if (tmp[0] == '\0') {
            printf("  [Error] Phone number cannot be empty.\n");
            continue;
        }
        int digits = 0;
        int valid = 1;
        for (size_t i = 0; tmp[i] != '\0'; i++) {
            unsigned char c = (unsigned char)tmp[i];
            if (isdigit(c)) {
                digits++;
            } else if (c != '+' && c != '-' && c != ' ') {
                valid = 0;
                break;
            }
        }
        if (!valid || digits < 7 || digits > 15 || strlen(tmp) >= size) {
            printf("  [Error] Enter a valid phone number (7-15 digits; +, -, spaces allowed).\n");
            continue;
        }
        strcpy(buf, tmp);
        return 1;
    }
}

int readValidDate(const char *prompt, char *buf, size_t size, const char *defaultDate) {
    char tmp[64];
    while (1) {
        if (!readLine(prompt, tmp, sizeof(tmp))) {
            return 0;
        }
        if (tmp[0] == '\0' && defaultDate != NULL) {
            snprintf(buf, size, "%s", defaultDate);
            return 1;
        }
        if (!parseDate(tmp, NULL, NULL, NULL)) {
            printf("  [Error] Invalid date '%s'. Use valid calendar format YYYY-MM-DD.\n", tmp);
            continue;
        }
        snprintf(buf, size, "%s", tmp);
        return 1;
    }
}

int readYesNo(const char *prompt) {
    char buf[32];
    while (1) {
        if (!readLine(prompt, buf, sizeof(buf))) {
            return 0;
        }
        if (equalsIgnoreCase(buf, "y") || equalsIgnoreCase(buf, "yes")) {
            return 1;
        }
        if (equalsIgnoreCase(buf, "n") || equalsIgnoreCase(buf, "no")) {
            return 0;
        }
        printf("  [Error] Please enter Y (Yes) or N (No).\n");
    }
}

/* ============================================================================
 * 8. ID GENERATORS, LOOKUPS & CALCULATION HELPERS
 * ============================================================================ */

void generateCustomerId(char *buf, size_t size) {
    do {
        snprintf(buf, size, "C%03d", nextCustomerSeq++);
    } while (findCustomerById(buf) != -1);
}

void generateAccountNumber(char *buf, size_t size) {
    do {
        snprintf(buf, size, "ACC%04d", nextAccountSeq++);
    } while (findAccountByNumber(buf) != -1);
}

void generateFDId(char *buf, size_t size) {
    snprintf(buf, size, "FD%04d", nextFDSeq++);
}

void generateTransactionId(char *buf, size_t size) {
    snprintf(buf, size, "TXN%05d", nextTxnSeq++);
}

int findCustomerById(const char *customerId) {
    for (int i = 0; i < customerCount; i++) {
        if (equalsIgnoreCase(customers[i].customerId, customerId)) {
            return i;
        }
    }
    return -1;
}

int findAccountByNumber(const char *accountNumber) {
    for (int i = 0; i < accountCount; i++) {
        if (equalsIgnoreCase(accounts[i].accountNumber, accountNumber)) {
            return i;
        }
    }
    return -1;
}

int findFDByAccountNumber(const char *accountNumber) {
    for (int i = 0; i < fdCount; i++) {
        if (equalsIgnoreCase(fixedDeposits[i].accountNumber, accountNumber)) {
            return i;
        }
    }
    return -1;
}

double getDailyWithdrawnAmount(const char *accountNumber, const char *date) {
    double total = 0.0;
    for (int i = 0; i < transactionCount; i++) {
        if (transactions[i].type == TXN_WITHDRAWAL &&
            equalsIgnoreCase(transactions[i].accountNumber, accountNumber) &&
            strcmp(transactions[i].date, date) == 0) {
            total += transactions[i].amount;
        }
    }
    return total;
}

double calculateSimpleAnnualInterest(double balance, double annualRate) {
    if (balance <= 0.0 || annualRate <= 0.0) {
        return 0.0;
    }
    return balance * (annualRate / 100.0);
}

double calculateFDMaturityAmount(double principal, double annualRate, int termMonths) {
    double years = (double)termMonths / 12.0;
    return principal + (principal * (annualRate / 100.0) * years);
}

/* ============================================================================
 * 9. FILE LOADING & SAVING FUNCTIONS (PART D)
 * ============================================================================ */

void loadCustomers(void) {
    FILE *fp = fopen(FILE_CUSTOMERS, "r");
    if (fp == NULL) {
        return; /* First run: file will be created when first customer is saved */
    }

    char line[LINE_BUF_SIZE];
    while (fgets(line, sizeof(line), fp) != NULL && customerCount < MAX_CUSTOMERS) {
        trimString(line);
        if (line[0] == '\0' || line[0] == '#') {
            continue;
        }

        char *fields[10];
        int n = splitPipeFields(line, fields, 10);
        if (n < 7) {
            continue;
        }

        Customer c;
        memset(&c, 0, sizeof(c));
        snprintf(c.customerId, sizeof(c.customerId), "%s", fields[0]);
        snprintf(c.name, sizeof(c.name), "%s", fields[1]);
        snprintf(c.nic, sizeof(c.nic), "%s", fields[2]);
        snprintf(c.phone, sizeof(c.phone), "%s", fields[3]);
        snprintf(c.address, sizeof(c.address), "%s", fields[4]);
        if (!strToCustomerType(fields[5], &c.type)) {
            continue;
        }
        snprintf(c.registeredDate, sizeof(c.registeredDate), "%s", fields[6]);

        if (findCustomerById(c.customerId) != -1) {
            continue;
        }
        customers[customerCount++] = c;

        if ((c.customerId[0] == 'C' || c.customerId[0] == 'c') &&
            isdigit((unsigned char)c.customerId[1])) {
            int seq = atoi(c.customerId + 1);
            if (seq >= nextCustomerSeq) {
                nextCustomerSeq = seq + 1;
            }
        }
    }
    fclose(fp);
}

void loadAccounts(void) {
    FILE *fp = fopen(FILE_ACCOUNTS, "r");
    if (fp == NULL) {
        return;
    }

    char line[LINE_BUF_SIZE];
    while (fgets(line, sizeof(line), fp) != NULL && accountCount < MAX_ACCOUNTS) {
        trimString(line);
        if (line[0] == '\0' || line[0] == '#') {
            continue;
        }

        char *fields[14];
        int n = splitPipeFields(line, fields, 14);
        if (n < 12) {
            continue;
        }

        Account acc;
        memset(&acc, 0, sizeof(acc));
        snprintf(acc.accountNumber, sizeof(acc.accountNumber), "%s", fields[0]);
        snprintf(acc.customerId, sizeof(acc.customerId), "%s", fields[1]);
        if (!strToAccountType(fields[2], &acc.type)) {
            continue;
        }
        acc.balance = strtod(fields[3], NULL);
        acc.minBalance = strtod(fields[4], NULL);
        acc.maxDailyWithdrawal = strtod(fields[5], NULL);
        acc.interestRate = strtod(fields[6], NULL);
        acc.dailyWithdrawn = strtod(fields[7], NULL);
        snprintf(acc.lastWithdrawalDate, sizeof(acc.lastWithdrawalDate), "%s", fields[8]);
        snprintf(acc.openDate, sizeof(acc.openDate), "%s", fields[9]);
        if (!strToAccountStatus(fields[10], &acc.status)) {
            continue;
        }
        snprintf(acc.closeDate, sizeof(acc.closeDate), "%s", fields[11]);

        if (findAccountByNumber(acc.accountNumber) != -1) {
            continue;
        }
        accounts[accountCount++] = acc;

        if (strlen(acc.accountNumber) > 3 &&
            tolower((unsigned char)acc.accountNumber[0]) == 'a' &&
            tolower((unsigned char)acc.accountNumber[1]) == 'c' &&
            tolower((unsigned char)acc.accountNumber[2]) == 'c' &&
            isdigit((unsigned char)acc.accountNumber[3])) {
            int seq = atoi(acc.accountNumber + 3);
            if (seq >= nextAccountSeq) {
                nextAccountSeq = seq + 1;
            }
        }
    }
    fclose(fp);
}

void loadFixedDeposits(void) {
    FILE *fp = fopen(FILE_FIXED_DEPOSITS, "r");
    if (fp == NULL) {
        return;
    }

    char line[LINE_BUF_SIZE];
    while (fgets(line, sizeof(line), fp) != NULL && fdCount < MAX_FIXED_DEPOSITS) {
        trimString(line);
        if (line[0] == '\0' || line[0] == '#') {
            continue;
        }

        char *fields[12];
        int n = splitPipeFields(line, fields, 12);
        if (n < 10) {
            continue;
        }

        FixedDeposit fd;
        memset(&fd, 0, sizeof(fd));
        snprintf(fd.fdId, sizeof(fd.fdId), "%s", fields[0]);
        snprintf(fd.accountNumber, sizeof(fd.accountNumber), "%s", fields[1]);
        snprintf(fd.customerId, sizeof(fd.customerId), "%s", fields[2]);
        fd.principalAmount = strtod(fields[3], NULL);
        fd.interestRate = strtod(fields[4], NULL);
        fd.termMonths = atoi(fields[5]);
        snprintf(fd.startDate, sizeof(fd.startDate), "%s", fields[6]);
        snprintf(fd.maturityDate, sizeof(fd.maturityDate), "%s", fields[7]);
        fd.maturityAmount = strtod(fields[8], NULL);
        if (!strToFDStatus(fields[9], &fd.status)) {
            continue;
        }

        fixedDeposits[fdCount++] = fd;

        if (strlen(fd.fdId) > 2 &&
            tolower((unsigned char)fd.fdId[0]) == 'f' &&
            tolower((unsigned char)fd.fdId[1]) == 'd' &&
            isdigit((unsigned char)fd.fdId[2])) {
            int seq = atoi(fd.fdId + 2);
            if (seq >= nextFDSeq) {
                nextFDSeq = seq + 1;
            }
        }
    }
    fclose(fp);
}

void loadTransactions(void) {
    FILE *fp = fopen(FILE_TRANSACTIONS, "r");
    if (fp == NULL) {
        return;
    }

    char line[LINE_BUF_SIZE];
    while (fgets(line, sizeof(line), fp) != NULL && transactionCount < MAX_TRANSACTIONS) {
        trimString(line);
        if (line[0] == '\0' || line[0] == '#') {
            continue;
        }

        char *fields[12];
        int n = splitPipeFields(line, fields, 12);
        if (n < 10) {
            continue;
        }

        Transaction t;
        memset(&t, 0, sizeof(t));
        snprintf(t.transactionId, sizeof(t.transactionId), "%s", fields[0]);
        snprintf(t.accountNumber, sizeof(t.accountNumber), "%s", fields[1]);
        snprintf(t.relatedAccount, sizeof(t.relatedAccount), "%s", fields[2]);
        if (!strToTransactionType(fields[3], &t.type)) {
            continue;
        }
        t.amount = strtod(fields[4], NULL);
        t.balanceBefore = strtod(fields[5], NULL);
        t.balanceAfter = strtod(fields[6], NULL);
        snprintf(t.date, sizeof(t.date), "%s", fields[7]);
        snprintf(t.timeStr, sizeof(t.timeStr), "%s", fields[8]);
        snprintf(t.remarks, sizeof(t.remarks), "%s", fields[9]);

        transactions[transactionCount++] = t;

        if (strlen(t.transactionId) > 3 &&
            tolower((unsigned char)t.transactionId[0]) == 't' &&
            tolower((unsigned char)t.transactionId[1]) == 'x' &&
            tolower((unsigned char)t.transactionId[2]) == 'n' &&
            isdigit((unsigned char)t.transactionId[3])) {
            int seq = atoi(t.transactionId + 3);
            if (seq >= nextTxnSeq) {
                nextTxnSeq = seq + 1;
            }
        }
    }
    fclose(fp);
}

void loadAllData(void) {
    loadCustomers();
    loadAccounts();
    loadFixedDeposits();
    loadTransactions();
}

/* Atomic write helper: write to temp file, verify no write errors, remove & rename */
static int atomicReplaceFile(const char *tmpFile, const char *targetFile) {
    remove(targetFile); /* Needed on Windows where rename() fails if target exists */
    if (rename(tmpFile, targetFile) != 0) {
        return 0;
    }
    return 1;
}

int saveCustomers(void) {
    const char *tmpFile = "customers.tmp";
    FILE *fp = fopen(tmpFile, "w");
    if (fp == NULL) {
        printf("  [Error] Unable to open '%s' for saving customer records.\n", tmpFile);
        return 0;
    }

    fprintf(fp, "# CustomerID|Name|NIC|Phone|Address|CustomerType|RegisteredDate\n");
    for (int i = 0; i < customerCount; i++) {
        const Customer *c = &customers[i];
        fprintf(fp, "%s|%s|%s|%s|%s|%s|%s\n",
                c->customerId, c->name, c->nic, c->phone,
                c->address, customerTypeToStr(c->type), c->registeredDate);
    }

    if (ferror(fp)) {
        fclose(fp);
        remove(tmpFile);
        return 0;
    }
    fclose(fp);
    return atomicReplaceFile(tmpFile, FILE_CUSTOMERS);
}

int saveAccounts(void) {
    const char *tmpFile = "accounts.tmp";
    FILE *fp = fopen(tmpFile, "w");
    if (fp == NULL) {
        printf("  [Error] Unable to open '%s' for saving account records.\n", tmpFile);
        return 0;
    }

    fprintf(fp, "# AccountNumber|CustomerID|AccountType|Balance|MinBalance|MaxDailyWithdrawal|InterestRate|DailyWithdrawn|LastWithdrawalDate|OpenDate|Status|CloseDate\n");
    for (int i = 0; i < accountCount; i++) {
        const Account *a = &accounts[i];
        fprintf(fp, "%s|%s|%s|%.2f|%.2f|%.2f|%.2f|%.2f|%s|%s|%s|%s\n",
                a->accountNumber, a->customerId, accountTypeToStr(a->type),
                a->balance, a->minBalance, a->maxDailyWithdrawal,
                a->interestRate, a->dailyWithdrawn, a->lastWithdrawalDate,
                a->openDate, accountStatusToStr(a->status), a->closeDate);
    }

    if (ferror(fp)) {
        fclose(fp);
        remove(tmpFile);
        return 0;
    }
    fclose(fp);
    return atomicReplaceFile(tmpFile, FILE_ACCOUNTS);
}

int saveFixedDeposits(void) {
    const char *tmpFile = "fixed_deposits.tmp";
    FILE *fp = fopen(tmpFile, "w");
    if (fp == NULL) {
        printf("  [Error] Unable to open '%s' for saving fixed deposit records.\n", tmpFile);
        return 0;
    }

    fprintf(fp, "# FDID|AccountNumber|CustomerID|Principal|InterestRate|TermMonths|StartDate|MaturityDate|MaturityAmount|Status\n");
    for (int i = 0; i < fdCount; i++) {
        const FixedDeposit *fd = &fixedDeposits[i];
        fprintf(fp, "%s|%s|%s|%.2f|%.2f|%d|%s|%s|%.2f|%s\n",
                fd->fdId, fd->accountNumber, fd->customerId,
                fd->principalAmount, fd->interestRate, fd->termMonths,
                fd->startDate, fd->maturityDate, fd->maturityAmount,
                fdStatusToStr(fd->status));
    }

    if (ferror(fp)) {
        fclose(fp);
        remove(tmpFile);
        return 0;
    }
    fclose(fp);
    return atomicReplaceFile(tmpFile, FILE_FIXED_DEPOSITS);
}

int saveAllStateData(void) {
    int ok1 = saveCustomers();
    int ok2 = saveAccounts();
    int ok3 = saveFixedDeposits();
    /* NOTE: transactions.txt is append-only and is intentionally NEVER overwritten here. */
    return ok1 && ok2 && ok3;
}

static int fileNeedsHeader(const char *filename) {
    FILE *fp = fopen(filename, "r");
    if (fp == NULL) {
        return 1;
    }
    int ch = fgetc(fp);
    fclose(fp);
    return (ch == EOF);
}

int appendTransactionRecord(const Transaction *txn) {
    int writeHeader = fileNeedsHeader(FILE_TRANSACTIONS);
    FILE *fp = fopen(FILE_TRANSACTIONS, "a");
    if (fp == NULL) {
        printf("  [Error] Unable to append to '%s'.\n", FILE_TRANSACTIONS);
        return 0;
    }

    if (writeHeader) {
        fprintf(fp, "# TransactionID|AccountNumber|RelatedAccount|Type|Amount|BalanceBefore|BalanceAfter|Date|Time|Remarks\n");
    }
    fprintf(fp, "%s|%s|%s|%s|%.2f|%.2f|%.2f|%s|%s|%s\n",
            txn->transactionId, txn->accountNumber, txn->relatedAccount,
            transactionTypeToStr(txn->type), txn->amount,
            txn->balanceBefore, txn->balanceAfter,
            txn->date, txn->timeStr, txn->remarks);

    int ok = !ferror(fp);
    if (fclose(fp) != 0) {
        ok = 0;
    }
    return ok;
}

int appendTransferTransactionPair(const Transaction *outTxn, const Transaction *inTxn) {
    int writeHeader = fileNeedsHeader(FILE_TRANSACTIONS);
    FILE *fp = fopen(FILE_TRANSACTIONS, "a");
    if (fp == NULL) {
        printf("  [Error] Unable to append transfer records to '%s'.\n", FILE_TRANSACTIONS);
        return 0;
    }

    if (writeHeader) {
        fprintf(fp, "# TransactionID|AccountNumber|RelatedAccount|Type|Amount|BalanceBefore|BalanceAfter|Date|Time|Remarks\n");
    }
    fprintf(fp, "%s|%s|%s|%s|%.2f|%.2f|%.2f|%s|%s|%s\n",
            outTxn->transactionId, outTxn->accountNumber, outTxn->relatedAccount,
            transactionTypeToStr(outTxn->type), outTxn->amount,
            outTxn->balanceBefore, outTxn->balanceAfter,
            outTxn->date, outTxn->timeStr, outTxn->remarks);
    fprintf(fp, "%s|%s|%s|%s|%.2f|%.2f|%.2f|%s|%s|%s\n",
            inTxn->transactionId, inTxn->accountNumber, inTxn->relatedAccount,
            transactionTypeToStr(inTxn->type), inTxn->amount,
            inTxn->balanceBefore, inTxn->balanceAfter,
            inTxn->date, inTxn->timeStr, inTxn->remarks);

    int ok = !ferror(fp);
    if (fclose(fp) != 0) {
        ok = 0;
    }
    return ok;
}

/* ============================================================================
 * 10. DISPLAY & RECEIPT HELPERS
 * ============================================================================ */

void printAccountConfigTable(void) {
    printf("\n+---------------+------------------+------------------------+----------------+\n");
    printf("| Account Type  | Minimum Balance  | Max Daily Withdrawal   | Base Rate/Year |\n");
    printf("+---------------+------------------+------------------------+----------------+\n");
    printf("| Savings       | Rs. %12.2f | Rs. %18.2f | %12.2f%%  |\n",
           MIN_BAL_SAVINGS, MAX_DAILY_WITHDRAW_SAVINGS, RATE_SAVINGS);
    printf("| Current       | Rs. %12.2f | Rs. %18.2f | %12.2f%%  |\n",
           MIN_BAL_CURRENT, MAX_DAILY_WITHDRAW_CURRENT, RATE_CURRENT);
    printf("| Fixed Deposit | Rs. %12.2f | Blocked before maturity| %12.2f%%  |\n",
           MIN_BAL_FIXED_DEPOSIT, RATE_FIXED_DEPOSIT);
    printf("+---------------+------------------+------------------------+----------------+\n");
    printf("Note: Senior Citizen customers receive an additional +%.1f%% annual interest.\n",
           SENIOR_BONUS_RATE);
}

void printCustomerSummary(const Customer *c) {
    printf("  Customer ID     : %s\n", c->customerId);
    printf("  Full Name       : %s\n", c->name);
    printf("  NIC / ID No.    : %s\n", c->nic);
    printf("  Phone           : %s\n", c->phone);
    printf("  Address         : %s\n", c->address);
    printf("  Customer Type   : %s%s\n", customerTypeToStr(c->type),
           (c->type == CUST_SENIOR_CITIZEN) ? " (+1.0% Bonus Interest)" : "");
    printf("  Registered Date : %s\n", c->registeredDate);
}

void printAccountRow(const Account *acc) {
    int cIdx = findCustomerById(acc->customerId);
    const char *custName = (cIdx != -1) ? customers[cIdx].name : "Unknown";
    const char *custType = (cIdx != -1) ? customerTypeToStr(customers[cIdx].type) : "Unknown";

    printf("%-10s | %-8s | %-18.18s | %-14s | %-13s | %13.2f | %5.2f%% | %-6s\n",
           acc->accountNumber,
           acc->customerId,
           custName,
           custType,
           accountTypeToStr(acc->type),
           acc->balance,
           acc->interestRate,
           accountStatusToStr(acc->status));
}

void printAccountDetails(const Account *acc) {
    int cIdx = findCustomerById(acc->customerId);
    char today[12];
    getTodayDate(today, sizeof(today));

    printf("\n--------------------------------------------------------------------\n");
    printf("  ACCOUNT DETAILS : %s [%s]\n", acc->accountNumber, accountStatusToStr(acc->status));
    printf("--------------------------------------------------------------------\n");
    if (cIdx != -1) {
        printf("  Account Holder   : %s (%s - %s)\n",
               customers[cIdx].name, customers[cIdx].customerId,
               customerTypeToStr(customers[cIdx].type));
        printf("  Phone / NIC      : %s | %s\n", customers[cIdx].phone, customers[cIdx].nic);
    } else {
        printf("  Customer ID      : %s\n", acc->customerId);
    }
    printf("  Account Type     : %s\n", accountTypeToStr(acc->type));
    printf("  Current Balance  : Rs. %.2f\n", acc->balance);
    printf("  Minimum Balance  : Rs. %.2f\n", acc->minBalance);
    if (acc->type == ACC_FIXED_DEPOSIT) {
        printf("  Daily Limit      : Not allowed before maturity\n");
    } else {
        double usedToday = getDailyWithdrawnAmount(acc->accountNumber, today);
        double remDaily = acc->maxDailyWithdrawal - usedToday;
        if (remDaily < 0.0) remDaily = 0.0;
        double maxWithdrawable = acc->balance - acc->minBalance;
        if (maxWithdrawable < 0.0) maxWithdrawable = 0.0;
        if (maxWithdrawable > remDaily) maxWithdrawable = remDaily;

        printf("  Daily Limit      : Rs. %.2f (Used Today: Rs. %.2f | Remaining: Rs. %.2f)\n",
               acc->maxDailyWithdrawal, usedToday, remDaily);
        printf("  Withdrawable Now : Rs. %.2f\n",
               (acc->status == STATUS_ACTIVE) ? maxWithdrawable : 0.0);
    }
    printf("  Annual Interest  : %.2f%% (Est. Yearly: Rs. %.2f)\n",
           acc->interestRate,
           (acc->status == STATUS_ACTIVE)
               ? calculateSimpleAnnualInterest(acc->balance, acc->interestRate)
               : 0.0);
    printf("  Opened Date      : %s\n", acc->openDate);
    if (acc->status == STATUS_CLOSED) {
        printf("  Closed Date      : %s\n", acc->closeDate);
    }

    if (acc->type == ACC_FIXED_DEPOSIT) {
        int fdIdx = findFDByAccountNumber(acc->accountNumber);
        if (fdIdx != -1) {
            const FixedDeposit *fd = &fixedDeposits[fdIdx];
            printf("  --- Fixed Deposit Details ---\n");
            printf("  FD ID            : %s [%s]\n", fd->fdId, fdStatusToStr(fd->status));
            printf("  Principal Amount : Rs. %.2f\n", fd->principalAmount);
            printf("  Term Duration    : %d month(s)\n", fd->termMonths);
            printf("  Start Date       : %s\n", fd->startDate);
            printf("  Maturity Date    : %s\n", fd->maturityDate);
            printf("  Maturity Amount  : Rs. %.2f\n", fd->maturityAmount);
        }
    }
    printf("--------------------------------------------------------------------\n");
}

void printTransactionReceipt(const Transaction *txn, const Account *acc, const Customer *cust) {
    printf("\n+==============================================================+\n");
    printf("|                  BANK TRANSACTION RECEIPT                    |\n");
    printf("+==============================================================+\n");
    printf("| Transaction ID  : %-42s |\n", txn->transactionId);
    printf("| Date & Time     : %-10s  %-30s |\n", txn->date, txn->timeStr);
    printf("| Type            : %-42s |\n", transactionTypeToStr(txn->type));
    printf("| Account Number  : %-42s |\n", acc->accountNumber);
    printf("| Account Type    : %-42s |\n", accountTypeToStr(acc->type));
    if (cust != NULL) {
        printf("| Customer        : %-25.25s (%-14s) |\n",
               cust->name, customerTypeToStr(cust->type));
    }
    printf("+--------------------------------------------------------------+\n");
    printf("| Balance Before  : Rs. %38.2f |\n", txn->balanceBefore);
    printf("| Transaction Amt : Rs. %38.2f |\n", txn->amount);
    printf("| Balance After   : Rs. %38.2f |\n", txn->balanceAfter);
    printf("+--------------------------------------------------------------+\n");
    printf("| Remarks         : %-42.42s |\n", txn->remarks);
    printf("+==============================================================+\n");
}

void printTransferReceipt(const Transaction *outTxn, const Transaction *inTxn,
                          const Account *srcAcc, const Account *dstAcc) {
    int srcCustIdx = findCustomerById(srcAcc->customerId);
    int dstCustIdx = findCustomerById(dstAcc->customerId);
    const char *srcName = (srcCustIdx != -1) ? customers[srcCustIdx].name : "Unknown";
    const char *dstName = (dstCustIdx != -1) ? customers[dstCustIdx].name : "Unknown";

    printf("\n+==============================================================+\n");
    printf("|                   FUND TRANSFER RECEIPT                      |\n");
    printf("+==============================================================+\n");
    printf("| Date & Time     : %-10s  %-30s |\n", outTxn->date, outTxn->timeStr);
    printf("| Debit Txn ID    : %-42s |\n", outTxn->transactionId);
    printf("| Credit Txn ID   : %-42s |\n", inTxn->transactionId);
    printf("| Transfer Amount : Rs. %38.2f |\n", outTxn->amount);
    printf("+--------------------------------------------------------------+\n");
    printf("| FROM ACCOUNT    : %-12s (%-27.27s) |\n", srcAcc->accountNumber, srcName);
    printf("|   Bal. Before   : Rs. %38.2f |\n", outTxn->balanceBefore);
    printf("|   Bal. After    : Rs. %38.2f |\n", outTxn->balanceAfter);
    printf("+--------------------------------------------------------------+\n");
    printf("| TO ACCOUNT      : %-12s (%-27.27s) |\n", dstAcc->accountNumber, dstName);
    printf("|   Bal. Before   : Rs. %38.2f |\n", inTxn->balanceBefore);
    printf("|   Bal. After    : Rs. %38.2f |\n", inTxn->balanceAfter);
    printf("+--------------------------------------------------------------+\n");
    printf("| Remarks         : %-42.42s |\n", outTxn->remarks);
    printf("+==============================================================+\n");
}

/* ============================================================================
 * 11. CORE MENU OPERATIONS
 * ============================================================================ */

/* --- 11.1 Register Customer, Create Account & Close Account (Option 1) --- */

int registerCustomerInteractive(char *createdCustomerId, size_t idBufSize) {
    if (customerCount >= MAX_CUSTOMERS) {
        printf("\n  [Error] Maximum customer capacity (%d) reached.\n", MAX_CUSTOMERS);
        return -1;
    }

    printf("\n--- Register New Customer ---\n");
    Customer c;
    memset(&c, 0, sizeof(c));

    char inputId[20];
    while (1) {
        if (!readValidatedString("Enter Customer ID (leave blank to auto-generate): ",
                                 inputId, sizeof(inputId), 1)) {
            return -1;
        }
        if (inputId[0] == '\0') {
            generateCustomerId(c.customerId, sizeof(c.customerId));
            printf("  -> Auto-generated Customer ID: %s\n", c.customerId);
            break;
        }
        if (findCustomerById(inputId) != -1) {
            printf("  [Error] Customer ID '%s' already exists. Choose a unique ID.\n", inputId);
            continue;
        }
        snprintf(c.customerId, sizeof(c.customerId), "%s", inputId);
        break;
    }

    if (!readValidatedString("Enter Customer Full Name: ", c.name, sizeof(c.name), 0)) return -1;
    if (!readValidatedString("Enter NIC / Passport Number: ", c.nic, sizeof(c.nic), 0)) return -1;
    if (!readValidatedPhone("Enter Phone Number: ", c.phone, sizeof(c.phone))) return -1;
    if (!readValidatedString("Enter Address: ", c.address, sizeof(c.address), 0)) return -1;

    printf("\nSelect Customer Type:\n");
    printf("  1. Premium        (Standard Interest Rates)\n");
    printf("  2. Regular        (Standard Interest Rates)\n");
    printf("  3. Senior Citizen (+1.0%% Additional Annual Interest)\n");
    int typeChoice = readIntInRange("Enter Customer Type (1-3): ", 1, 3);
    if (typeChoice == -1) return -1;
    c.type = (CustomerType)(typeChoice - 1);

    char today[12];
    getTodayDate(today, sizeof(today));
    snprintf(c.registeredDate, sizeof(c.registeredDate), "%s", today);

    customers[customerCount] = c;
    customerCount++;

    if (!saveCustomers()) {
        customerCount--;
        printf("  [Error] Failed to save customer record to '%s'. Registration aborted.\n",
               FILE_CUSTOMERS);
        return -1;
    }

    if (createdCustomerId != NULL && idBufSize > 0) {
        snprintf(createdCustomerId, idBufSize, "%s", c.customerId);
    }

    printf("\n[Success] Customer registered successfully!\n");
    printCustomerSummary(&c);
    return customerCount - 1;
}

void createAccountForCustomer(void) {
    if (accountCount >= MAX_ACCOUNTS) {
        printf("\n  [Error] Maximum account capacity (%d) reached.\n", MAX_ACCOUNTS);
        return;
    }
    if (transactionCount >= MAX_TRANSACTIONS) {
        printf("\n  [Error] Transaction log is at maximum capacity (%d).\n", MAX_TRANSACTIONS);
        return;
    }

    printf("\n--- Open New Bank Account ---\n");
    printAccountConfigTable();

    int custIdx = -1;
    if (customerCount == 0) {
        printf("\n[Info] No customers registered yet. Registering a customer first...\n");
        custIdx = registerCustomerInteractive(NULL, 0);
        if (custIdx == -1) {
            return;
        }
    } else {
        printf("\nCustomer Selection:\n");
        printf("  1. Use an Existing Customer ID\n");
        printf("  2. Register a New Customer Now\n");
        int sel = readIntInRange("Select option (1-2): ", 1, 2);
        if (sel == -1) return;

        if (sel == 2) {
            custIdx = registerCustomerInteractive(NULL, 0);
            if (custIdx == -1) return;
        } else {
            char custId[20];
            if (!readValidatedString("Enter Existing Customer ID: ", custId, sizeof(custId), 0)) {
                return;
            }
            custIdx = findCustomerById(custId);
            if (custIdx == -1) {
                printf("  [Error] Customer ID '%s' not found.\n", custId);
                return;
            }
            printf("  -> Customer Found: %s (%s)\n",
                   customers[custIdx].name, customerTypeToStr(customers[custIdx].type));
        }
    }

    const Customer *cust = &customers[custIdx];

    printf("\nSelect Account Type:\n");
    printf("  1. Savings       (Min: Rs. %.2f | Daily Limit: Rs. %.2f | Rate: %.2f%%)\n",
           MIN_BAL_SAVINGS, MAX_DAILY_WITHDRAW_SAVINGS,
           getEffectiveInterestRate(ACC_SAVINGS, cust->type));
    printf("  2. Current       (Min: Rs. %.2f | Daily Limit: Rs. %.2f | Rate: %.2f%%)\n",
           MIN_BAL_CURRENT, MAX_DAILY_WITHDRAW_CURRENT,
           getEffectiveInterestRate(ACC_CURRENT, cust->type));
    printf("  3. Fixed Deposit (Min: Rs. %.2f | Locked until maturity | Rate: %.2f%%)\n",
           MIN_BAL_FIXED_DEPOSIT,
           getEffectiveInterestRate(ACC_FIXED_DEPOSIT, cust->type));

    int accChoice = readIntInRange("Enter Account Type (1-3): ", 1, 3);
    if (accChoice == -1) return;
    AccountType accType = (AccountType)(accChoice - 1);

    if (accType == ACC_FIXED_DEPOSIT && fdCount >= MAX_FIXED_DEPOSITS) {
        printf("  [Error] Maximum Fixed Deposit capacity (%d) reached.\n", MAX_FIXED_DEPOSITS);
        return;
    }

    Account acc;
    memset(&acc, 0, sizeof(acc));

    char accNumInput[24];
    while (1) {
        if (!readValidatedString("Enter Unique Account Number (leave blank to auto-generate): ",
                                 accNumInput, sizeof(accNumInput), 1)) {
            return;
        }
        if (accNumInput[0] == '\0') {
            generateAccountNumber(acc.accountNumber, sizeof(acc.accountNumber));
            printf("  -> Auto-generated Account Number: %s\n", acc.accountNumber);
            break;
        }
        if (findAccountByNumber(accNumInput) != -1) {
            printf("  [Error] Account Number '%s' already exists. Account numbers must be unique.\n",
                   accNumInput);
            continue;
        }
        snprintf(acc.accountNumber, sizeof(acc.accountNumber), "%s", accNumInput);
        break;
    }

    double minBal = getAccountMinBalance(accType);
    double initialDeposit = 0.0;
    printf("  Minimum Opening Deposit for %s: Rs. %.2f\n", accountTypeToStr(accType), minBal);
    while (1) {
        if (!readDoubleInRange("Enter Initial Deposit Amount (Rs.): ",
                               0.01, MAX_TRANSACTION_AMOUNT, &initialDeposit)) {
            return;
        }
        if (initialDeposit + MONEY_EPS < minBal) {
            printf("  [Business Rule] Initial deposit must be at least the minimum balance (Rs. %.2f).\n",
                   minBal);
            continue;
        }
        break;
    }

    char today[12];
    char openDate[12];
    getTodayDate(today, sizeof(today));
    char datePrompt[80];
    snprintf(datePrompt, sizeof(datePrompt),
             "Enter Account Open Date YYYY-MM-DD (Enter for %s): ", today);
    if (!readValidDate(datePrompt, openDate, sizeof(openDate), today)) {
        return;
    }

    FixedDeposit fd;
    memset(&fd, 0, sizeof(fd));
    if (accType == ACC_FIXED_DEPOSIT) {
        int termMonths = readIntInRange("Enter Fixed Deposit Term in Months (1-120, e.g. 6, 12, 24): ",
                                        1, 120);
        if (termMonths == -1) return;

        generateFDId(fd.fdId, sizeof(fd.fdId));
        snprintf(fd.accountNumber, sizeof(fd.accountNumber), "%s", acc.accountNumber);
        snprintf(fd.customerId, sizeof(fd.customerId), "%s", cust->customerId);
        fd.principalAmount = initialDeposit;
        fd.interestRate = getEffectiveInterestRate(ACC_FIXED_DEPOSIT, cust->type);
        fd.termMonths = termMonths;
        snprintf(fd.startDate, sizeof(fd.startDate), "%s", openDate);
        addMonthsToDate(openDate, termMonths, fd.maturityDate, sizeof(fd.maturityDate));
        fd.maturityAmount = calculateFDMaturityAmount(fd.principalAmount, fd.interestRate, termMonths);
        fd.status = FD_ACTIVE;
    }

    snprintf(acc.customerId, sizeof(acc.customerId), "%s", cust->customerId);
    acc.type = accType;
    acc.balance = initialDeposit;
    acc.minBalance = minBal;
    acc.maxDailyWithdrawal = getAccountMaxDailyWithdrawal(accType);
    acc.interestRate = getEffectiveInterestRate(accType, cust->type);
    acc.dailyWithdrawn = 0.0;
    snprintf(acc.lastWithdrawalDate, sizeof(acc.lastWithdrawalDate), "NONE");
    snprintf(acc.openDate, sizeof(acc.openDate), "%s", openDate);
    acc.status = STATUS_ACTIVE;
    snprintf(acc.closeDate, sizeof(acc.closeDate), "NONE");

    Transaction txn;
    memset(&txn, 0, sizeof(txn));
    generateTransactionId(txn.transactionId, sizeof(txn.transactionId));
    snprintf(txn.accountNumber, sizeof(txn.accountNumber), "%s", acc.accountNumber);
    snprintf(txn.relatedAccount, sizeof(txn.relatedAccount), "NONE");
    txn.type = TXN_OPENING;
    txn.amount = initialDeposit;
    txn.balanceBefore = 0.0;
    txn.balanceAfter = initialDeposit;
    snprintf(txn.date, sizeof(txn.date), "%s", openDate);
    getCurrentTimeStr(txn.timeStr, sizeof(txn.timeStr));
    if (accType == ACC_FIXED_DEPOSIT) {
        snprintf(txn.remarks, sizeof(txn.remarks),
                 "FD Opening (%s, %d mos, Matures %s)", fd.fdId, fd.termMonths, fd.maturityDate);
    } else {
        snprintf(txn.remarks, sizeof(txn.remarks), "Initial account opening deposit");
    }

    /* Commit state files and transaction history with rollback protection */
    accounts[accountCount] = acc;
    accountCount++;
    if (accType == ACC_FIXED_DEPOSIT) {
        fixedDeposits[fdCount] = fd;
        fdCount++;
    }

    if (!saveAccounts() || (accType == ACC_FIXED_DEPOSIT && !saveFixedDeposits())) {
        accountCount--;
        if (accType == ACC_FIXED_DEPOSIT) fdCount--;
        printf("  [Error] Failed to persist account state files. Account creation rolled back.\n");
        return;
    }

    if (!appendTransactionRecord(&txn)) {
        accountCount--;
        if (accType == ACC_FIXED_DEPOSIT) fdCount--;
        saveAccounts();
        if (accType == ACC_FIXED_DEPOSIT) saveFixedDeposits();
        printf("  [Error] Failed to log opening transaction. Account creation rolled back.\n");
        return;
    }
    transactions[transactionCount++] = txn;

    printf("\n[Success] %s account '%s' created successfully!\n",
           accountTypeToStr(acc.type), acc.accountNumber);
    if (accType == ACC_FIXED_DEPOSIT) {
        printf("  Fixed Deposit ID : %s\n", fd.fdId);
        printf("  Maturity Date    : %s (%d months)\n", fd.maturityDate, fd.termMonths);
        printf("  Maturity Amount  : Rs. %.2f (at %.2f%% p.a.)\n",
               fd.maturityAmount, fd.interestRate);
    }
    printTransactionReceipt(&txn, &acc, cust);
}

void closeAccount(void) {
    printf("\n--- Close Bank Account ---\n");
    if (accountCount == 0) {
        printf("  [Info] No accounts exist in the system.\n");
        return;
    }
    if (transactionCount >= MAX_TRANSACTIONS) {
        printf("  [Error] Transaction log is full.\n");
        return;
    }

    char accNum[24];
    if (!readValidatedString("Enter Account Number to Close: ", accNum, sizeof(accNum), 0)) {
        return;
    }
    int idx = findAccountByNumber(accNum);
    if (idx == -1) {
        printf("  [Error] Account '%s' not found.\n", accNum);
        return;
    }

    Account *acc = &accounts[idx];
    if (acc->status == STATUS_CLOSED) {
        printf("  [Error] Account '%s' is already CLOSED (closed on %s).\n",
               acc->accountNumber, acc->closeDate);
        return;
    }

    printAccountDetails(acc);

    char today[12];
    char closeDate[12];
    getTodayDate(today, sizeof(today));
    char datePrompt[80];
    snprintf(datePrompt, sizeof(datePrompt),
             "Enter Closure Date YYYY-MM-DD (Enter for %s): ", today);
    if (!readValidDate(datePrompt, closeDate, sizeof(closeDate), today)) {
        return;
    }

    int fdIdx = -1;
    double payoutAmount = acc->balance;
    double fdInterestEarned = 0.0;

    if (acc->type == ACC_FIXED_DEPOSIT) {
        fdIdx = findFDByAccountNumber(acc->accountNumber);
        if (fdIdx != -1) {
            FixedDeposit *fd = &fixedDeposits[fdIdx];
            if (compareDates(closeDate, fd->maturityDate) < 0) {
                long remDays = daysBetweenDates(closeDate, fd->maturityDate);
                printf("  [Business Rule] Fixed Deposit '%s' cannot be withdrawn or closed before maturity!\n",
                       fd->fdId);
                printf("                  Maturity Date: %s (%ld day(s) remaining).\n",
                       fd->maturityDate, remDays);
                return;
            }
            fdInterestEarned = fd->maturityAmount - fd->principalAmount;
            payoutAmount = fd->maturityAmount;
            printf("\n  [FD Matured] Maturity Date (%s) reached!\n", fd->maturityDate);
            printf("               Principal: Rs. %.2f | Interest Earned: Rs. %.2f | Total Payout: Rs. %.2f\n",
                   fd->principalAmount, fdInterestEarned, payoutAmount);
        }
    }

    printf("\n  Final Payout to Customer: Rs. %.2f\n", payoutAmount);
    if (!readYesNo("Confirm permanent closure of this account? (Y/N): ")) {
        printf("  [Info] Account closure cancelled.\n");
        return;
    }

    char reason[80];
    if (!readValidatedString("Enter Closure Reason (optional, Enter for default): ",
                             reason, sizeof(reason), 1)) {
        return;
    }
    if (reason[0] == '\0') {
        snprintf(reason, sizeof(reason),
                 (acc->type == ACC_FIXED_DEPOSIT) ? "FD maturity redemption and closure"
                                                  : "Customer requested account closure");
    }

    Account origAcc = *acc;
    FixedDeposit origFD;
    if (fdIdx != -1) {
        origFD = fixedDeposits[fdIdx];
    }

    Transaction txn;
    memset(&txn, 0, sizeof(txn));
    generateTransactionId(txn.transactionId, sizeof(txn.transactionId));
    snprintf(txn.accountNumber, sizeof(txn.accountNumber), "%s", acc->accountNumber);
    snprintf(txn.relatedAccount, sizeof(txn.relatedAccount), "NONE");
    txn.type = TXN_CLOSING;
    txn.amount = payoutAmount;
    txn.balanceBefore = acc->balance;
    txn.balanceAfter = 0.0;
    snprintf(txn.date, sizeof(txn.date), "%s", closeDate);
    getCurrentTimeStr(txn.timeStr, sizeof(txn.timeStr));
    snprintf(txn.remarks, sizeof(txn.remarks), "%s", reason);

    acc->balance = 0.0;
    acc->status = STATUS_CLOSED;
    snprintf(acc->closeDate, sizeof(acc->closeDate), "%s", closeDate);
    if (fdIdx != -1) {
        fixedDeposits[fdIdx].status = FD_CLOSED;
    }

    if (!saveAccounts() || (fdIdx != -1 && !saveFixedDeposits())) {
        *acc = origAcc;
        if (fdIdx != -1) fixedDeposits[fdIdx] = origFD;
        printf("  [Error] Failed to save closure state. Closure aborted.\n");
        return;
    }

    if (!appendTransactionRecord(&txn)) {
        *acc = origAcc;
        if (fdIdx != -1) fixedDeposits[fdIdx] = origFD;
        saveAccounts();
        if (fdIdx != -1) saveFixedDeposits();
        printf("  [Error] Failed to log closure transaction. Closure rolled back.\n");
        return;
    }
    transactions[transactionCount++] = txn;

    int cIdx = findCustomerById(acc->customerId);
    printf("\n[Success] Account '%s' closed. Disbursed Rs. %.2f to customer.\n",
           acc->accountNumber, payoutAmount);
    printTransactionReceipt(&txn, acc, (cIdx != -1) ? &customers[cIdx] : NULL);
}

void listAllCustomers(void) {
    printf("\n--- Registered Customers (%d) ---\n", customerCount);
    if (customerCount == 0) {
        printf("  [Info] No customers registered yet.\n");
        return;
    }

    printf("%-8s | %-22s | %-15s | %-14s | %-14s | %-10s\n",
           "Cust ID", "Name", "NIC / ID", "Phone", "Type", "Registered");
    printf("---------+------------------------+-----------------+----------------+----------------+-----------\n");
    for (int i = 0; i < customerCount; i++) {
        const Customer *c = &customers[i];
        printf("%-8s | %-22.22s | %-15.15s | %-14.14s | %-14s | %-10s\n",
               c->customerId, c->name, c->nic, c->phone,
               customerTypeToStr(c->type), c->registeredDate);
    }
}

void createAccountMenu(void) {
    printf("\n--- Account & Customer Management ---\n");
    printf("  1. Register New Customer\n");
    printf("  2. Open New Account (Savings / Current / Fixed Deposit)\n");
    printf("  3. Close an Existing Account\n");
    printf("  4. View All Registered Customers\n");
    printf("  5. Back to Main Menu\n");

    int sub = readIntInRange("Select option (1-5): ", 1, 5);
    switch (sub) {
        case 1: registerCustomerInteractive(NULL, 0); break;
        case 2: createAccountForCustomer();           break;
        case 3: closeAccount();                       break;
        case 4: listAllCustomers();                   break;
        default: break;
    }
}

/* --- 11.2 Deposit Money (Option 2) --- */

void depositMoney(void) {
    printf("\n--- Deposit Money ---\n");
    if (accountCount == 0) {
        printf("  [Info] No accounts exist yet. Create an account first.\n");
        return;
    }
    if (transactionCount >= MAX_TRANSACTIONS) {
        printf("  [Error] Transaction history capacity reached.\n");
        return;
    }

    char accNum[24];
    if (!readValidatedString("Enter Account Number: ", accNum, sizeof(accNum), 0)) {
        return;
    }
    int idx = findAccountByNumber(accNum);
    if (idx == -1) {
        printf("  [Error] Account '%s' not found.\n", accNum);
        return;
    }

    Account *acc = &accounts[idx];
    if (acc->status != STATUS_ACTIVE) {
        printf("  [Error] Account '%s' is CLOSED. Deposits are not permitted.\n",
               acc->accountNumber);
        return;
    }
    if (acc->type == ACC_FIXED_DEPOSIT) {
        printf("  [Business Rule] Additional ad-hoc deposits into an existing Fixed Deposit are not allowed.\n");
        printf("                  Please open a new Fixed Deposit account for additional investments.\n");
        return;
    }

    int cIdx = findCustomerById(acc->customerId);
    printf("  Account Holder  : %s (%s)\n",
           (cIdx != -1) ? customers[cIdx].name : "Unknown",
           accountTypeToStr(acc->type));
    printf("  Current Balance : Rs. %.2f\n", acc->balance);

    double amount = 0.0;
    while (1) {
        if (!readDoubleInRange("Enter Deposit Amount (Rs.): ",
                               -MAX_TRANSACTION_AMOUNT, MAX_TRANSACTION_AMOUNT, &amount)) {
            return;
        }
        if (amount <= MONEY_EPS) {
            printf("  [Business Rule] Deposit amount must be strictly greater than zero.\n");
            continue;
        }
        break;
    }

    char today[12];
    char txnDate[12];
    getTodayDate(today, sizeof(today));
    char datePrompt[80];
    snprintf(datePrompt, sizeof(datePrompt),
             "Enter Transaction Date YYYY-MM-DD (Enter for %s): ", today);
    if (!readValidDate(datePrompt, txnDate, sizeof(txnDate), today)) {
        return;
    }

    char remarks[100];
    if (!readValidatedString("Enter Remarks (optional, Enter for 'Cash Deposit'): ",
                             remarks, sizeof(remarks), 1)) {
        return;
    }
    if (remarks[0] == '\0') {
        snprintf(remarks, sizeof(remarks), "Cash Deposit");
    }

    Account origAcc = *acc;
    Transaction txn;
    memset(&txn, 0, sizeof(txn));
    generateTransactionId(txn.transactionId, sizeof(txn.transactionId));
    snprintf(txn.accountNumber, sizeof(txn.accountNumber), "%s", acc->accountNumber);
    snprintf(txn.relatedAccount, sizeof(txn.relatedAccount), "NONE");
    txn.type = TXN_DEPOSIT;
    txn.amount = amount;
    txn.balanceBefore = acc->balance;
    txn.balanceAfter = acc->balance + amount;
    snprintf(txn.date, sizeof(txn.date), "%s", txnDate);
    getCurrentTimeStr(txn.timeStr, sizeof(txn.timeStr));
    snprintf(txn.remarks, sizeof(txn.remarks), "%s", remarks);

    acc->balance = txn.balanceAfter;

    if (!saveAccounts()) {
        *acc = origAcc;
        printf("  [Error] Failed to save updated balance. Deposit cancelled.\n");
        return;
    }
    if (!appendTransactionRecord(&txn)) {
        *acc = origAcc;
        saveAccounts();
        printf("  [Error] Failed to append transaction record. Deposit rolled back.\n");
        return;
    }
    transactions[transactionCount++] = txn;

    printf("\n[Success] Deposited Rs. %.2f into account '%s'.\n", amount, acc->accountNumber);
    printTransactionReceipt(&txn, acc, (cIdx != -1) ? &customers[cIdx] : NULL);
}

/* --- 11.3 Withdraw Money (Option 3) --- */

void withdrawMoney(void) {
    printf("\n--- Withdraw Money ---\n");
    if (accountCount == 0) {
        printf("  [Info] No accounts exist yet.\n");
        return;
    }
    if (transactionCount >= MAX_TRANSACTIONS) {
        printf("  [Error] Transaction history capacity reached.\n");
        return;
    }

    char accNum[24];
    if (!readValidatedString("Enter Account Number: ", accNum, sizeof(accNum), 0)) {
        return;
    }
    int idx = findAccountByNumber(accNum);
    if (idx == -1) {
        printf("  [Error] Account '%s' not found.\n", accNum);
        return;
    }

    Account *acc = &accounts[idx];
    if (acc->status != STATUS_ACTIVE) {
        printf("  [Error] Account '%s' is CLOSED. Withdrawals are not permitted.\n",
               acc->accountNumber);
        return;
    }

    int cIdx = findCustomerById(acc->customerId);
    char today[12];
    char txnDate[12];
    getTodayDate(today, sizeof(today));
    char datePrompt[80];
    snprintf(datePrompt, sizeof(datePrompt),
             "Enter Transaction Date YYYY-MM-DD (Enter for %s): ", today);
    if (!readValidDate(datePrompt, txnDate, sizeof(txnDate), today)) {
        return;
    }

    /* Special handling for Fixed Deposit maturity rule */
    if (acc->type == ACC_FIXED_DEPOSIT) {
        int fdIdx = findFDByAccountNumber(acc->accountNumber);
        if (fdIdx == -1) {
            printf("  [Error] Fixed Deposit metadata not found for '%s'.\n", acc->accountNumber);
            return;
        }
        FixedDeposit *fd = &fixedDeposits[fdIdx];
        if (compareDates(txnDate, fd->maturityDate) < 0) {
            long remDays = daysBetweenDates(txnDate, fd->maturityDate);
            printf("\n  [Business Rule] Fixed deposits cannot be withdrawn before maturity!\n");
            printf("                  FD ID         : %s\n", fd->fdId);
            printf("                  Start Date    : %s\n", fd->startDate);
            printf("                  Maturity Date : %s (%ld day(s) remaining)\n",
                   fd->maturityDate, remDays);
            return;
        }

        /* FD has matured: allow full maturity redemption and closure */
        printf("\n  [FD Matured] Fixed Deposit '%s' matured on %s!\n", fd->fdId, fd->maturityDate);
        printf("               Principal       : Rs. %.2f\n", fd->principalAmount);
        printf("               Maturity Amount : Rs. %.2f (Interest: Rs. %.2f)\n",
               fd->maturityAmount, fd->maturityAmount - fd->principalAmount);
        if (!readYesNo("Redeem full maturity amount and close this Fixed Deposit? (Y/N): ")) {
            printf("  [Info] Maturity withdrawal cancelled.\n");
            return;
        }

        Account origAcc = *acc;
        FixedDeposit origFD = *fd;

        Transaction txn;
        memset(&txn, 0, sizeof(txn));
        generateTransactionId(txn.transactionId, sizeof(txn.transactionId));
        snprintf(txn.accountNumber, sizeof(txn.accountNumber), "%s", acc->accountNumber);
        snprintf(txn.relatedAccount, sizeof(txn.relatedAccount), "NONE");
        txn.type = TXN_WITHDRAWAL;
        txn.amount = fd->maturityAmount;
        txn.balanceBefore = acc->balance;
        txn.balanceAfter = 0.0;
        snprintf(txn.date, sizeof(txn.date), "%s", txnDate);
        getCurrentTimeStr(txn.timeStr, sizeof(txn.timeStr));
        snprintf(txn.remarks, sizeof(txn.remarks), "FD Maturity Redemption (%s)", fd->fdId);

        acc->balance = 0.0;
        acc->status = STATUS_CLOSED;
        snprintf(acc->closeDate, sizeof(acc->closeDate), "%s", txnDate);
        fd->status = FD_MATURED;

        if (!saveAccounts() || !saveFixedDeposits()) {
            *acc = origAcc;
            *fd = origFD;
            printf("  [Error] Failed to save FD redemption state.\n");
            return;
        }
        if (!appendTransactionRecord(&txn)) {
            *acc = origAcc;
            *fd = origFD;
            saveAccounts();
            saveFixedDeposits();
            printf("  [Error] Failed to append FD redemption transaction. Rolled back.\n");
            return;
        }
        transactions[transactionCount++] = txn;

        printf("\n[Success] Matured Fixed Deposit redeemed: Rs. %.2f paid out.\n",
               fd->maturityAmount);
        printTransactionReceipt(&txn, acc, (cIdx != -1) ? &customers[cIdx] : NULL);
        return;
    }

    /* Savings / Current Account Withdrawal */
    double alreadyWithdrawn = getDailyWithdrawnAmount(acc->accountNumber, txnDate);
    double remainingDaily = acc->maxDailyWithdrawal - alreadyWithdrawn;
    if (remainingDaily < 0.0) remainingDaily = 0.0;
    double availableAboveMin = acc->balance - acc->minBalance;
    if (availableAboveMin < 0.0) availableAboveMin = 0.0;

    printf("  Account Holder      : %s (%s)\n",
           (cIdx != -1) ? customers[cIdx].name : "Unknown",
           accountTypeToStr(acc->type));
    printf("  Current Balance     : Rs. %.2f\n", acc->balance);
    printf("  Minimum Balance     : Rs. %.2f (Available to withdraw: Rs. %.2f)\n",
           acc->minBalance, availableAboveMin);
    printf("  Daily Limit (%s): Rs. %.2f | Used: Rs. %.2f | Remaining: Rs. %.2f\n",
           txnDate, acc->maxDailyWithdrawal, alreadyWithdrawn, remainingDaily);

    double amount = 0.0;
    if (!readDoubleInRange("Enter Withdrawal Amount (Rs.): ",
                           -MAX_TRANSACTION_AMOUNT, MAX_TRANSACTION_AMOUNT, &amount)) {
        return;
    }
    if (amount <= MONEY_EPS) {
        printf("  [Business Rule] Withdrawal amount must be greater than zero.\n");
        return;
    }
    if (amount - MONEY_EPS > acc->balance) {
        printf("  [Business Rule] Insufficient balance! Available balance is Rs. %.2f.\n",
               acc->balance);
        return;
    }
    if ((acc->balance - amount) + MONEY_EPS < acc->minBalance) {
        printf("  [Business Rule] Minimum balance of Rs. %.2f must be maintained for %s accounts.\n",
               acc->minBalance, accountTypeToStr(acc->type));
        printf("                  Maximum withdrawable keeping minimum balance: Rs. %.2f.\n",
               availableAboveMin);
        return;
    }
    if ((alreadyWithdrawn + amount) - MONEY_EPS > acc->maxDailyWithdrawal) {
        printf("  [Business Rule] Exceeds maximum daily withdrawal limit of Rs. %.2f for %s accounts.\n",
               acc->maxDailyWithdrawal, accountTypeToStr(acc->type));
        printf("                  Already withdrawn on %s: Rs. %.2f | Remaining limit: Rs. %.2f.\n",
               txnDate, alreadyWithdrawn, remainingDaily);
        return;
    }

    char remarks[100];
    if (!readValidatedString("Enter Remarks (optional, Enter for 'Cash Withdrawal'): ",
                             remarks, sizeof(remarks), 1)) {
        return;
    }
    if (remarks[0] == '\0') {
        snprintf(remarks, sizeof(remarks), "Cash Withdrawal");
    }

    Account origAcc = *acc;
    Transaction txn;
    memset(&txn, 0, sizeof(txn));
    generateTransactionId(txn.transactionId, sizeof(txn.transactionId));
    snprintf(txn.accountNumber, sizeof(txn.accountNumber), "%s", acc->accountNumber);
    snprintf(txn.relatedAccount, sizeof(txn.relatedAccount), "NONE");
    txn.type = TXN_WITHDRAWAL;
    txn.amount = amount;
    txn.balanceBefore = acc->balance;
    txn.balanceAfter = acc->balance - amount;
    snprintf(txn.date, sizeof(txn.date), "%s", txnDate);
    getCurrentTimeStr(txn.timeStr, sizeof(txn.timeStr));
    snprintf(txn.remarks, sizeof(txn.remarks), "%s", remarks);

    acc->balance = txn.balanceAfter;
    acc->dailyWithdrawn = alreadyWithdrawn + amount;
    snprintf(acc->lastWithdrawalDate, sizeof(acc->lastWithdrawalDate), "%s", txnDate);

    if (!saveAccounts()) {
        *acc = origAcc;
        printf("  [Error] Failed to save updated balance. Withdrawal cancelled.\n");
        return;
    }
    if (!appendTransactionRecord(&txn)) {
        *acc = origAcc;
        saveAccounts();
        printf("  [Error] Failed to append withdrawal record. Withdrawal rolled back.\n");
        return;
    }
    transactions[transactionCount++] = txn;

    printf("\n[Success] Withdrawn Rs. %.2f from account '%s'.\n", amount, acc->accountNumber);
    printTransactionReceipt(&txn, acc, (cIdx != -1) ? &customers[cIdx] : NULL);
}

/* --- 11.4 Transfer Money Between Accounts (Option 4 - Atomic) --- */

void transferMoney(void) {
    printf("\n--- Transfer Money Between Accounts ---\n");
    if (accountCount < 2) {
        printf("  [Info] At least two accounts are required to perform a transfer.\n");
        return;
    }
    if (transactionCount + 2 > MAX_TRANSACTIONS) {
        printf("  [Error] Insufficient transaction log capacity for a transfer pair.\n");
        return;
    }

    char srcNum[24], dstNum[24];
    if (!readValidatedString("Enter Source (From) Account Number: ", srcNum, sizeof(srcNum), 0)) {
        return;
    }
    int srcIdx = findAccountByNumber(srcNum);
    if (srcIdx == -1) {
        printf("  [Error] Source account '%s' not found. Transfer aborted (no records changed).\n",
               srcNum);
        return;
    }

    if (!readValidatedString("Enter Destination (To) Account Number: ", dstNum, sizeof(dstNum), 0)) {
        return;
    }
    int dstIdx = findAccountByNumber(dstNum);
    if (dstIdx == -1) {
        printf("  [Error] Destination account '%s' not found. Transfer aborted (no records changed).\n",
               dstNum);
        return;
    }

    if (srcIdx == dstIdx) {
        printf("  [Business Rule] Source and destination accounts cannot be the same.\n");
        return;
    }

    Account *src = &accounts[srcIdx];
    Account *dst = &accounts[dstIdx];

    if (src->status != STATUS_ACTIVE) {
        printf("  [Error] Source account '%s' is CLOSED. Transfer aborted.\n", src->accountNumber);
        return;
    }
    if (dst->status != STATUS_ACTIVE) {
        printf("  [Error] Destination account '%s' is CLOSED. Transfer aborted.\n",
               dst->accountNumber);
        return;
    }
    if (src->type == ACC_FIXED_DEPOSIT) {
        printf("  [Business Rule] Transfers out of a Fixed Deposit account are not allowed.\n");
        return;
    }
    if (dst->type == ACC_FIXED_DEPOSIT) {
        printf("  [Business Rule] Transfers into an existing Fixed Deposit account are not allowed.\n");
        return;
    }

    double availableAboveMin = src->balance - src->minBalance;
    if (availableAboveMin < 0.0) availableAboveMin = 0.0;

    printf("  From Account : %s (%s) | Balance: Rs. %.2f | Transferable: Rs. %.2f\n",
           src->accountNumber, accountTypeToStr(src->type), src->balance, availableAboveMin);
    printf("  To Account   : %s (%s) | Balance: Rs. %.2f\n",
           dst->accountNumber, accountTypeToStr(dst->type), dst->balance);

    double amount = 0.0;
    if (!readDoubleInRange("Enter Transfer Amount (Rs.): ",
                           -MAX_TRANSACTION_AMOUNT, MAX_TRANSACTION_AMOUNT, &amount)) {
        return;
    }
    if (amount <= MONEY_EPS) {
        printf("  [Business Rule] Transfer amount must be strictly greater than zero.\n");
        return;
    }
    if (amount - MONEY_EPS > src->balance) {
        printf("  [Business Rule] Insufficient balance in '%s' (Available: Rs. %.2f).\n",
               src->accountNumber, src->balance);
        printf("                  Transfer aborted cleanly; neither account was modified.\n");
        return;
    }
    if ((src->balance - amount) + MONEY_EPS < src->minBalance) {
        printf("  [Business Rule] Transfer would violate minimum balance (Rs. %.2f) on '%s'.\n",
               src->minBalance, src->accountNumber);
        printf("                  Maximum transferable amount: Rs. %.2f. Transfer aborted.\n",
               availableAboveMin);
        return;
    }

    char today[12];
    char txnDate[12];
    getTodayDate(today, sizeof(today));
    char datePrompt[80];
    snprintf(datePrompt, sizeof(datePrompt),
             "Enter Transfer Date YYYY-MM-DD (Enter for %s): ", today);
    if (!readValidDate(datePrompt, txnDate, sizeof(txnDate), today)) {
        return;
    }

    char remarks[96];
    if (!readValidatedString("Enter Transfer Reference / Remarks (optional): ",
                             remarks, sizeof(remarks), 1)) {
        return;
    }
    if (remarks[0] == '\0') {
        snprintf(remarks, sizeof(remarks), "Fund Transfer");
    }

    /* Atomic Commit with Snapshot Rollback */
    Account origSrc = *src;
    Account origDst = *dst;
    char nowTime[10];
    getCurrentTimeStr(nowTime, sizeof(nowTime));

    Transaction outTxn, inTxn;
    memset(&outTxn, 0, sizeof(outTxn));
    memset(&inTxn, 0, sizeof(inTxn));

    generateTransactionId(outTxn.transactionId, sizeof(outTxn.transactionId));
    snprintf(outTxn.accountNumber, sizeof(outTxn.accountNumber), "%s", src->accountNumber);
    snprintf(outTxn.relatedAccount, sizeof(outTxn.relatedAccount), "%s", dst->accountNumber);
    outTxn.type = TXN_TRANSFER_OUT;
    outTxn.amount = amount;
    outTxn.balanceBefore = src->balance;
    outTxn.balanceAfter = src->balance - amount;
    snprintf(outTxn.date, sizeof(outTxn.date), "%s", txnDate);
    snprintf(outTxn.timeStr, sizeof(outTxn.timeStr), "%s", nowTime);
    snprintf(outTxn.remarks, sizeof(outTxn.remarks), "To %s: %s", dst->accountNumber, remarks);

    generateTransactionId(inTxn.transactionId, sizeof(inTxn.transactionId));
    snprintf(inTxn.accountNumber, sizeof(inTxn.accountNumber), "%s", dst->accountNumber);
    snprintf(inTxn.relatedAccount, sizeof(inTxn.relatedAccount), "%s", src->accountNumber);
    inTxn.type = TXN_TRANSFER_IN;
    inTxn.amount = amount;
    inTxn.balanceBefore = dst->balance;
    inTxn.balanceAfter = dst->balance + amount;
    snprintf(inTxn.date, sizeof(inTxn.date), "%s", txnDate);
    snprintf(inTxn.timeStr, sizeof(inTxn.timeStr), "%s", nowTime);
    snprintf(inTxn.remarks, sizeof(inTxn.remarks), "From %s: %s", src->accountNumber, remarks);

    /* Step 1: Update both accounts in memory and atomically replace accounts.txt */
    src->balance = outTxn.balanceAfter;
    dst->balance = inTxn.balanceAfter;

    if (!saveAccounts()) {
        *src = origSrc;
        *dst = origDst;
        printf("  [Error] Failed to save account balances. Transfer rolled back completely.\n");
        return;
    }

    /* Step 2: Append both debit & credit transactions together */
    if (!appendTransferTransactionPair(&outTxn, &inTxn)) {
        *src = origSrc;
        *dst = origDst;
        saveAccounts();
        printf("  [Error] Failed to record transfer history. Both accounts rolled back.\n");
        return;
    }

    transactions[transactionCount++] = outTxn;
    transactions[transactionCount++] = inTxn;

    printf("\n[Success] Transferred Rs. %.2f from '%s' to '%s'. Both accounts updated.\n",
           amount, src->accountNumber, dst->accountNumber);
    printTransferReceipt(&outTxn, &inTxn, src, dst);
}

/* --- 11.5 Check Account Balance (Option 5) --- */

void checkBalance(void) {
    printf("\n--- Check Account Balance ---\n");
    if (accountCount == 0) {
        printf("  [Info] No accounts exist yet.\n");
        return;
    }

    char accNum[24];
    if (!readValidatedString("Enter Account Number: ", accNum, sizeof(accNum), 0)) {
        return;
    }
    int idx = findAccountByNumber(accNum);
    if (idx == -1) {
        printf("  [Error] Account '%s' not found.\n", accNum);
        return;
    }

    printAccountDetails(&accounts[idx]);
}

/* --- 11.6 Search Accounts (Option 6) --- */

static void printAccountTableHeader(void) {
    printf("\n%-10s | %-8s | %-18s | %-14s | %-13s | %13s | %6s | %-6s\n",
           "Account No", "Cust ID", "Customer Name", "Cust Type",
           "Account Type", "Balance (Rs.)", "Rate", "Status");
    printf("-----------+----------+--------------------+----------------+---------------+---------------+--------+-------\n");
}

void searchAccountMenu(void) {
    printf("\n--- Search & Browse Accounts ---\n");
    printf("  1. Search by Account Number\n");
    printf("  2. Search by Customer ID\n");
    printf("  3. Search by Customer Name (partial match)\n");
    printf("  4. Filter by Account Type\n");
    printf("  5. List All Accounts\n");
    printf("  6. Close an Account\n");
    printf("  7. Back to Main Menu\n");

    int sub = readIntInRange("Select option (1-7): ", 1, 7);
    if (sub == -1 || sub == 7) {
        return;
    }

    if (sub == 6) {
        closeAccount();
        return;
    }

    if (accountCount == 0) {
        printf("  [Info] No accounts exist in the system.\n");
        return;
    }

    if (sub == 1) {
        char accNum[24];
        if (!readValidatedString("Enter Account Number: ", accNum, sizeof(accNum), 0)) return;
        int idx = findAccountByNumber(accNum);
        if (idx == -1) {
            printf("  [Info] No account found with number '%s'.\n", accNum);
        } else {
            printAccountDetails(&accounts[idx]);
        }
    } else if (sub == 2) {
        char custId[20];
        if (!readValidatedString("Enter Customer ID: ", custId, sizeof(custId), 0)) return;
        int cIdx = findCustomerById(custId);
        if (cIdx != -1) {
            printf("\n");
            printCustomerSummary(&customers[cIdx]);
        }
        int found = 0;
        double totalBal = 0.0;
        for (int i = 0; i < accountCount; i++) {
            if (equalsIgnoreCase(accounts[i].customerId, custId)) {
                if (found == 0) printAccountTableHeader();
                printAccountRow(&accounts[i]);
                if (accounts[i].status == STATUS_ACTIVE) {
                    totalBal += accounts[i].balance;
                }
                found++;
            }
        }
        if (found == 0) {
            printf("  [Info] No accounts found for Customer ID '%s'.\n", custId);
        } else {
            printf("Total Matching Accounts: %d | Combined Active Balance: Rs. %.2f\n",
                   found, totalBal);
        }
    } else if (sub == 3) {
        char query[60];
        if (!readValidatedString("Enter Customer Name (or part of name): ",
                                 query, sizeof(query), 0)) {
            return;
        }
        int found = 0;
        for (int i = 0; i < accountCount; i++) {
            int cIdx = findCustomerById(accounts[i].customerId);
            if (cIdx != -1 && containsIgnoreCase(customers[cIdx].name, query)) {
                if (found == 0) printAccountTableHeader();
                printAccountRow(&accounts[i]);
                found++;
            }
        }
        if (found == 0) {
            printf("  [Info] No accounts matched customer name '%s'.\n", query);
        } else {
            printf("Total Matching Accounts: %d\n", found);
        }
    } else if (sub == 4) {
        printf("  1. Savings\n  2. Current\n  3. Fixed Deposit\n");
        int tChoice = readIntInRange("Select Account Type (1-3): ", 1, 3);
        if (tChoice == -1) return;
        AccountType target = (AccountType)(tChoice - 1);
        int found = 0;
        double sumBal = 0.0;
        for (int i = 0; i < accountCount; i++) {
            if (accounts[i].type == target) {
                if (found == 0) printAccountTableHeader();
                printAccountRow(&accounts[i]);
                if (accounts[i].status == STATUS_ACTIVE) sumBal += accounts[i].balance;
                found++;
            }
        }
        if (found == 0) {
            printf("  [Info] No %s accounts found.\n", accountTypeToStr(target));
        } else {
            printf("Total %s Accounts: %d | Active Balance: Rs. %.2f\n",
                   accountTypeToStr(target), found, sumBal);
        }
    } else if (sub == 5) {
        printAccountTableHeader();
        double totalActive = 0.0;
        for (int i = 0; i < accountCount; i++) {
            printAccountRow(&accounts[i]);
            if (accounts[i].status == STATUS_ACTIVE) {
                totalActive += accounts[i].balance;
            }
        }
        printf("Total Accounts: %d | Total Active Bank Balance: Rs. %.2f\n",
               accountCount, totalActive);
    }
}

/* --- 11.7 View Transaction History (Option 7) --- */

static void printTransactionTableHeader(void) {
    printf("\n%-9s | %-10s | %-8s | %-10s | %-15s | %12s | %12s | %-10s | %s\n",
           "Txn ID", "Date", "Time", "Account", "Type",
           "Amount (Rs.)", "Bal. After", "Related", "Remarks");
    printf("----------+------------+----------+------------+-----------------+--------------+--------------+------------+--------------------\n");
}

static void printTransactionRow(const Transaction *t) {
    printf("%-9s | %-10s | %-8s | %-10s | %-15s | %12.2f | %12.2f | %-10s | %s\n",
           t->transactionId, t->date, t->timeStr, t->accountNumber,
           transactionTypeToStr(t->type), t->amount, t->balanceAfter,
           t->relatedAccount, t->remarks);
}

void viewTransactionHistory(void) {
    printf("\n--- View Transaction History ---\n");
    if (transactionCount == 0) {
        printf("  [Info] No transactions have been recorded yet.\n");
        return;
    }

    printf("  1. View History for a Specific Account\n");
    printf("  2. View All Transactions (Full Bank Ledger)\n");
    printf("  3. View Transactions by Date (YYYY-MM-DD)\n");
    printf("  4. Back to Main Menu\n");

    int sub = readIntInRange("Select option (1-4): ", 1, 4);
    if (sub == -1 || sub == 4) return;

    if (sub == 1) {
        char accNum[24];
        if (!readValidatedString("Enter Account Number: ", accNum, sizeof(accNum), 0)) return;
        int idx = findAccountByNumber(accNum);
        if (idx == -1) {
            printf("  [Error] Account '%s' not found.\n", accNum);
            return;
        }

        int found = 0;
        double sumIn = 0.0, sumOut = 0.0;
        for (int i = 0; i < transactionCount; i++) {
            if (equalsIgnoreCase(transactions[i].accountNumber, accNum)) {
                if (found == 0) printTransactionTableHeader();
                printTransactionRow(&transactions[i]);
                if (transactions[i].type == TXN_DEPOSIT ||
                    transactions[i].type == TXN_OPENING ||
                    transactions[i].type == TXN_TRANSFER_IN ||
                    transactions[i].type == TXN_INTEREST) {
                    sumIn += transactions[i].amount;
                } else {
                    sumOut += transactions[i].amount;
                }
                found++;
            }
        }
        if (found == 0) {
            printf("  [Info] No transactions recorded for account '%s'.\n", accNum);
        } else {
            printf("\nAccount '%s' Summary -> Transactions: %d | Total Credits: Rs. %.2f | Total Debits: Rs. %.2f | Current Balance: Rs. %.2f\n",
                   accounts[idx].accountNumber, found, sumIn, sumOut, accounts[idx].balance);
        }
    } else if (sub == 2) {
        printTransactionTableHeader();
        for (int i = 0; i < transactionCount; i++) {
            printTransactionRow(&transactions[i]);
        }
        printf("\nTotal Recorded Transactions: %d\n", transactionCount);
    } else if (sub == 3) {
        char today[12], targetDate[12];
        getTodayDate(today, sizeof(today));
        char datePrompt[80];
        snprintf(datePrompt, sizeof(datePrompt),
                 "Enter Date YYYY-MM-DD (Enter for %s): ", today);
        if (!readValidDate(datePrompt, targetDate, sizeof(targetDate), today)) return;

        int found = 0;
        for (int i = 0; i < transactionCount; i++) {
            if (strcmp(transactions[i].date, targetDate) == 0) {
                if (found == 0) printTransactionTableHeader();
                printTransactionRow(&transactions[i]);
                found++;
            }
        }
        if (found == 0) {
            printf("  [Info] No transactions found on %s.\n", targetDate);
        } else {
            printf("\nTotal Transactions on %s: %d\n", targetDate, found);
        }
    }
}

/* --- 11.8 Calculate Interest (Option 8) --- */

void calculateInterestMenu(void) {
    printf("\n--- Interest Calculation & Crediting ---\n");
    if (accountCount == 0) {
        printf("  [Info] No accounts exist yet.\n");
        return;
    }

    printf("  1. Calculate Annual Interest for a Single Account (with optional credit)\n");
    printf("  2. Preview Annual Interest Summary for All Active Accounts\n");
    printf("  3. Credit Annual Interest to All Active Savings & Current Accounts\n");
    printf("  4. Back to Main Menu\n");

    int sub = readIntInRange("Select option (1-4): ", 1, 4);
    if (sub == -1 || sub == 4) return;

    if (sub == 1) {
        char accNum[24];
        if (!readValidatedString("Enter Account Number: ", accNum, sizeof(accNum), 0)) return;
        int idx = findAccountByNumber(accNum);
        if (idx == -1) {
            printf("  [Error] Account '%s' not found.\n", accNum);
            return;
        }

        Account *acc = &accounts[idx];
        if (acc->status != STATUS_ACTIVE) {
            printf("  [Info] Account '%s' is CLOSED. No interest accrues on closed accounts.\n",
                   acc->accountNumber);
            return;
        }

        int cIdx = findCustomerById(acc->customerId);
        CustomerType cType = (cIdx != -1) ? customers[cIdx].type : CUST_REGULAR;
        double baseRate = getAccountBaseInterestRate(acc->type);
        double bonusRate = getCustomerInterestBonus(cType);
        double effectiveRate = baseRate + bonusRate;
        double annualInterest = calculateSimpleAnnualInterest(acc->balance, effectiveRate);

        printf("\n+==============================================================+\n");
        printf("|               ANNUAL INTEREST CALCULATION                    |\n");
        printf("+==============================================================+\n");
        printf("| Account Number   : %-41s |\n", acc->accountNumber);
        printf("| Account Holder   : %-24.24s (%-14s) |\n",
               (cIdx != -1) ? customers[cIdx].name : "Unknown",
               customerTypeToStr(cType));
        printf("| Account Type     : %-41s |\n", accountTypeToStr(acc->type));
        printf("| Current Balance  : Rs. %37.2f |\n", acc->balance);
        printf("| Base Rate (p.a.) : %39.2f%%  |\n", baseRate);
        printf("| Senior Bonus     : %39.2f%%  |\n", bonusRate);
        printf("| Effective Rate   : %39.2f%%  |\n", effectiveRate);
        printf("+--------------------------------------------------------------+\n");
        printf("| Annual Interest  : Rs. %37.2f |\n", annualInterest);
        printf("| Monthly Avg Int. : Rs. %37.2f |\n", annualInterest / 12.0);
        printf("| Projected Bal.   : Rs. %37.2f |\n", acc->balance + annualInterest);
        if (acc->type == ACC_FIXED_DEPOSIT) {
            int fdIdx = findFDByAccountNumber(acc->accountNumber);
            if (fdIdx != -1) {
                const FixedDeposit *fd = &fixedDeposits[fdIdx];
                printf("+--------------------------------------------------------------+\n");
                printf("| FD Term / Mature : %2d months (Matures %-10s)           |\n",
                       fd->termMonths, fd->maturityDate);
                printf("| Total FD Int.    : Rs. %37.2f |\n",
                       fd->maturityAmount - fd->principalAmount);
                printf("| Maturity Payout  : Rs. %37.2f |\n", fd->maturityAmount);
            }
        }
        printf("+==============================================================+\n");

        if (acc->type != ACC_FIXED_DEPOSIT && annualInterest > MONEY_EPS) {
            if (readYesNo("Credit this annual interest to the account now? (Y/N): ")) {
                if (transactionCount >= MAX_TRANSACTIONS) {
                    printf("  [Error] Transaction history capacity reached.\n");
                    return;
                }
                char today[12];
                getTodayDate(today, sizeof(today));

                Account origAcc = *acc;
                Transaction txn;
                memset(&txn, 0, sizeof(txn));
                generateTransactionId(txn.transactionId, sizeof(txn.transactionId));
                snprintf(txn.accountNumber, sizeof(txn.accountNumber), "%s", acc->accountNumber);
                snprintf(txn.relatedAccount, sizeof(txn.relatedAccount), "NONE");
                txn.type = TXN_INTEREST;
                txn.amount = annualInterest;
                txn.balanceBefore = acc->balance;
                txn.balanceAfter = acc->balance + annualInterest;
                snprintf(txn.date, sizeof(txn.date), "%s", today);
                getCurrentTimeStr(txn.timeStr, sizeof(txn.timeStr));
                snprintf(txn.remarks, sizeof(txn.remarks),
                         "Annual Interest Credited (%.2f%% p.a.)", effectiveRate);

                acc->balance = txn.balanceAfter;
                if (!saveAccounts()) {
                    *acc = origAcc;
                    printf("  [Error] Failed to save balance after interest calculation.\n");
                    return;
                }
                if (!appendTransactionRecord(&txn)) {
                    *acc = origAcc;
                    saveAccounts();
                    printf("  [Error] Failed to record interest transaction. Rolled back.\n");
                    return;
                }
                transactions[transactionCount++] = txn;
                printf("\n[Success] Credited Rs. %.2f annual interest to '%s'.\n",
                       annualInterest, acc->accountNumber);
                printTransactionReceipt(&txn, acc, (cIdx != -1) ? &customers[cIdx] : NULL);
            }
        } else if (acc->type == ACC_FIXED_DEPOSIT) {
            printf("  [Info] Fixed Deposit interest is disbursed automatically at maturity.\n");
        }
    } else if (sub == 2) {
        printf("\n%-10s | %-18s | %-14s | %-13s | %13s | %6s | %13s\n",
               "Account No", "Customer Name", "Cust Type", "Account Type",
               "Balance (Rs.)", "Rate", "Annual Int.");
        printf("-----------+--------------------+----------------+---------------+---------------+--------+--------------\n");
        int activeCount = 0;
        double totalBal = 0.0, totalAnnualInt = 0.0;
        for (int i = 0; i < accountCount; i++) {
            const Account *acc = &accounts[i];
            if (acc->status != STATUS_ACTIVE) continue;
            int cIdx = findCustomerById(acc->customerId);
            const char *cName = (cIdx != -1) ? customers[cIdx].name : "Unknown";
            const char *cTypeStr = (cIdx != -1) ? customerTypeToStr(customers[cIdx].type) : "Unknown";
            double annInt = calculateSimpleAnnualInterest(acc->balance, acc->interestRate);
            printf("%-10s | %-18.18s | %-14s | %-13s | %13.2f | %5.2f%% | %13.2f\n",
                   acc->accountNumber, cName, cTypeStr, accountTypeToStr(acc->type),
                   acc->balance, acc->interestRate, annInt);
            totalBal += acc->balance;
            totalAnnualInt += annInt;
            activeCount++;
        }
        printf("-----------+--------------------+----------------+---------------+---------------+--------+--------------\n");
        printf("Active Accounts: %d | Total Active Balance: Rs. %.2f | Total Annual Interest: Rs. %.2f\n",
               activeCount, totalBal, totalAnnualInt);
    } else if (sub == 3) {
        int eligible = 0;
        double totalCredit = 0.0;
        for (int i = 0; i < accountCount; i++) {
            if (accounts[i].status == STATUS_ACTIVE && accounts[i].type != ACC_FIXED_DEPOSIT) {
                eligible++;
                totalCredit += calculateSimpleAnnualInterest(accounts[i].balance,
                                                             accounts[i].interestRate);
            }
        }
        if (eligible == 0) {
            printf("  [Info] No active Savings or Current accounts available for interest crediting.\n");
            return;
        }
        if (transactionCount + eligible > MAX_TRANSACTIONS) {
            printf("  [Error] Not enough transaction log space to credit %d accounts.\n", eligible);
            return;
        }
        printf("  Eligible Savings & Current Accounts: %d | Total Interest to Credit: Rs. %.2f\n",
               eligible, totalCredit);
        if (!readYesNo("Proceed with batch annual interest crediting? (Y/N): ")) {
            printf("  [Info] Batch interest crediting cancelled.\n");
            return;
        }

        char today[12], nowTime[10];
        getTodayDate(today, sizeof(today));
        getCurrentTimeStr(nowTime, sizeof(nowTime));

        int creditedCount = 0;
        double creditedSum = 0.0;
        for (int i = 0; i < accountCount; i++) {
            Account *acc = &accounts[i];
            if (acc->status != STATUS_ACTIVE || acc->type == ACC_FIXED_DEPOSIT) {
                continue;
            }
            double interest = calculateSimpleAnnualInterest(acc->balance, acc->interestRate);
            if (interest <= MONEY_EPS) continue;

            Account origAcc = *acc;
            Transaction txn;
            memset(&txn, 0, sizeof(txn));
            generateTransactionId(txn.transactionId, sizeof(txn.transactionId));
            snprintf(txn.accountNumber, sizeof(txn.accountNumber), "%.23s", acc->accountNumber);
            snprintf(txn.relatedAccount, sizeof(txn.relatedAccount), "NONE");
            txn.type = TXN_INTEREST;
            txn.amount = interest;
            txn.balanceBefore = acc->balance;
            txn.balanceAfter = acc->balance + interest;
            snprintf(txn.date, sizeof(txn.date), "%s", today);
            snprintf(txn.timeStr, sizeof(txn.timeStr), "%s", nowTime);
            snprintf(txn.remarks, sizeof(txn.remarks),
                     "Batch Annual Interest (%.2f%% p.a.)", acc->interestRate);

            acc->balance = txn.balanceAfter;
            if (!saveAccounts()) {
                *acc = origAcc;
                printf("  [Error] Stopped at '%s': could not save accounts.\n", acc->accountNumber);
                break;
            }
            if (!appendTransactionRecord(&txn)) {
                *acc = origAcc;
                saveAccounts();
                printf("  [Error] Stopped at '%s': could not append transaction.\n",
                       acc->accountNumber);
                break;
            }
            transactions[transactionCount++] = txn;
            creditedCount++;
            creditedSum += interest;
        }
        printf("\n[Success] Credited annual interest to %d account(s) (Total: Rs. %.2f).\n",
               creditedCount, creditedSum);
    }
}

/* --- 11.9 View Bank Statistics (Option 9 - Part C) --- */

void viewBankStatistics(void) {
    int custByType[NUM_CUSTOMER_TYPES] = {0};
    for (int i = 0; i < customerCount; i++) {
        if (customers[i].type >= 0 && customers[i].type < NUM_CUSTOMER_TYPES) {
            custByType[customers[i].type]++;
        }
    }

    int accActiveByType[NUM_ACCOUNT_TYPES] = {0};
    int accClosedByType[NUM_ACCOUNT_TYPES] = {0};
    double balByType[NUM_ACCOUNT_TYPES] = {0.0};
    double annualIntByType[NUM_ACCOUNT_TYPES] = {0.0};
    int totalActiveAcc = 0, totalClosedAcc = 0;
    double totalBankBalance = 0.0, totalEstAnnualInt = 0.0;

    for (int i = 0; i < accountCount; i++) {
        const Account *a = &accounts[i];
        int t = (int)a->type;
        if (t < 0 || t >= NUM_ACCOUNT_TYPES) continue;
        if (a->status == STATUS_ACTIVE) {
            accActiveByType[t]++;
            totalActiveAcc++;
            balByType[t] += a->balance;
            totalBankBalance += a->balance;
            double ann = calculateSimpleAnnualInterest(a->balance, a->interestRate);
            annualIntByType[t] += ann;
            totalEstAnnualInt += ann;
        } else {
            accClosedByType[t]++;
            totalClosedAcc++;
        }
    }

    int depositCnt = 0, openingCnt = 0, withdrawalCnt = 0, transferCnt = 0;
    int interestCnt = 0, closureCnt = 0;
    double totalDeposits = 0.0, totalOpeningDeposits = 0.0;
    double totalWithdrawals = 0.0, totalTransferVol = 0.0;
    double totalInterestPaid = 0.0, totalClosuresPaid = 0.0;

    for (int i = 0; i < transactionCount; i++) {
        const Transaction *t = &transactions[i];
        switch (t->type) {
            case TXN_DEPOSIT:
                depositCnt++;
                totalDeposits += t->amount;
                break;
            case TXN_OPENING:
                openingCnt++;
                totalOpeningDeposits += t->amount;
                break;
            case TXN_WITHDRAWAL:
                withdrawalCnt++;
                totalWithdrawals += t->amount;
                break;
            case TXN_TRANSFER_OUT:
                transferCnt++;
                totalTransferVol += t->amount;
                break;
            case TXN_INTEREST:
                interestCnt++;
                totalInterestPaid += t->amount;
                break;
            case TXN_CLOSING:
                closureCnt++;
                totalClosuresPaid += t->amount;
                break;
            case TXN_TRANSFER_IN:
            default:
                break;
        }
    }

    int activeFDs = 0, maturedOrClosedFDs = 0;
    double totalFDPrincipal = 0.0, totalFDMaturity = 0.0;
    for (int i = 0; i < fdCount; i++) {
        if (fixedDeposits[i].status == FD_ACTIVE) {
            activeFDs++;
            totalFDPrincipal += fixedDeposits[i].principalAmount;
            totalFDMaturity += fixedDeposits[i].maturityAmount;
        } else {
            maturedOrClosedFDs++;
        }
    }

    printf("\n========================================================================\n");
    printf("                      BANK MANAGEMENT STATISTICS                        \n");
    printf("========================================================================\n");

    printf("\n1. CUSTOMER OVERVIEW (Total: %d)\n", customerCount);
    printf("   Premium        : %d\n", custByType[CUST_PREMIUM]);
    printf("   Regular        : %d\n", custByType[CUST_REGULAR]);
    printf("   Senior Citizen : %d (+1.0%% bonus interest)\n", custByType[CUST_SENIOR_CITIZEN]);

    printf("\n2. ACCOUNTS BY TYPE (Total: %d | Active: %d | Closed: %d)\n",
           accountCount, totalActiveAcc, totalClosedAcc);
    printf("   +---------------+--------+--------+-------+------------------+------------------+\n");
    printf("   | Account Type  | Active | Closed | Total | Active Balance   | Est. Annual Int. |\n");
    printf("   +---------------+--------+--------+-------+------------------+------------------+\n");
    for (int t = 0; t < NUM_ACCOUNT_TYPES; t++) {
        printf("   | %-13s | %6d | %6d | %5d | Rs. %12.2f | Rs. %12.2f |\n",
               accountTypeToStr((AccountType)t),
               accActiveByType[t],
               accClosedByType[t],
               accActiveByType[t] + accClosedByType[t],
               balByType[t],
               annualIntByType[t]);
    }
    printf("   +---------------+--------+--------+-------+------------------+------------------+\n");
    printf("   | TOTAL         | %6d | %6d | %5d | Rs. %12.2f | Rs. %12.2f |\n",
           totalActiveAcc, totalClosedAcc, accountCount, totalBankBalance, totalEstAnnualInt);
    printf("   +---------------+--------+--------+-------+------------------+------------------+\n");

    printf("\n3. TRANSACTION & CASHFLOW SUMMARY (Total Logged Transactions: %d)\n",
           transactionCount);
    printf("   Total Deposits (All Inflows) : Rs. %14.2f (%d deposits + %d openings)\n",
           totalDeposits + totalOpeningDeposits, depositCnt, openingCnt);
    printf("     - Regular Cash Deposits    : Rs. %14.2f (%d txn)\n", totalDeposits, depositCnt);
    printf("     - Account Opening Deposits : Rs. %14.2f (%d txn)\n",
           totalOpeningDeposits, openingCnt);
    printf("   Total Withdrawals            : Rs. %14.2f (%d txn)\n",
           totalWithdrawals, withdrawalCnt);
    printf("   Total Fund Transfers         : Rs. %14.2f (%d completed transfers)\n",
           totalTransferVol, transferCnt);
    printf("   Total Interest Credited      : Rs. %14.2f (%d txn)\n",
           totalInterestPaid, interestCnt);
    printf("   Total Closure Payouts        : Rs. %14.2f (%d txn)\n",
           totalClosuresPaid, closureCnt);
    printf("   Total Bank Balance (Active)  : Rs. %14.2f\n", totalBankBalance);

    printf("\n4. FIXED DEPOSIT PORTFOLIO (Total: %d | Active: %d | Matured/Closed: %d)\n",
           fdCount, activeFDs, maturedOrClosedFDs);
    printf("   Active FD Principal          : Rs. %14.2f\n", totalFDPrincipal);
    printf("   Projected Maturity Value     : Rs. %14.2f\n", totalFDMaturity);
    printf("========================================================================\n");
}

/* --- 11.10 Main Menu Display --- */

void displayMainMenu(void) {
    printf("\nBANK MANAGEMENT SYSTEM\n");
    printf("======================\n\n");
    printf("1. Create Account\n");
    printf("2. Deposit Money\n");
    printf("3. Withdraw Money\n");
    printf("4. Transfer Money\n");
    printf("5. Check Balance\n");
    printf("6. Search Account\n");
    printf("7. View Transaction History\n");
    printf("8. Calculate Interest\n");
    printf("9. View Bank Statistics\n");
    printf("10. Exit\n");
}

/* ============================================================================
 * 12. MAIN FUNCTION
 * ============================================================================ */

int main(void) {
    loadAllData();

    printf("========================================================================\n");
    printf("          WELCOME TO BANK ACCOUNT & TRANSACTION MANAGEMENT SYSTEM       \n");
    printf("========================================================================\n");
    printf("Restored Data -> Customers: %d | Accounts: %d | Fixed Deposits: %d | Transactions: %d\n",
           customerCount, accountCount, fdCount, transactionCount);

    int choice;
    do {
        displayMainMenu();
        choice = readIntInRange("\nEnter your choice (1-10): ", 1, 10);
        if (choice == -1) {
            saveAllStateData();
            printf("\n[Info] End of input reached. All state data saved safely.\n");
            break;
        }

        switch (choice) {
            case 1:  createAccountMenu();      break;
            case 2:  depositMoney();           break;
            case 3:  withdrawMoney();          break;
            case 4:  transferMoney();          break;
            case 5:  checkBalance();           break;
            case 6:  searchAccountMenu();      break;
            case 7:  viewTransactionHistory(); break;
            case 8:  calculateInterestMenu();  break;
            case 9:  viewBankStatistics();     break;
            case 10:
                if (saveAllStateData()) {
                    printf("\n[Success] All bank state files saved safely.\n");
                    printf("          State files   : %s, %s, %s\n",
                           FILE_CUSTOMERS, FILE_ACCOUNTS, FILE_FIXED_DEPOSITS);
                    printf("          History file  : %s (preserved append-only)\n",
                           FILE_TRANSACTIONS);
                } else {
                    printf("\n[Warning] Some state files could not be saved.\n");
                }
                printf("Thank you for using the Bank Management System. Goodbye!\n");
                break;
            default:
                break;
        }
    } while (choice != 10);

    return 0;
}
