/*
 * ============================================================================
 * Paper 05 - Vehicle Rental Management System
 * C Programming Final Practical Examination
 * ============================================================================
 * Features:
 *   - 5 Vehicle Types with Fleet Capacities & Daily Charges:
 *       Motorcycle (Capacity: 30, Daily Fee: Rs.  2,000)
 *       Car        (Capacity: 50, Daily Fee: Rs.  5,000)
 *       SUV        (Capacity: 25, Daily Fee: Rs.  8,000)
 *       Van        (Capacity: 20, Daily Fee: Rs. 10,000)
 *       Bus        (Capacity: 10, Daily Fee: Rs. 15,000)
 *   - 4 Customer Types with Discounts:
 *       Premium    (20% discount)
 *       Corporate  (15% discount)
 *       Registered (10% discount)
 *       Guest      ( 0% discount)
 *   - Functional Operations (Menu 1-10):
 *       1. Register Vehicle       6. Rent Vehicle (Reservation pickup / Direct)
 *       2. Register Customer      7. Return Vehicle (Billing & Late Fee)
 *       3. Check Availability     8. Register Maintenance (Start/Complete/Log)
 *       4. Reserve Vehicle        9. View Statistics (Fleet, Revenue, Types)
 *       5. Cancel Reservation    10. Exit (Safe Persistence)
 *   - Business Rules:
 *       * A rented vehicle cannot be reserved
 *       * A vehicle under maintenance cannot be rented or reserved
 *       * A vehicle cannot have overlapping reservations or rentals
 *       * Rental periods must be valid (valid dates/times, end > start)
 *       * Late returns incur Rs. 500 per hour (rounded up per started hour)
 *       * Per-type fleet capacities and unique IDs strictly enforced
 *   - Full Text File Persistence:
 *       vehicles.txt       (state file, atomic temp-file rewrite)
 *       customers.txt      (state file, atomic temp-file rewrite)
 *       rentals.txt        (active reservations/rentals, atomic rewrite)
 *       rental_history.txt (append-only completed/cancelled history via "a")
 *       maintenance.txt    (active & historical maintenance log, atomic rewrite)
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

#define NUM_VEHICLE_TYPES 5
#define NUM_CUSTOMER_TYPES 4

#define CAP_MOTORCYCLE 30
#define CAP_CAR        50
#define CAP_SUV        25
#define CAP_VAN        20
#define CAP_BUS        10

#define MAX_VEHICLES (CAP_MOTORCYCLE + CAP_CAR + CAP_SUV + CAP_VAN + CAP_BUS)
#define MAX_CUSTOMERS 1000
#define MAX_ACTIVE_RENTALS 2000
#define MAX_RENTAL_HISTORY 5000
#define MAX_MAINTENANCE 2000

#define FEE_MOTORCYCLE 2000.0
#define FEE_CAR        5000.0
#define FEE_SUV        8000.0
#define FEE_VAN       10000.0
#define FEE_BUS       15000.0

#define DISCOUNT_PREMIUM    20.0
#define DISCOUNT_CORPORATE  15.0
#define DISCOUNT_REGISTERED 10.0
#define DISCOUNT_GUEST       0.0

#define LATE_FEE_PER_HOUR 500.0
#define DEFAULT_HOUR 9
#define DEFAULT_MINUTE 0

#define FILE_VEHICLES       "vehicles.txt"
#define FILE_CUSTOMERS      "customers.txt"
#define FILE_RENTALS        "rentals.txt"
#define FILE_RENTAL_HISTORY "rental_history.txt"
#define FILE_MAINTENANCE    "maintenance.txt"

#define LINE_BUF_SIZE 1024

/* ============================================================================
 * 2. ENUMERATIONS & STRUCTURES
 * ============================================================================ */

typedef enum {
    VEH_MOTORCYCLE = 0,
    VEH_CAR        = 1,
    VEH_SUV        = 2,
    VEH_VAN        = 3,
    VEH_BUS        = 4
} VehicleType;

typedef enum {
    VEH_STATUS_AVAILABLE   = 0,
    VEH_STATUS_RESERVED    = 1,
    VEH_STATUS_RENTED      = 2,
    VEH_STATUS_MAINTENANCE = 3
} VehicleStatus;

typedef enum {
    CUST_PREMIUM    = 0,
    CUST_CORPORATE  = 1,
    CUST_REGISTERED = 2,
    CUST_GUEST      = 3
} CustomerType;

typedef enum {
    RENTAL_RESERVED  = 0,
    RENTAL_RENTED    = 1,
    RENTAL_COMPLETED = 2,
    RENTAL_CANCELLED = 3
} RentalStatus;

typedef enum {
    MAINT_IN_PROGRESS = 0,
    MAINT_COMPLETED   = 1
} MaintenanceStatus;

typedef struct {
    char vehicleId[20];
    char plateNumber[24];
    char makeModel[60];
    int year;
    VehicleType type;
    double dailyFee;
    VehicleStatus status;
} Vehicle;

typedef struct {
    char customerId[20];
    char name[60];
    char phone[25];
    char licenseNo[30];
    char email[60];
    CustomerType type;
} Customer;

typedef struct {
    char rentalId[20];
    char vehicleId[20];
    char customerId[20];
    VehicleType vehicleType;
    CustomerType customerType;
    char startDateTime[20];        /* YYYY-MM-DD HH:MM */
    char endDateTime[20];          /* YYYY-MM-DD HH:MM */
    char actualReturnDateTime[20]; /* YYYY-MM-DD HH:MM or N/A */
    int durationDays;
    double dailyFee;
    double baseCharge;
    double discountRate;
    double discountAmount;
    int lateHours;
    double lateCharge;
    double finalAmount;
    RentalStatus status;
} RentalRecord;

typedef struct {
    char maintenanceId[20];
    char vehicleId[20];
    char description[100];
    char startDate[12]; /* YYYY-MM-DD */
    char endDate[12];   /* YYYY-MM-DD or N/A */
    double cost;
    MaintenanceStatus status;
} MaintenanceRecord;

/* ============================================================================
 * 3. GLOBAL STATE ARRAYS
 * ============================================================================ */

static Vehicle vehicles[MAX_VEHICLES];
static int vehicleCount = 0;

static Customer customers[MAX_CUSTOMERS];
static int customerCount = 0;

static RentalRecord activeRentals[MAX_ACTIVE_RENTALS];
static int activeRentalCount = 0;

static RentalRecord rentalHistory[MAX_RENTAL_HISTORY];
static int rentalHistoryCount = 0;

static MaintenanceRecord maintenanceLogs[MAX_MAINTENANCE];
static int maintenanceCount = 0;

static int nextVehicleSeq = 1;
static int nextCustomerSeq = 1;
static int nextRentalSeq = 1;
static int nextMaintenanceSeq = 1;

/* ============================================================================
 * 4. FUNCTION DECLARATIONS
 * ============================================================================ */

/* Enum & config helpers */
const char *vehicleTypeToStr(VehicleType type);
int strToVehicleType(const char *str, VehicleType *out);
int getVehicleTypeCapacity(VehicleType type);
double getVehicleTypeDailyFee(VehicleType type);

const char *vehicleStatusToStr(VehicleStatus status);
int strToVehicleStatus(const char *str, VehicleStatus *out);

const char *customerTypeToStr(CustomerType type);
int strToCustomerType(const char *str, CustomerType *out);
double getCustomerDiscountRate(CustomerType type);

const char *rentalStatusToStr(RentalStatus status);
int strToRentalStatus(const char *str, RentalStatus *out);

const char *maintenanceStatusToStr(MaintenanceStatus status);
int strToMaintenanceStatus(const char *str, MaintenanceStatus *out);

/* String & Date/Time helpers */
int strCaseEqual(const char *a, const char *b);
void trimString(char *str);
int isLeapYear(int year);
int daysInMonth(int year, int month);
long dateToSerialDay(int year, int month, int day);
int parseDate(const char *str, int *y, int *m, int *d);
int parseDateTime(const char *str, int *y, int *m, int *d, int *hh, int *mm);
long long dateTimeToMinutes(const char *dtStr, int *ok);
int intervalsOverlap(const char *s1, const char *e1, const char *s2, const char *e2);
int calculateRentalDays(const char *startDT, const char *endDT);
int calculateLateHours(const char *scheduledEndDT, const char *actualReturnDT);
void getCurrentDateStr(char *buf, size_t size);
void getCurrentDateTimeStr(char *buf, size_t size);

/* Console input helpers */
int readLine(char *buf, size_t size);
int readIntInRange(const char *prompt, int minVal, int maxVal, int *eofReached);
double readDoubleInRange(const char *prompt, double minVal, double maxVal);
void readValidatedString(const char *prompt, char *out, size_t size, int allowSpaces);
int readOptionalId(const char *prompt, char *out, size_t size);
void readValidDate(const char *prompt, char *dateOut, size_t size, int allowTodayDefault);
void readValidDateOrDateTime(const char *prompt, char *dtOut, size_t size, int allowNowDefault);

/* Lookup, ID generation & business-rule helpers */
int findVehicleIndexById(const char *vehicleId);
int findVehicleIndexByPlate(const char *plateNumber);
int findCustomerIndexById(const char *customerId);
int findActiveRentalIndexById(const char *rentalId);
int findMaintenanceIndexById(const char *maintId);
int countVehiclesByType(VehicleType type);
int hasActiveMaintenance(const char *vehicleId);
int hasActiveRentedRecord(const char *vehicleId);
int hasAnyActiveReservation(const char *vehicleId);
int findOverlappingActiveRental(const char *vehicleId, const char *startDT,
                                const char *endDT, int ignoreActiveIdx);
int isVehicleAvailableForPeriod(const char *vehicleId, const char *startDT,
                                const char *endDT, int ignoreActiveIdx);
void syncAllVehicleStatuses(void);
void generateNextVehicleId(char *out, size_t size);
void generateNextCustomerId(char *out, size_t size);
void generateNextRentalId(char *out, size_t size);
void generateNextMaintenanceId(char *out, size_t size);
void updateSeqFromId(const char *id, const char *prefix, int *seq);

/* File I/O functions */
void loadData(void);
void saveData(void);
void loadVehicles(void);
void loadCustomers(void);
void loadActiveRentals(void);
void loadRentalHistory(void);
void loadMaintenance(void);
int saveVehicles(void);
int saveCustomers(void);
int saveActiveRentals(void);
int saveMaintenance(void);
int appendRentalHistoryToFile(const RentalRecord *rec);

/* Display & calculation helpers */
void displayVehicleTypesTable(void);
void displayCustomerTypesTable(void);
void displayVehiclesList(int filterType);
void displayCustomersList(void);
void displayActiveRentalsTable(int filterStatus);
void displayRentalReceipt(const RentalRecord *rec, const Vehicle *v, const Customer *c);
void computeRentalCharges(RentalRecord *rec, double dailyFee, double discountRate);

/* Main menu operations */
void registerVehicle(void);
void registerCustomer(void);
void checkAvailability(void);
void reserveVehicle(void);
void cancelReservation(void);
void rentVehicle(void);
void returnVehicle(void);
void registerMaintenance(void);
void viewStatistics(void);
void mainMenu(void);

/* ============================================================================
 * 5. ENUM & CONFIGURATION HELPERS
 * ============================================================================ */

const char *vehicleTypeToStr(VehicleType type) {
    switch (type) {
        case VEH_MOTORCYCLE: return "Motorcycle";
        case VEH_CAR:        return "Car";
        case VEH_SUV:        return "SUV";
        case VEH_VAN:        return "Van";
        case VEH_BUS:        return "Bus";
        default:             return "Unknown";
    }
}

int strToVehicleType(const char *str, VehicleType *out) {
    if (strCaseEqual(str, "Motorcycle")) { *out = VEH_MOTORCYCLE; return 1; }
    if (strCaseEqual(str, "Car"))        { *out = VEH_CAR;        return 1; }
    if (strCaseEqual(str, "SUV"))        { *out = VEH_SUV;        return 1; }
    if (strCaseEqual(str, "Van"))        { *out = VEH_VAN;        return 1; }
    if (strCaseEqual(str, "Bus"))        { *out = VEH_BUS;        return 1; }
    return 0;
}

int getVehicleTypeCapacity(VehicleType type) {
    switch (type) {
        case VEH_MOTORCYCLE: return CAP_MOTORCYCLE;
        case VEH_CAR:        return CAP_CAR;
        case VEH_SUV:        return CAP_SUV;
        case VEH_VAN:        return CAP_VAN;
        case VEH_BUS:        return CAP_BUS;
        default:             return 0;
    }
}

double getVehicleTypeDailyFee(VehicleType type) {
    switch (type) {
        case VEH_MOTORCYCLE: return FEE_MOTORCYCLE;
        case VEH_CAR:        return FEE_CAR;
        case VEH_SUV:        return FEE_SUV;
        case VEH_VAN:        return FEE_VAN;
        case VEH_BUS:        return FEE_BUS;
        default:             return 0.0;
    }
}

const char *vehicleStatusToStr(VehicleStatus status) {
    switch (status) {
        case VEH_STATUS_AVAILABLE:   return "AVAILABLE";
        case VEH_STATUS_RESERVED:    return "RESERVED";
        case VEH_STATUS_RENTED:      return "RENTED";
        case VEH_STATUS_MAINTENANCE: return "MAINTENANCE";
        default:                     return "UNKNOWN";
    }
}

int strToVehicleStatus(const char *str, VehicleStatus *out) {
    if (strCaseEqual(str, "AVAILABLE"))   { *out = VEH_STATUS_AVAILABLE;   return 1; }
    if (strCaseEqual(str, "RESERVED"))    { *out = VEH_STATUS_RESERVED;    return 1; }
    if (strCaseEqual(str, "RENTED"))      { *out = VEH_STATUS_RENTED;      return 1; }
    if (strCaseEqual(str, "MAINTENANCE")) { *out = VEH_STATUS_MAINTENANCE; return 1; }
    return 0;
}

const char *customerTypeToStr(CustomerType type) {
    switch (type) {
        case CUST_PREMIUM:    return "Premium";
        case CUST_CORPORATE:  return "Corporate";
        case CUST_REGISTERED: return "Registered";
        case CUST_GUEST:      return "Guest";
        default:              return "Unknown";
    }
}

int strToCustomerType(const char *str, CustomerType *out) {
    if (strCaseEqual(str, "Premium"))    { *out = CUST_PREMIUM;    return 1; }
    if (strCaseEqual(str, "Corporate"))  { *out = CUST_CORPORATE;  return 1; }
    if (strCaseEqual(str, "Registered")) { *out = CUST_REGISTERED; return 1; }
    if (strCaseEqual(str, "Guest"))      { *out = CUST_GUEST;      return 1; }
    return 0;
}

double getCustomerDiscountRate(CustomerType type) {
    switch (type) {
        case CUST_PREMIUM:    return DISCOUNT_PREMIUM;
        case CUST_CORPORATE:  return DISCOUNT_CORPORATE;
        case CUST_REGISTERED: return DISCOUNT_REGISTERED;
        case CUST_GUEST:      return DISCOUNT_GUEST;
        default:              return 0.0;
    }
}

const char *rentalStatusToStr(RentalStatus status) {
    switch (status) {
        case RENTAL_RESERVED:  return "RESERVED";
        case RENTAL_RENTED:    return "RENTED";
        case RENTAL_COMPLETED: return "COMPLETED";
        case RENTAL_CANCELLED: return "CANCELLED";
        default:               return "UNKNOWN";
    }
}

int strToRentalStatus(const char *str, RentalStatus *out) {
    if (strCaseEqual(str, "RESERVED"))  { *out = RENTAL_RESERVED;  return 1; }
    if (strCaseEqual(str, "RENTED"))    { *out = RENTAL_RENTED;    return 1; }
    if (strCaseEqual(str, "COMPLETED")) { *out = RENTAL_COMPLETED; return 1; }
    if (strCaseEqual(str, "CANCELLED")) { *out = RENTAL_CANCELLED; return 1; }
    return 0;
}

const char *maintenanceStatusToStr(MaintenanceStatus status) {
    switch (status) {
        case MAINT_IN_PROGRESS: return "IN_PROGRESS";
        case MAINT_COMPLETED:   return "COMPLETED";
        default:                return "UNKNOWN";
    }
}

int strToMaintenanceStatus(const char *str, MaintenanceStatus *out) {
    if (strCaseEqual(str, "IN_PROGRESS")) { *out = MAINT_IN_PROGRESS; return 1; }
    if (strCaseEqual(str, "COMPLETED"))   { *out = MAINT_COMPLETED;   return 1; }
    return 0;
}

/* ============================================================================
 * 6. STRING & DATE/TIME UTILITIES
 * ============================================================================ */

int strCaseEqual(const char *a, const char *b) {
    if (a == NULL || b == NULL) return 0;
    while (*a && *b) {
        if (tolower((unsigned char)*a) != tolower((unsigned char)*b)) {
            return 0;
        }
        a++;
        b++;
    }
    return (*a == '\0' && *b == '\0');
}

void trimString(char *str) {
    if (str == NULL) return;
    char *start = str;
    while (*start && isspace((unsigned char)*start)) start++;
    if (start != str) {
        memmove(str, start, strlen(start) + 1);
    }
    size_t len = strlen(str);
    while (len > 0 && isspace((unsigned char)str[len - 1])) {
        str[--len] = '\0';
    }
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

/* Howard Hinnant civil-to-days algorithm: monotonic Gregorian serial day */
long dateToSerialDay(int year, int month, int day) {
    long y = year - (month <= 2);
    long era = (y >= 0 ? y : y - 399) / 400;
    long yoe = y - era * 400;
    long doy = (153 * (month + (month > 2 ? -3 : 9)) + 2) / 5 + day - 1;
    long doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    return era * 146097 + doe - 719468;
}

int parseDate(const char *str, int *y, int *m, int *d) {
    int year, month, day;
    char extra;
    if (str == NULL || strlen(str) != 10) return 0;
    if (str[4] != '-' || str[7] != '-') return 0;
    if (sscanf(str, "%4d-%2d-%2d%c", &year, &month, &day, &extra) != 3) return 0;
    if (year < 2000 || year > 2100) return 0;
    if (month < 1 || month > 12) return 0;
    if (day < 1 || day > daysInMonth(year, month)) return 0;
    if (y) *y = year;
    if (m) *m = month;
    if (d) *d = day;
    return 1;
}

int parseDateTime(const char *str, int *y, int *m, int *d, int *hh, int *mm) {
    int year, month, day, hour, minute;
    char extra;
    if (str == NULL || strlen(str) != 16) return 0;
    if (str[4] != '-' || str[7] != '-' || str[10] != ' ' || str[13] != ':') return 0;
    if (sscanf(str, "%4d-%2d-%2d %2d:%2d%c",
               &year, &month, &day, &hour, &minute, &extra) != 5) {
        return 0;
    }
    if (year < 2000 || year > 2100) return 0;
    if (month < 1 || month > 12) return 0;
    if (day < 1 || day > daysInMonth(year, month)) return 0;
    if (hour < 0 || hour > 23 || minute < 0 || minute > 59) return 0;
    if (y) *y = year;
    if (m) *m = month;
    if (d) *d = day;
    if (hh) *hh = hour;
    if (mm) *mm = minute;
    return 1;
}

long long dateTimeToMinutes(const char *dtStr, int *ok) {
    int y, m, d, hh, mm;
    if (!parseDateTime(dtStr, &y, &m, &d, &hh, &mm)) {
        if (ok) *ok = 0;
        return 0;
    }
    if (ok) *ok = 1;
    long long days = (long long)dateToSerialDay(y, m, d);
    return days * 1440LL + (long long)hh * 60LL + (long long)mm;
}

/* Half-open interval overlap check for [s1, e1) and [s2, e2) */
int intervalsOverlap(const char *s1, const char *e1, const char *s2, const char *e2) {
    int ok1 = 0, ok2 = 0, ok3 = 0, ok4 = 0;
    long long start1 = dateTimeToMinutes(s1, &ok1);
    long long end1   = dateTimeToMinutes(e1, &ok2);
    long long start2 = dateTimeToMinutes(s2, &ok3);
    long long end2   = dateTimeToMinutes(e2, &ok4);
    if (!ok1 || !ok2 || !ok3 || !ok4) return 0;
    return (start1 < end2) && (start2 < end1);
}

/* Rental days: ceiling of (end - start) in 24-hour blocks, minimum 1 day */
int calculateRentalDays(const char *startDT, const char *endDT) {
    int ok1 = 0, ok2 = 0;
    long long startMin = dateTimeToMinutes(startDT, &ok1);
    long long endMin   = dateTimeToMinutes(endDT, &ok2);
    if (!ok1 || !ok2 || endMin <= startMin) return 0;
    long long diffMin = endMin - startMin;
    return (int)((diffMin + 1439LL) / 1440LL);
}

/* Late hours: ceiling of overdue minutes in 60-minute blocks (Rs. 500/hr) */
int calculateLateHours(const char *scheduledEndDT, const char *actualReturnDT) {
    int ok1 = 0, ok2 = 0;
    long long schedEndMin = dateTimeToMinutes(scheduledEndDT, &ok1);
    long long actualMin   = dateTimeToMinutes(actualReturnDT, &ok2);
    if (!ok1 || !ok2 || actualMin <= schedEndMin) return 0;
    long long overdueMin = actualMin - schedEndMin;
    return (int)((overdueMin + 59LL) / 60LL);
}

void getCurrentDateStr(char *buf, size_t size) {
    time_t now = time(NULL);
    struct tm *t = localtime(&now);
    if (t != NULL) {
        snprintf(buf, size, "%04d-%02d-%02d",
                 t->tm_year + 1900, t->tm_mon + 1, t->tm_mday);
    } else {
        snprintf(buf, size, "2026-01-01");
    }
}

void getCurrentDateTimeStr(char *buf, size_t size) {
    time_t now = time(NULL);
    struct tm *t = localtime(&now);
    if (t != NULL) {
        snprintf(buf, size, "%04d-%02d-%02d %02d:%02d",
                 t->tm_year + 1900, t->tm_mon + 1, t->tm_mday,
                 t->tm_hour, t->tm_min);
    } else {
        snprintf(buf, size, "2026-01-01 09:00");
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
        if (len > 1 && buf[len - 2] == '\r') {
            buf[len - 2] = '\0';
        }
    } else {
        int ch;
        while ((ch = getchar()) != '\n' && ch != EOF) {
            /* discard overflow */
        }
    }
    return 1;
}

int readIntInRange(const char *prompt, int minVal, int maxVal, int *eofReached) {
    char buf[128];
    if (eofReached) *eofReached = 0;
    while (1) {
        printf("%s", prompt);
        if (!readLine(buf, sizeof(buf))) {
            if (eofReached) *eofReached = 1;
            return minVal;
        }
        trimString(buf);
        if (buf[0] == '\0') {
            printf("[Error] Input cannot be empty. Enter a number between %d and %d.\n",
                   minVal, maxVal);
            continue;
        }
        char *endPtr = NULL;
        long val = strtol(buf, &endPtr, 10);
        if (endPtr == buf || *endPtr != '\0') {
            printf("[Error] Invalid numeric input. Please enter a whole number.\n");
            continue;
        }
        if (val < minVal || val > maxVal) {
            printf("[Error] Value out of range (%d to %d).\n", minVal, maxVal);
            continue;
        }
        return (int)val;
    }
}

double readDoubleInRange(const char *prompt, double minVal, double maxVal) {
    char buf[128];
    while (1) {
        printf("%s", prompt);
        if (!readLine(buf, sizeof(buf))) {
            return minVal;
        }
        trimString(buf);
        if (buf[0] == '\0') {
            printf("[Error] Input cannot be empty.\n");
            continue;
        }
        char *endPtr = NULL;
        double val = strtod(buf, &endPtr);
        if (endPtr == buf || *endPtr != '\0') {
            printf("[Error] Invalid decimal number.\n");
            continue;
        }
        if (val < minVal || val > maxVal) {
            printf("[Error] Value must be between %.2f and %.2f.\n", minVal, maxVal);
            continue;
        }
        return val;
    }
}

void readValidatedString(const char *prompt, char *out, size_t size, int allowSpaces) {
    char buf[256];
    while (1) {
        printf("%s", prompt);
        if (!readLine(buf, sizeof(buf))) {
            out[0] = '\0';
            return;
        }
        trimString(buf);
        if (buf[0] == '\0') {
            printf("[Error] This field cannot be empty.\n");
            continue;
        }
        if (strchr(buf, '|') != NULL) {
            printf("[Error] Character '|' is not allowed.\n");
            continue;
        }
        if (!allowSpaces && strchr(buf, ' ') != NULL) {
            printf("[Error] Spaces are not allowed in this field.\n");
            continue;
        }
        if (strlen(buf) >= size) {
            printf("[Error] Input too long (maximum %lu characters).\n",
                   (unsigned long)(size - 1));
            continue;
        }
        strcpy(out, buf);
        return;
    }
}

/* Returns 1 if user provided custom ID, 0 if user pressed Enter to auto-generate */
int readOptionalId(const char *prompt, char *out, size_t size) {
    char buf[128];
    while (1) {
        printf("%s", prompt);
        if (!readLine(buf, sizeof(buf))) {
            out[0] = '\0';
            return 0;
        }
        trimString(buf);
        if (buf[0] == '\0') {
            out[0] = '\0';
            return 0;
        }
        if (strchr(buf, '|') != NULL || strchr(buf, ' ') != NULL) {
            printf("[Error] ID cannot contain spaces or '|'.\n");
            continue;
        }
        if (strlen(buf) >= size) {
            printf("[Error] ID too long (maximum %lu characters).\n",
                   (unsigned long)(size - 1));
            continue;
        }
        strcpy(out, buf);
        return 1;
    }
}

void readValidDate(const char *prompt, char *dateOut, size_t size, int allowTodayDefault) {
    char buf[64];
    while (1) {
        printf("%s", prompt);
        if (!readLine(buf, sizeof(buf))) {
            getCurrentDateStr(dateOut, size);
            return;
        }
        trimString(buf);
        if (buf[0] == '\0' && allowTodayDefault) {
            getCurrentDateStr(dateOut, size);
            return;
        }
        if (!parseDate(buf, NULL, NULL, NULL)) {
            printf("[Error] Invalid date. Use format YYYY-MM-DD (e.g., 2026-12-10).\n");
            continue;
        }
        snprintf(dateOut, size, "%s", buf);
        return;
    }
}

/* Accepts either YYYY-MM-DD (appends 09:00) or YYYY-MM-DD HH:MM */
void readValidDateOrDateTime(const char *prompt, char *dtOut, size_t size, int allowNowDefault) {
    char buf[64];
    while (1) {
        printf("%s", prompt);
        if (!readLine(buf, sizeof(buf))) {
            getCurrentDateTimeStr(dtOut, size);
            return;
        }
        trimString(buf);
        if (buf[0] == '\0' && allowNowDefault) {
            getCurrentDateTimeStr(dtOut, size);
            return;
        }
        if (parseDateTime(buf, NULL, NULL, NULL, NULL, NULL)) {
            snprintf(dtOut, size, "%s", buf);
            return;
        }
        if (parseDate(buf, NULL, NULL, NULL)) {
            snprintf(dtOut, size, "%s %02d:%02d", buf, DEFAULT_HOUR, DEFAULT_MINUTE);
            return;
        }
        printf("[Error] Invalid date/time. Use YYYY-MM-DD or YYYY-MM-DD HH:MM (24-hour).\n");
    }
}

/* ============================================================================
 * 8. LOOKUP, SEQUENCE & BUSINESS RULE HELPERS
 * ============================================================================ */

int findVehicleIndexById(const char *vehicleId) {
    for (int i = 0; i < vehicleCount; i++) {
        if (strCaseEqual(vehicles[i].vehicleId, vehicleId)) {
            return i;
        }
    }
    return -1;
}

int findVehicleIndexByPlate(const char *plateNumber) {
    for (int i = 0; i < vehicleCount; i++) {
        if (strCaseEqual(vehicles[i].plateNumber, plateNumber)) {
            return i;
        }
    }
    return -1;
}

int findCustomerIndexById(const char *customerId) {
    for (int i = 0; i < customerCount; i++) {
        if (strCaseEqual(customers[i].customerId, customerId)) {
            return i;
        }
    }
    return -1;
}

int findActiveRentalIndexById(const char *rentalId) {
    for (int i = 0; i < activeRentalCount; i++) {
        if (strCaseEqual(activeRentals[i].rentalId, rentalId)) {
            return i;
        }
    }
    return -1;
}

static int rentalIdExistsAnywhere(const char *rentalId) {
    if (findActiveRentalIndexById(rentalId) != -1) return 1;
    for (int i = 0; i < rentalHistoryCount; i++) {
        if (strCaseEqual(rentalHistory[i].rentalId, rentalId)) {
            return 1;
        }
    }
    return 0;
}

int findMaintenanceIndexById(const char *maintId) {
    for (int i = 0; i < maintenanceCount; i++) {
        if (strCaseEqual(maintenanceLogs[i].maintenanceId, maintId)) {
            return i;
        }
    }
    return -1;
}

int countVehiclesByType(VehicleType type) {
    int count = 0;
    for (int i = 0; i < vehicleCount; i++) {
        if (vehicles[i].type == type) count++;
    }
    return count;
}

int hasActiveMaintenance(const char *vehicleId) {
    for (int i = 0; i < maintenanceCount; i++) {
        if (strCaseEqual(maintenanceLogs[i].vehicleId, vehicleId) &&
            maintenanceLogs[i].status == MAINT_IN_PROGRESS) {
            return 1;
        }
    }
    return 0;
}

int hasActiveRentedRecord(const char *vehicleId) {
    for (int i = 0; i < activeRentalCount; i++) {
        if (strCaseEqual(activeRentals[i].vehicleId, vehicleId) &&
            activeRentals[i].status == RENTAL_RENTED) {
            return 1;
        }
    }
    return 0;
}

int hasAnyActiveReservation(const char *vehicleId) {
    for (int i = 0; i < activeRentalCount; i++) {
        if (strCaseEqual(activeRentals[i].vehicleId, vehicleId) &&
            activeRentals[i].status == RENTAL_RESERVED) {
            return 1;
        }
    }
    return 0;
}

/* Returns index in activeRentals[] of the first overlapping RESERVED/RENTED record, or -1 */
int findOverlappingActiveRental(const char *vehicleId, const char *startDT,
                                const char *endDT, int ignoreActiveIdx) {
    for (int i = 0; i < activeRentalCount; i++) {
        if (i == ignoreActiveIdx) continue;
        if (!strCaseEqual(activeRentals[i].vehicleId, vehicleId)) continue;
        if (activeRentals[i].status != RENTAL_RESERVED &&
            activeRentals[i].status != RENTAL_RENTED) {
            continue;
        }
        if (intervalsOverlap(startDT, endDT,
                             activeRentals[i].startDateTime,
                             activeRentals[i].endDateTime)) {
            return i;
        }
    }
    return -1;
}

int isVehicleAvailableForPeriod(const char *vehicleId, const char *startDT,
                                const char *endDT, int ignoreActiveIdx) {
    int vIdx = findVehicleIndexById(vehicleId);
    if (vIdx < 0) return 0;
    if (vehicles[vIdx].status == VEH_STATUS_MAINTENANCE || hasActiveMaintenance(vehicleId)) {
        return 0;
    }
    if (hasActiveRentedRecord(vehicleId)) {
        return 0;
    }
    if (findOverlappingActiveRental(vehicleId, startDT, endDT, ignoreActiveIdx) != -1) {
        return 0;
    }
    return 1;
}

/* Synchronize every vehicle's status strictly from active maintenance and rental records */
void syncAllVehicleStatuses(void) {
    for (int i = 0; i < vehicleCount; i++) {
        if (hasActiveMaintenance(vehicles[i].vehicleId)) {
            vehicles[i].status = VEH_STATUS_MAINTENANCE;
        } else if (hasActiveRentedRecord(vehicles[i].vehicleId)) {
            vehicles[i].status = VEH_STATUS_RENTED;
        } else if (hasAnyActiveReservation(vehicles[i].vehicleId)) {
            vehicles[i].status = VEH_STATUS_RESERVED;
        } else {
            vehicles[i].status = VEH_STATUS_AVAILABLE;
        }
    }
}

void updateSeqFromId(const char *id, const char *prefix, int *seq) {
    size_t pLen = strlen(prefix);
    if (strncmp(id, prefix, pLen) == 0) {
        char *endPtr = NULL;
        long val = strtol(id + pLen, &endPtr, 10);
        if (endPtr != (id + pLen) && *endPtr == '\0' && val >= *seq) {
            *seq = (int)val + 1;
        }
    }
}

void generateNextVehicleId(char *out, size_t size) {
    do {
        snprintf(out, size, "VEH%03d", nextVehicleSeq++);
    } while (findVehicleIndexById(out) != -1);
}

void generateNextCustomerId(char *out, size_t size) {
    do {
        snprintf(out, size, "CUST%03d", nextCustomerSeq++);
    } while (findCustomerIndexById(out) != -1);
}

void generateNextRentalId(char *out, size_t size) {
    do {
        snprintf(out, size, "RNT%04d", nextRentalSeq++);
    } while (rentalIdExistsAnywhere(out));
}

void generateNextMaintenanceId(char *out, size_t size) {
    do {
        snprintf(out, size, "MNT%04d", nextMaintenanceSeq++);
    } while (findMaintenanceIndexById(out) != -1);
}

void computeRentalCharges(RentalRecord *rec, double dailyFee, double discountRate) {
    rec->dailyFee = dailyFee;
    rec->discountRate = discountRate;
    rec->baseCharge = rec->durationDays * dailyFee;
    rec->discountAmount = rec->baseCharge * (discountRate / 100.0);
    rec->lateCharge = rec->lateHours * LATE_FEE_PER_HOUR;
    rec->finalAmount = (rec->baseCharge - rec->discountAmount) + rec->lateCharge;
}

/* ============================================================================
 * 9. FILE HANDLING & PERSISTENCE FUNCTIONS
 * ============================================================================ */

static int replaceFileAtomically(const char *tmpPath, const char *targetPath) {
    remove(targetPath);
    if (rename(tmpPath, targetPath) != 0) {
        printf("[Error] Failed to update %s from temporary file.\n", targetPath);
        return 0;
    }
    return 1;
}

void loadVehicles(void) {
    FILE *fp = fopen(FILE_VEHICLES, "r");
    vehicleCount = 0;
    if (fp == NULL) {
        return;
    }

    char line[LINE_BUF_SIZE];
    while (fgets(line, sizeof(line), fp) != NULL && vehicleCount < MAX_VEHICLES) {
        trimString(line);
        if (line[0] == '\0' || line[0] == '#') continue;

        Vehicle v;
        char typeStr[32], statusStr[32];
        if (sscanf(line, "%19[^|]|%23[^|]|%59[^|]|%d|%31[^|]|%lf|%31s",
                   v.vehicleId, v.plateNumber, v.makeModel,
                   &v.year, typeStr, &v.dailyFee, statusStr) == 7) {
            if (strToVehicleType(typeStr, &v.type) &&
                strToVehicleStatus(statusStr, &v.status) &&
                findVehicleIndexById(v.vehicleId) == -1 &&
                countVehiclesByType(v.type) < getVehicleTypeCapacity(v.type)) {
                v.dailyFee = getVehicleTypeDailyFee(v.type);
                vehicles[vehicleCount++] = v;
                updateSeqFromId(v.vehicleId, "VEH", &nextVehicleSeq);
            }
        }
    }
    fclose(fp);
}

void loadCustomers(void) {
    FILE *fp = fopen(FILE_CUSTOMERS, "r");
    customerCount = 0;
    if (fp == NULL) {
        return;
    }

    char line[LINE_BUF_SIZE];
    while (fgets(line, sizeof(line), fp) != NULL && customerCount < MAX_CUSTOMERS) {
        trimString(line);
        if (line[0] == '\0' || line[0] == '#') continue;

        Customer c;
        char typeStr[32];
        if (sscanf(line, "%19[^|]|%59[^|]|%24[^|]|%29[^|]|%59[^|]|%31s",
                   c.customerId, c.name, c.phone, c.licenseNo, c.email, typeStr) == 6) {
            if (strToCustomerType(typeStr, &c.type) &&
                findCustomerIndexById(c.customerId) == -1) {
                customers[customerCount++] = c;
                updateSeqFromId(c.customerId, "CUST", &nextCustomerSeq);
            }
        }
    }
    fclose(fp);
}

void loadActiveRentals(void) {
    FILE *fp = fopen(FILE_RENTALS, "r");
    activeRentalCount = 0;
    if (fp == NULL) {
        return;
    }

    char line[LINE_BUF_SIZE];
    while (fgets(line, sizeof(line), fp) != NULL && activeRentalCount < MAX_ACTIVE_RENTALS) {
        trimString(line);
        if (line[0] == '\0' || line[0] == '#') continue;

        RentalRecord r;
        memset(&r, 0, sizeof(r));
        char vTypeStr[32], cTypeStr[32], statusStr[32];
        if (sscanf(line, "%19[^|]|%19[^|]|%19[^|]|%31[^|]|%31[^|]|%19[^|]|%19[^|]|%d|%lf|%lf|%lf|%lf|%31s",
                   r.rentalId, r.vehicleId, r.customerId,
                   vTypeStr, cTypeStr, r.startDateTime, r.endDateTime,
                   &r.durationDays, &r.dailyFee, &r.baseCharge,
                   &r.discountRate, &r.discountAmount, statusStr) == 13) {
            if (strToVehicleType(vTypeStr, &r.vehicleType) &&
                strToCustomerType(cTypeStr, &r.customerType) &&
                strToRentalStatus(statusStr, &r.status) &&
                (r.status == RENTAL_RESERVED || r.status == RENTAL_RENTED) &&
                findActiveRentalIndexById(r.rentalId) == -1) {
                snprintf(r.actualReturnDateTime, sizeof(r.actualReturnDateTime), "N/A");
                r.lateHours = 0;
                r.lateCharge = 0.0;
                r.finalAmount = r.baseCharge - r.discountAmount;
                activeRentals[activeRentalCount++] = r;
                updateSeqFromId(r.rentalId, "RNT", &nextRentalSeq);
            }
        }
    }
    fclose(fp);
}

void loadRentalHistory(void) {
    FILE *fp = fopen(FILE_RENTAL_HISTORY, "r");
    rentalHistoryCount = 0;
    if (fp == NULL) {
        return;
    }

    char line[LINE_BUF_SIZE];
    while (fgets(line, sizeof(line), fp) != NULL && rentalHistoryCount < MAX_RENTAL_HISTORY) {
        trimString(line);
        if (line[0] == '\0' || line[0] == '#') continue;

        RentalRecord r;
        memset(&r, 0, sizeof(r));
        char vTypeStr[32], cTypeStr[32], statusStr[32];
        if (sscanf(line,
                   "%19[^|]|%19[^|]|%19[^|]|%31[^|]|%31[^|]|%19[^|]|%19[^|]|%19[^|]|%d|%lf|%lf|%lf|%lf|%d|%lf|%lf|%31s",
                   r.rentalId, r.vehicleId, r.customerId,
                   vTypeStr, cTypeStr, r.startDateTime, r.endDateTime,
                   r.actualReturnDateTime, &r.durationDays, &r.dailyFee,
                   &r.baseCharge, &r.discountRate, &r.discountAmount,
                   &r.lateHours, &r.lateCharge, &r.finalAmount, statusStr) == 17) {
            if (strToVehicleType(vTypeStr, &r.vehicleType) &&
                strToCustomerType(cTypeStr, &r.customerType) &&
                strToRentalStatus(statusStr, &r.status)) {
                rentalHistory[rentalHistoryCount++] = r;
                updateSeqFromId(r.rentalId, "RNT", &nextRentalSeq);
            }
        }
    }
    fclose(fp);
}

void loadMaintenance(void) {
    FILE *fp = fopen(FILE_MAINTENANCE, "r");
    maintenanceCount = 0;
    if (fp == NULL) {
        return;
    }

    char line[LINE_BUF_SIZE];
    while (fgets(line, sizeof(line), fp) != NULL && maintenanceCount < MAX_MAINTENANCE) {
        trimString(line);
        if (line[0] == '\0' || line[0] == '#') continue;

        MaintenanceRecord m;
        char statusStr[32];
        if (sscanf(line, "%19[^|]|%19[^|]|%99[^|]|%11[^|]|%11[^|]|%lf|%31s",
                   m.maintenanceId, m.vehicleId, m.description,
                   m.startDate, m.endDate, &m.cost, statusStr) == 7) {
            if (strToMaintenanceStatus(statusStr, &m.status) &&
                findMaintenanceIndexById(m.maintenanceId) == -1) {
                maintenanceLogs[maintenanceCount++] = m;
                updateSeqFromId(m.maintenanceId, "MNT", &nextMaintenanceSeq);
            }
        }
    }
    fclose(fp);
}

int saveVehicles(void) {
    const char *tmpFile = "vehicles.tmp";
    FILE *fp = fopen(tmpFile, "w");
    if (fp == NULL) {
        printf("[Error] Unable to open %s for writing.\n", tmpFile);
        return 0;
    }

    fprintf(fp, "# VehicleID|PlateNumber|MakeModel|Year|Type|DailyFee|Status\n");
    for (int i = 0; i < vehicleCount; i++) {
        fprintf(fp, "%s|%s|%s|%d|%s|%.2f|%s\n",
                vehicles[i].vehicleId,
                vehicles[i].plateNumber,
                vehicles[i].makeModel,
                vehicles[i].year,
                vehicleTypeToStr(vehicles[i].type),
                vehicles[i].dailyFee,
                vehicleStatusToStr(vehicles[i].status));
    }

    int err = ferror(fp);
    fclose(fp);
    if (err) {
        remove(tmpFile);
        printf("[Error] Write error while saving vehicles.\n");
        return 0;
    }
    return replaceFileAtomically(tmpFile, FILE_VEHICLES);
}

int saveCustomers(void) {
    const char *tmpFile = "customers.tmp";
    FILE *fp = fopen(tmpFile, "w");
    if (fp == NULL) {
        printf("[Error] Unable to open %s for writing.\n", tmpFile);
        return 0;
    }

    fprintf(fp, "# CustomerID|Name|Phone|LicenseNo|Email|Type\n");
    for (int i = 0; i < customerCount; i++) {
        fprintf(fp, "%s|%s|%s|%s|%s|%s\n",
                customers[i].customerId,
                customers[i].name,
                customers[i].phone,
                customers[i].licenseNo,
                customers[i].email,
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

int saveActiveRentals(void) {
    const char *tmpFile = "rentals.tmp";
    FILE *fp = fopen(tmpFile, "w");
    if (fp == NULL) {
        printf("[Error] Unable to open %s for writing.\n", tmpFile);
        return 0;
    }

    fprintf(fp, "# RentalID|VehicleID|CustomerID|VehicleType|CustomerType|StartDateTime|EndDateTime|DurationDays|DailyFee|BaseCharge|DiscountRate|DiscountAmount|Status\n");
    for (int i = 0; i < activeRentalCount; i++) {
        fprintf(fp, "%s|%s|%s|%s|%s|%s|%s|%d|%.2f|%.2f|%.2f|%.2f|%s\n",
                activeRentals[i].rentalId,
                activeRentals[i].vehicleId,
                activeRentals[i].customerId,
                vehicleTypeToStr(activeRentals[i].vehicleType),
                customerTypeToStr(activeRentals[i].customerType),
                activeRentals[i].startDateTime,
                activeRentals[i].endDateTime,
                activeRentals[i].durationDays,
                activeRentals[i].dailyFee,
                activeRentals[i].baseCharge,
                activeRentals[i].discountRate,
                activeRentals[i].discountAmount,
                rentalStatusToStr(activeRentals[i].status));
    }

    int err = ferror(fp);
    fclose(fp);
    if (err) {
        remove(tmpFile);
        printf("[Error] Write error while saving active rentals.\n");
        return 0;
    }
    return replaceFileAtomically(tmpFile, FILE_RENTALS);
}

int saveMaintenance(void) {
    const char *tmpFile = "maintenance.tmp";
    FILE *fp = fopen(tmpFile, "w");
    if (fp == NULL) {
        printf("[Error] Unable to open %s for writing.\n", tmpFile);
        return 0;
    }

    fprintf(fp, "# MaintenanceID|VehicleID|Description|StartDate|EndDate|Cost|Status\n");
    for (int i = 0; i < maintenanceCount; i++) {
        fprintf(fp, "%s|%s|%s|%s|%s|%.2f|%s\n",
                maintenanceLogs[i].maintenanceId,
                maintenanceLogs[i].vehicleId,
                maintenanceLogs[i].description,
                maintenanceLogs[i].startDate,
                maintenanceLogs[i].endDate,
                maintenanceLogs[i].cost,
                maintenanceStatusToStr(maintenanceLogs[i].status));
    }

    int err = ferror(fp);
    fclose(fp);
    if (err) {
        remove(tmpFile);
        printf("[Error] Write error while saving maintenance log.\n");
        return 0;
    }
    return replaceFileAtomically(tmpFile, FILE_MAINTENANCE);
}

/* Append-only persistence using "a" mode to preserve historical rental records */
int appendRentalHistoryToFile(const RentalRecord *rec) {
    int needsHeader = 0;
    FILE *checkFp = fopen(FILE_RENTAL_HISTORY, "r");
    if (checkFp == NULL) {
        needsHeader = 1;
    } else {
        fseek(checkFp, 0, SEEK_END);
        if (ftell(checkFp) == 0) {
            needsHeader = 1;
        }
        fclose(checkFp);
    }

    FILE *fp = fopen(FILE_RENTAL_HISTORY, "a");
    if (fp == NULL) {
        printf("[Error] Unable to open %s for appending.\n", FILE_RENTAL_HISTORY);
        return 0;
    }

    if (needsHeader) {
        fprintf(fp, "# RentalID|VehicleID|CustomerID|VehicleType|CustomerType|StartDateTime|EndDateTime|ActualReturnDateTime|DurationDays|DailyFee|BaseCharge|DiscountRate|DiscountAmount|LateHours|LateCharge|FinalAmount|Status\n");
    }

    fprintf(fp, "%s|%s|%s|%s|%s|%s|%s|%s|%d|%.2f|%.2f|%.2f|%.2f|%d|%.2f|%.2f|%s\n",
            rec->rentalId,
            rec->vehicleId,
            rec->customerId,
            vehicleTypeToStr(rec->vehicleType),
            customerTypeToStr(rec->customerType),
            rec->startDateTime,
            rec->endDateTime,
            rec->actualReturnDateTime,
            rec->durationDays,
            rec->dailyFee,
            rec->baseCharge,
            rec->discountRate,
            rec->discountAmount,
            rec->lateHours,
            rec->lateCharge,
            rec->finalAmount,
            rentalStatusToStr(rec->status));

    int err = ferror(fp);
    fclose(fp);
    if (err) {
        printf("[Error] Write error while appending to %s.\n", FILE_RENTAL_HISTORY);
        return 0;
    }
    return 1;
}

void loadData(void) {
    loadVehicles();
    loadCustomers();
    loadActiveRentals();
    loadRentalHistory();
    loadMaintenance();
    syncAllVehicleStatuses();
}

void saveData(void) {
    syncAllVehicleStatuses();
    saveVehicles();
    saveCustomers();
    saveActiveRentals();
    saveMaintenance();
}

/* ============================================================================
 * 10. DISPLAY HELPERS
 * ============================================================================ */

void displayVehicleTypesTable(void) {
    printf("\n  Vehicle Types, Capacities & Daily Charges:\n");
    printf("  ------------------------------------------------------------------\n");
    printf("  No. | Type        | Registered / Cap | Daily Fee (Rs.)\n");
    printf("  ------------------------------------------------------------------\n");
    for (int i = 0; i < NUM_VEHICLE_TYPES; i++) {
        VehicleType t = (VehicleType)i;
        printf("   %d  | %-11s | %3d / %-10d | Rs. %10.2f\n",
               i + 1,
               vehicleTypeToStr(t),
               countVehiclesByType(t),
               getVehicleTypeCapacity(t),
               getVehicleTypeDailyFee(t));
    }
    printf("  ------------------------------------------------------------------\n");
}

void displayCustomerTypesTable(void) {
    printf("\n  Customer Types & Discount Rates:\n");
    printf("  --------------------------------------------\n");
    printf("  No. | Customer Type | Discount\n");
    printf("  --------------------------------------------\n");
    for (int i = 0; i < NUM_CUSTOMER_TYPES; i++) {
        CustomerType t = (CustomerType)i;
        printf("   %d  | %-13s | %5.0f%%\n",
               i + 1,
               customerTypeToStr(t),
               getCustomerDiscountRate(t));
    }
    printf("  --------------------------------------------\n");
}

/* filterType = -1 displays all types; 0..4 filters by VehicleType */
void displayVehiclesList(int filterType) {
    printf("\n---------------------------------------------------------------------------------------------\n");
    printf("%-9s | %-12s | %-22s | %-4s | %-11s | %-12s | %-11s\n",
           "Veh ID", "Plate No", "Make & Model", "Year", "Type", "Daily Fee", "Status");
    printf("---------------------------------------------------------------------------------------------\n");
    int shown = 0;
    for (int i = 0; i < vehicleCount; i++) {
        if (filterType >= 0 && (int)vehicles[i].type != filterType) continue;
        printf("%-9s | %-12s | %-22s | %4d | %-11s | Rs.%9.2f | %-11s\n",
               vehicles[i].vehicleId,
               vehicles[i].plateNumber,
               vehicles[i].makeModel,
               vehicles[i].year,
               vehicleTypeToStr(vehicles[i].type),
               vehicles[i].dailyFee,
               vehicleStatusToStr(vehicles[i].status));
        shown++;
    }
    if (shown == 0) {
        printf("  (No vehicles match the selected criteria.)\n");
    }
    printf("---------------------------------------------------------------------------------------------\n");
}

void displayCustomersList(void) {
    printf("\n--------------------------------------------------------------------------------------------------\n");
    printf("%-9s | %-22s | %-14s | %-14s | %-20s | %-10s\n",
           "Cust ID", "Name", "Phone", "License No", "Email", "Type");
    printf("--------------------------------------------------------------------------------------------------\n");
    if (customerCount == 0) {
        printf("  (No customers registered yet.)\n");
    }
    for (int i = 0; i < customerCount; i++) {
        printf("%-9s | %-22s | %-14s | %-14s | %-20s | %-10s\n",
               customers[i].customerId,
               customers[i].name,
               customers[i].phone,
               customers[i].licenseNo,
               customers[i].email,
               customerTypeToStr(customers[i].type));
    }
    printf("--------------------------------------------------------------------------------------------------\n");
}

/* filterStatus = -1 for all active, RENTAL_RESERVED, or RENTAL_RENTED */
void displayActiveRentalsTable(int filterStatus) {
    printf("\n-------------------------------------------------------------------------------------------------------------\n");
    printf("%-9s | %-8s | %-8s | %-10s | %-16s | %-16s | %-4s | %-12s | %-8s\n",
           "Rental ID", "Veh ID", "Cust ID", "Veh Type",
           "Start Date/Time", "End Date/Time", "Days", "Est. Net", "Status");
    printf("-------------------------------------------------------------------------------------------------------------\n");
    int shown = 0;
    for (int i = 0; i < activeRentalCount; i++) {
        if (filterStatus >= 0 && (int)activeRentals[i].status != filterStatus) continue;
        double estNet = activeRentals[i].baseCharge - activeRentals[i].discountAmount;
        printf("%-9s | %-8s | %-8s | %-10s | %-16s | %-16s | %4d | Rs.%9.2f | %-8s\n",
               activeRentals[i].rentalId,
               activeRentals[i].vehicleId,
               activeRentals[i].customerId,
               vehicleTypeToStr(activeRentals[i].vehicleType),
               activeRentals[i].startDateTime,
               activeRentals[i].endDateTime,
               activeRentals[i].durationDays,
               estNet,
               rentalStatusToStr(activeRentals[i].status));
        shown++;
    }
    if (shown == 0) {
        printf("  (No matching active rental/reservation records found.)\n");
    }
    printf("-------------------------------------------------------------------------------------------------------------\n");
}

void displayRentalReceipt(const RentalRecord *rec, const Vehicle *v, const Customer *c) {
    printf("\n======================================================================\n");
    printf("                    VEHICLE RENTAL PAYMENT RECEIPT                    \n");
    printf("======================================================================\n");
    printf("  Rental ID        : %s\n", rec->rentalId);
    printf("  Status           : %s\n", rentalStatusToStr(rec->status));
    printf("  ------------------------------------------------------------------\n");
    if (c != NULL) {
        printf("  Customer         : %s (%s) [%s - %.0f%% discount]\n",
               c->name, c->customerId, customerTypeToStr(c->type), rec->discountRate);
    } else {
        printf("  Customer ID      : %s [%s - %.0f%% discount]\n",
               rec->customerId, customerTypeToStr(rec->customerType), rec->discountRate);
    }
    if (v != NULL) {
        printf("  Vehicle          : %s - %s (%s, Plate: %s)\n",
               v->vehicleId, v->makeModel, vehicleTypeToStr(v->type), v->plateNumber);
    } else {
        printf("  Vehicle ID       : %s (%s)\n",
               rec->vehicleId, vehicleTypeToStr(rec->vehicleType));
    }
    printf("  ------------------------------------------------------------------\n");
    printf("  Scheduled Start  : %s\n", rec->startDateTime);
    printf("  Scheduled End    : %s\n", rec->endDateTime);
    printf("  Actual Return    : %s\n", rec->actualReturnDateTime);
    printf("  Rental Duration  : %d day(s)\n", rec->durationDays);
    printf("  Daily Fee        : Rs. %10.2f\n", rec->dailyFee);
    printf("  ------------------------------------------------------------------\n");
    printf("  Base Charge      : Rs. %10.2f  (%d day(s) x Rs. %.2f)\n",
           rec->baseCharge, rec->durationDays, rec->dailyFee);
    printf("  Customer Discount: -Rs.%10.2f  (%.0f%% %s)\n",
           rec->discountAmount, rec->discountRate, customerTypeToStr(rec->customerType));
    if (rec->lateHours > 0) {
        printf("  Late Return Fee  : +Rs.%10.2f  (%d hour(s) x Rs. %.2f/hr)\n",
               rec->lateCharge, rec->lateHours, LATE_FEE_PER_HOUR);
    } else {
        printf("  Late Return Fee  : Rs. %10.2f  (Returned on time)\n", 0.0);
    }
    printf("  ==================================================================\n");
    printf("  FINAL PAYABLE    : Rs. %10.2f\n", rec->finalAmount);
    printf("======================================================================\n");
}

/* ============================================================================
 * 11. MAIN FUNCTIONAL OPERATIONS (MENU 1 - 9)
 * ============================================================================ */

/* Option 1: Register Vehicle */
void registerVehicle(void) {
    printf("\n============================================================\n");
    printf("                     REGISTER VEHICLE                       \n");
    printf("============================================================\n");

    if (vehicleCount >= MAX_VEHICLES) {
        printf("[Error] Maximum fleet capacity (%d vehicles) reached.\n", MAX_VEHICLES);
        return;
    }

    displayVehicleTypesTable();
    int eof = 0;
    int typeChoice = readIntInRange("Select Vehicle Type (1-5, 0 to cancel): ", 0, NUM_VEHICLE_TYPES, &eof);
    if (eof || typeChoice == 0) {
        printf("[Info] Vehicle registration cancelled.\n");
        return;
    }

    VehicleType vType = (VehicleType)(typeChoice - 1);
    int currentTypeCount = countVehiclesByType(vType);
    int typeCapacity = getVehicleTypeCapacity(vType);
    if (currentTypeCount >= typeCapacity) {
        printf("[Error] Capacity limit reached for %s (%d/%d). Cannot register more.\n",
               vehicleTypeToStr(vType), currentTypeCount, typeCapacity);
        return;
    }

    Vehicle v;
    memset(&v, 0, sizeof(v));
    v.type = vType;
    v.dailyFee = getVehicleTypeDailyFee(vType);
    v.status = VEH_STATUS_AVAILABLE;

    char customId[20];
    while (1) {
        if (!readOptionalId("Enter Vehicle ID (or press Enter to auto-generate): ",
                            customId, sizeof(customId))) {
            generateNextVehicleId(v.vehicleId, sizeof(v.vehicleId));
            printf("[Info] Auto-generated Vehicle ID: %s\n", v.vehicleId);
            break;
        }
        if (findVehicleIndexById(customId) != -1) {
            printf("[Error] Vehicle ID '%s' already exists. Enter a unique ID.\n", customId);
            continue;
        }
        strcpy(v.vehicleId, customId);
        updateSeqFromId(v.vehicleId, "VEH", &nextVehicleSeq);
        break;
    }

    while (1) {
        readValidatedString("Enter Registration / Plate Number (e.g., CAB-1234): ",
                            v.plateNumber, sizeof(v.plateNumber), 0);
        if (v.plateNumber[0] == '\0') return;
        if (findVehicleIndexByPlate(v.plateNumber) != -1) {
            printf("[Error] Plate number '%s' is already registered.\n", v.plateNumber);
            continue;
        }
        break;
    }

    readValidatedString("Enter Vehicle Make & Model (e.g., Toyota Corolla): ",
                        v.makeModel, sizeof(v.makeModel), 1);
    if (v.makeModel[0] == '\0') return;

    v.year = readIntInRange("Enter Manufacture Year (1990-2030): ", 1990, 2030, &eof);
    if (eof) return;

    vehicles[vehicleCount++] = v;
    saveVehicles();

    printf("\n[Success] Vehicle registered successfully!\n");
    printf("  Vehicle ID : %s | Plate: %s | %s (%d)\n",
           v.vehicleId, v.plateNumber, v.makeModel, v.year);
    printf("  Type       : %s | Daily Fee: Rs. %.2f | Status: %s\n",
           vehicleTypeToStr(v.type), v.dailyFee, vehicleStatusToStr(v.status));
    printf("  Category Usage: %d / %d\n", countVehiclesByType(v.type), typeCapacity);
}

/* Option 2: Register Customer */
void registerCustomer(void) {
    printf("\n============================================================\n");
    printf("                     REGISTER CUSTOMER                      \n");
    printf("============================================================\n");

    if (customerCount >= MAX_CUSTOMERS) {
        printf("[Error] Maximum customer limit (%d) reached.\n", MAX_CUSTOMERS);
        return;
    }

    Customer c;
    memset(&c, 0, sizeof(c));

    char customId[20];
    while (1) {
        if (!readOptionalId("Enter Customer ID (or press Enter to auto-generate): ",
                            customId, sizeof(customId))) {
            generateNextCustomerId(c.customerId, sizeof(c.customerId));
            printf("[Info] Auto-generated Customer ID: %s\n", c.customerId);
            break;
        }
        if (findCustomerIndexById(customId) != -1) {
            printf("[Error] Customer ID '%s' already exists. Enter a unique ID.\n", customId);
            continue;
        }
        strcpy(c.customerId, customId);
        updateSeqFromId(c.customerId, "CUST", &nextCustomerSeq);
        break;
    }

    readValidatedString("Enter Customer Full Name: ", c.name, sizeof(c.name), 1);
    if (c.name[0] == '\0') return;

    readValidatedString("Enter Phone Number: ", c.phone, sizeof(c.phone), 0);
    if (c.phone[0] == '\0') return;

    readValidatedString("Enter Driving License / NIC No: ", c.licenseNo, sizeof(c.licenseNo), 0);
    if (c.licenseNo[0] == '\0') return;

    readValidatedString("Enter Email Address: ", c.email, sizeof(c.email), 0);
    if (c.email[0] == '\0') return;

    displayCustomerTypesTable();
    int eof = 0;
    int typeChoice = readIntInRange("Select Customer Type (1-4): ", 1, NUM_CUSTOMER_TYPES, &eof);
    if (eof) return;
    c.type = (CustomerType)(typeChoice - 1);

    customers[customerCount++] = c;
    saveCustomers();

    printf("\n[Success] Customer registered successfully!\n");
    printf("  Customer ID: %s | Name: %s | Type: %s (%.0f%% discount)\n",
           c.customerId, c.name, customerTypeToStr(c.type),
           getCustomerDiscountRate(c.type));
}

/* Option 3: Check Availability */
void checkAvailability(void) {
    syncAllVehicleStatuses();

    printf("\n============================================================\n");
    printf("                  CHECK VEHICLE AVAILABILITY                \n");
    printf("============================================================\n");
    printf("  1. View Current Fleet Availability Summary & Vehicles\n");
    printf("  2. Check Availability for a Specific Rental Period\n");
    printf("  3. View Registered Customers\n");
    printf("  4. Back to Main Menu\n");

    int eof = 0;
    int mode = readIntInRange("Select Option (1-4): ", 1, 4, &eof);
    if (eof || mode == 4) return;

    if (mode == 3) {
        displayCustomersList();
        return;
    }

    printf("\nFilter by Vehicle Type:\n");
    printf("  0. All Vehicle Types\n");
    for (int i = 0; i < NUM_VEHICLE_TYPES; i++) {
        printf("  %d. %s (Rs. %.2f/day)\n",
               i + 1, vehicleTypeToStr((VehicleType)i), getVehicleTypeDailyFee((VehicleType)i));
    }
    int typeOpt = readIntInRange("Select Type Filter (0-5): ", 0, NUM_VEHICLE_TYPES, &eof);
    if (eof) return;
    int filterType = (typeOpt == 0) ? -1 : (typeOpt - 1);

    if (mode == 1) {
        printf("\nFleet Availability Summary by Vehicle Type:\n");
        printf("-------------------------------------------------------------------------------------\n");
        printf("%-11s | %-4s | %-4s | %-9s | %-8s | %-6s | %-11s | %-11s\n",
               "Type", "Cap", "Reg", "Available", "Reserved", "Rented", "Maintenance", "Daily Fee");
        printf("-------------------------------------------------------------------------------------\n");
        for (int t = 0; t < NUM_VEHICLE_TYPES; t++) {
            if (filterType >= 0 && t != filterType) continue;
            int reg = 0, avail = 0, res = 0, rent = 0, maint = 0;
            for (int i = 0; i < vehicleCount; i++) {
                if ((int)vehicles[i].type != t) continue;
                reg++;
                switch (vehicles[i].status) {
                    case VEH_STATUS_AVAILABLE:   avail++; break;
                    case VEH_STATUS_RESERVED:    res++;   break;
                    case VEH_STATUS_RENTED:      rent++;  break;
                    case VEH_STATUS_MAINTENANCE: maint++; break;
                }
            }
            printf("%-11s | %4d | %4d | %9d | %8d | %6d | %11d | Rs.%8.2f\n",
                   vehicleTypeToStr((VehicleType)t),
                   getVehicleTypeCapacity((VehicleType)t),
                   reg, avail, res, rent, maint,
                   getVehicleTypeDailyFee((VehicleType)t));
        }
        printf("-------------------------------------------------------------------------------------\n");
        displayVehiclesList(filterType);
        return;
    }

    /* Mode 2: Check availability for specific period */
    char startDT[20], endDT[20];
    readValidDateOrDateTime("Enter Start Date/Time (YYYY-MM-DD or YYYY-MM-DD HH:MM): ",
                            startDT, sizeof(startDT), 0);
    readValidDateOrDateTime("Enter End Date/Time   (YYYY-MM-DD or YYYY-MM-DD HH:MM): ",
                            endDT, sizeof(endDT), 0);

    int days = calculateRentalDays(startDT, endDT);
    if (days <= 0) {
        printf("[Error] Invalid rental period: End date/time must be after start date/time.\n");
        return;
    }

    printf("\nVehicles Available from %s to %s (%d day(s)):\n", startDT, endDT, days);
    printf("---------------------------------------------------------------------------------------------\n");
    printf("%-9s | %-12s | %-22s | %-4s | %-11s | %-12s | %-11s\n",
           "Veh ID", "Plate No", "Make & Model", "Year", "Type", "Daily Fee", "Current St.");
    printf("---------------------------------------------------------------------------------------------\n");
    int availableCount = 0;
    for (int i = 0; i < vehicleCount; i++) {
        if (filterType >= 0 && (int)vehicles[i].type != filterType) continue;
        if (isVehicleAvailableForPeriod(vehicles[i].vehicleId, startDT, endDT, -1)) {
            printf("%-9s | %-12s | %-22s | %4d | %-11s | Rs.%9.2f | %-11s\n",
                   vehicles[i].vehicleId,
                   vehicles[i].plateNumber,
                   vehicles[i].makeModel,
                   vehicles[i].year,
                   vehicleTypeToStr(vehicles[i].type),
                   vehicles[i].dailyFee,
                   vehicleStatusToStr(vehicles[i].status));
            availableCount++;
        }
    }
    if (availableCount == 0) {
        printf("  (No vehicles are available for the requested period.)\n");
    }
    printf("---------------------------------------------------------------------------------------------\n");
    printf("Total Available for Period: %d\n", availableCount);
}

/* Option 4: Reserve Vehicle */
void reserveVehicle(void) {
    syncAllVehicleStatuses();

    printf("\n============================================================\n");
    printf("                      RESERVE VEHICLE                       \n");
    printf("============================================================\n");

    if (vehicleCount == 0) {
        printf("[Error] No vehicles registered. Please register a vehicle first.\n");
        return;
    }
    if (customerCount == 0) {
        printf("[Error] No customers registered. Please register a customer first.\n");
        return;
    }
    if (activeRentalCount >= MAX_ACTIVE_RENTALS) {
        printf("[Error] Maximum active rental/reservation limit reached.\n");
        return;
    }

    char customerId[20];
    readValidatedString("Enter Customer ID: ", customerId, sizeof(customerId), 0);
    int cIdx = findCustomerIndexById(customerId);
    if (cIdx < 0) {
        printf("[Error] Customer '%s' not found.\n", customerId);
        return;
    }

    displayVehiclesList(-1);

    char vehicleId[20];
    readValidatedString("Enter Vehicle ID to Reserve: ", vehicleId, sizeof(vehicleId), 0);
    int vIdx = findVehicleIndexById(vehicleId);
    if (vIdx < 0) {
        printf("[Error] Vehicle '%s' not found.\n", vehicleId);
        return;
    }

    /* Business Rule: A rented vehicle cannot be reserved */
    if (vehicles[vIdx].status == VEH_STATUS_RENTED || hasActiveRentedRecord(vehicles[vIdx].vehicleId)) {
        printf("[Error] Business Rule Violation: Vehicle %s (%s) is currently RENTED and cannot be reserved.\n",
               vehicles[vIdx].vehicleId, vehicles[vIdx].makeModel);
        return;
    }

    /* Business Rule: A vehicle under maintenance cannot be reserved/rented */
    if (vehicles[vIdx].status == VEH_STATUS_MAINTENANCE || hasActiveMaintenance(vehicles[vIdx].vehicleId)) {
        printf("[Error] Business Rule Violation: Vehicle %s (%s) is currently under MAINTENANCE and cannot be reserved.\n",
               vehicles[vIdx].vehicleId, vehicles[vIdx].makeModel);
        return;
    }

    char startDT[20], endDT[20];
    readValidDateOrDateTime("Enter Reservation Start (YYYY-MM-DD or YYYY-MM-DD HH:MM): ",
                            startDT, sizeof(startDT), 0);
    readValidDateOrDateTime("Enter Reservation End   (YYYY-MM-DD or YYYY-MM-DD HH:MM): ",
                            endDT, sizeof(endDT), 0);

    /* Business Rule: Rental periods must be valid */
    int days = calculateRentalDays(startDT, endDT);
    if (days <= 0) {
        printf("[Error] Invalid rental period: End date/time must be strictly after start date/time.\n");
        return;
    }

    /* Business Rule: A vehicle cannot have overlapping reservations */
    int conflictIdx = findOverlappingActiveRental(vehicles[vIdx].vehicleId, startDT, endDT, -1);
    if (conflictIdx != -1) {
        printf("[Error] Business Rule Violation: Vehicle %s already has an overlapping %s (%s: %s to %s).\n",
               vehicles[vIdx].vehicleId,
               rentalStatusToStr(activeRentals[conflictIdx].status),
               activeRentals[conflictIdx].rentalId,
               activeRentals[conflictIdx].startDateTime,
               activeRentals[conflictIdx].endDateTime);
        return;
    }

    RentalRecord r;
    memset(&r, 0, sizeof(r));
    generateNextRentalId(r.rentalId, sizeof(r.rentalId));
    strcpy(r.vehicleId, vehicles[vIdx].vehicleId);
    strcpy(r.customerId, customers[cIdx].customerId);
    r.vehicleType = vehicles[vIdx].type;
    r.customerType = customers[cIdx].type;
    strcpy(r.startDateTime, startDT);
    strcpy(r.endDateTime, endDT);
    snprintf(r.actualReturnDateTime, sizeof(r.actualReturnDateTime), "N/A");
    r.durationDays = days;
    r.lateHours = 0;
    r.status = RENTAL_RESERVED;

    computeRentalCharges(&r, vehicles[vIdx].dailyFee,
                         getCustomerDiscountRate(customers[cIdx].type));

    activeRentals[activeRentalCount++] = r;
    syncAllVehicleStatuses();
    saveActiveRentals();
    saveVehicles();

    printf("\n[Success] Vehicle reserved successfully!\n");
    printf("  Reservation ID : %s\n", r.rentalId);
    printf("  Customer       : %s (%s - %s, %.0f%% discount)\n",
           customers[cIdx].name, customers[cIdx].customerId,
           customerTypeToStr(customers[cIdx].type), r.discountRate);
    printf("  Vehicle        : %s - %s (%s)\n",
           vehicles[vIdx].vehicleId, vehicles[vIdx].makeModel,
           vehicleTypeToStr(vehicles[vIdx].type));
    printf("  Period         : %s to %s (%d day(s))\n", r.startDateTime, r.endDateTime, r.durationDays);
    printf("  Base Charge    : Rs. %.2f | Discount: Rs. %.2f | Est. Payable: Rs. %.2f\n",
           r.baseCharge, r.discountAmount, r.finalAmount);
}

/* Option 5: Cancel Reservation */
void cancelReservation(void) {
    syncAllVehicleStatuses();

    printf("\n============================================================\n");
    printf("                     CANCEL RESERVATION                     \n");
    printf("============================================================\n");

    int reservedCount = 0;
    for (int i = 0; i < activeRentalCount; i++) {
        if (activeRentals[i].status == RENTAL_RESERVED) reservedCount++;
    }
    if (reservedCount == 0) {
        printf("[Info] There are currently no active reservations to cancel.\n");
        return;
    }

    displayActiveRentalsTable(RENTAL_RESERVED);

    char rentalId[20];
    readValidatedString("Enter Reservation ID to Cancel: ", rentalId, sizeof(rentalId), 0);
    int idx = findActiveRentalIndexById(rentalId);
    if (idx < 0) {
        printf("[Error] Active reservation '%s' not found.\n", rentalId);
        return;
    }

    if (activeRentals[idx].status != RENTAL_RESERVED) {
        printf("[Error] Record %s is currently %s (already picked up). Use 'Return Vehicle' instead.\n",
               activeRentals[idx].rentalId, rentalStatusToStr(activeRentals[idx].status));
        return;
    }

    RentalRecord cancelled = activeRentals[idx];
    cancelled.status = RENTAL_CANCELLED;
    getCurrentDateTimeStr(cancelled.actualReturnDateTime, sizeof(cancelled.actualReturnDateTime));
    cancelled.lateHours = 0;
    cancelled.lateCharge = 0.0;
    cancelled.finalAmount = 0.0;

    /* Append cancelled record to append-only rental_history.txt */
    appendRentalHistoryToFile(&cancelled);
    if (rentalHistoryCount < MAX_RENTAL_HISTORY) {
        rentalHistory[rentalHistoryCount++] = cancelled;
    }

    /* Remove from active rentals array */
    for (int i = idx; i < activeRentalCount - 1; i++) {
        activeRentals[i] = activeRentals[i + 1];
    }
    activeRentalCount--;

    syncAllVehicleStatuses();
    saveActiveRentals();
    saveVehicles();

    printf("\n[Success] Reservation %s for Vehicle %s has been CANCELLED.\n",
           cancelled.rentalId, cancelled.vehicleId);
    printf("  Cancellation logged to %s and vehicle status updated.\n", FILE_RENTAL_HISTORY);
}

/* Option 6: Rent Vehicle (Convert Reservation OR Direct Walk-in Rental) */
void rentVehicle(void) {
    syncAllVehicleStatuses();

    printf("\n============================================================\n");
    printf("                        RENT VEHICLE                        \n");
    printf("============================================================\n");
    printf("  1. Convert Existing Reservation to Active Rental (Pickup)\n");
    printf("  2. Direct Walk-in Rental (Without Prior Reservation)\n");
    printf("  3. Back to Main Menu\n");

    int eof = 0;
    int choice = readIntInRange("Select Option (1-3): ", 1, 3, &eof);
    if (eof || choice == 3) return;

    if (choice == 1) {
        int resCount = 0;
        for (int i = 0; i < activeRentalCount; i++) {
            if (activeRentals[i].status == RENTAL_RESERVED) resCount++;
        }
        if (resCount == 0) {
            printf("[Info] No active reservations available for pickup.\n");
            return;
        }

        displayActiveRentalsTable(RENTAL_RESERVED);
        char rentalId[20];
        readValidatedString("Enter Reservation ID for Pickup: ", rentalId, sizeof(rentalId), 0);
        int rIdx = findActiveRentalIndexById(rentalId);
        if (rIdx < 0) {
            printf("[Error] Reservation '%s' not found.\n", rentalId);
            return;
        }
        if (activeRentals[rIdx].status != RENTAL_RESERVED) {
            printf("[Error] Record '%s' is already %s.\n",
                   activeRentals[rIdx].rentalId, rentalStatusToStr(activeRentals[rIdx].status));
            return;
        }

        int vIdx = findVehicleIndexById(activeRentals[rIdx].vehicleId);
        if (vIdx < 0) {
            printf("[Error] Associated vehicle '%s' not found.\n", activeRentals[rIdx].vehicleId);
            return;
        }

        /* Business Rule: Vehicle under maintenance cannot be rented */
        if (vehicles[vIdx].status == VEH_STATUS_MAINTENANCE || hasActiveMaintenance(vehicles[vIdx].vehicleId)) {
            printf("[Error] Business Rule Violation: Vehicle %s is under MAINTENANCE and cannot be rented.\n",
                   vehicles[vIdx].vehicleId);
            return;
        }

        /* Business Rule: Already rented vehicle cannot be rented again */
        if (hasActiveRentedRecord(vehicles[vIdx].vehicleId)) {
            printf("[Error] Business Rule Violation: Vehicle %s is already RENTED out.\n",
                   vehicles[vIdx].vehicleId);
            return;
        }

        activeRentals[rIdx].status = RENTAL_RENTED;
        syncAllVehicleStatuses();
        saveActiveRentals();
        saveVehicles();

        printf("\n[Success] Reservation %s converted to ACTIVE RENTAL!\n", activeRentals[rIdx].rentalId);
        printf("  Vehicle %s (%s) handed over to Customer %s.\n",
               vehicles[vIdx].vehicleId, vehicles[vIdx].makeModel,
               activeRentals[rIdx].customerId);
        printf("  Scheduled Return: %s | Est. Payable: Rs. %.2f\n",
               activeRentals[rIdx].endDateTime,
               activeRentals[rIdx].baseCharge - activeRentals[rIdx].discountAmount);
        return;
    }

    /* Direct Walk-in Rental */
    if (vehicleCount == 0 || customerCount == 0) {
        printf("[Error] Ensure at least one vehicle and one customer are registered first.\n");
        return;
    }
    if (activeRentalCount >= MAX_ACTIVE_RENTALS) {
        printf("[Error] Maximum active rental limit reached.\n");
        return;
    }

    char customerId[20];
    readValidatedString("Enter Customer ID: ", customerId, sizeof(customerId), 0);
    int cIdx = findCustomerIndexById(customerId);
    if (cIdx < 0) {
        printf("[Error] Customer '%s' not found.\n", customerId);
        return;
    }

    displayVehiclesList(-1);
    char vehicleId[20];
    readValidatedString("Enter Vehicle ID to Rent: ", vehicleId, sizeof(vehicleId), 0);
    int vIdx = findVehicleIndexById(vehicleId);
    if (vIdx < 0) {
        printf("[Error] Vehicle '%s' not found.\n", vehicleId);
        return;
    }

    /* Business Rule: Vehicle under maintenance cannot be rented */
    if (vehicles[vIdx].status == VEH_STATUS_MAINTENANCE || hasActiveMaintenance(vehicles[vIdx].vehicleId)) {
        printf("[Error] Business Rule Violation: Vehicle %s (%s) is under MAINTENANCE and cannot be rented.\n",
               vehicles[vIdx].vehicleId, vehicles[vIdx].makeModel);
        return;
    }

    /* Business Rule: Already rented vehicle cannot be rented */
    if (vehicles[vIdx].status == VEH_STATUS_RENTED || hasActiveRentedRecord(vehicles[vIdx].vehicleId)) {
        printf("[Error] Business Rule Violation: Vehicle %s (%s) is already RENTED.\n",
               vehicles[vIdx].vehicleId, vehicles[vIdx].makeModel);
        return;
    }

    char startDT[20], endDT[20];
    readValidDateOrDateTime("Enter Rental Start (YYYY-MM-DD or YYYY-MM-DD HH:MM, Enter for now): ",
                            startDT, sizeof(startDT), 1);
    readValidDateOrDateTime("Enter Rental End   (YYYY-MM-DD or YYYY-MM-DD HH:MM): ",
                            endDT, sizeof(endDT), 0);

    int days = calculateRentalDays(startDT, endDT);
    if (days <= 0) {
        printf("[Error] Invalid rental period: End date/time must be strictly after start date/time.\n");
        return;
    }

    /* Business Rule: No overlapping reservations/rentals */
    int conflictIdx = findOverlappingActiveRental(vehicles[vIdx].vehicleId, startDT, endDT, -1);
    if (conflictIdx != -1) {
        printf("[Error] Business Rule Violation: Vehicle %s has an overlapping %s (%s: %s to %s).\n",
               vehicles[vIdx].vehicleId,
               rentalStatusToStr(activeRentals[conflictIdx].status),
               activeRentals[conflictIdx].rentalId,
               activeRentals[conflictIdx].startDateTime,
               activeRentals[conflictIdx].endDateTime);
        return;
    }

    RentalRecord r;
    memset(&r, 0, sizeof(r));
    generateNextRentalId(r.rentalId, sizeof(r.rentalId));
    strcpy(r.vehicleId, vehicles[vIdx].vehicleId);
    strcpy(r.customerId, customers[cIdx].customerId);
    r.vehicleType = vehicles[vIdx].type;
    r.customerType = customers[cIdx].type;
    strcpy(r.startDateTime, startDT);
    strcpy(r.endDateTime, endDT);
    snprintf(r.actualReturnDateTime, sizeof(r.actualReturnDateTime), "N/A");
    r.durationDays = days;
    r.lateHours = 0;
    r.status = RENTAL_RENTED;

    computeRentalCharges(&r, vehicles[vIdx].dailyFee,
                         getCustomerDiscountRate(customers[cIdx].type));

    activeRentals[activeRentalCount++] = r;
    syncAllVehicleStatuses();
    saveActiveRentals();
    saveVehicles();

    printf("\n[Success] Vehicle rented out successfully!\n");
    printf("  Rental ID      : %s\n", r.rentalId);
    printf("  Customer       : %s (%s - %s, %.0f%% discount)\n",
           customers[cIdx].name, customers[cIdx].customerId,
           customerTypeToStr(customers[cIdx].type), r.discountRate);
    printf("  Vehicle        : %s - %s (%s)\n",
           vehicles[vIdx].vehicleId, vehicles[vIdx].makeModel,
           vehicleTypeToStr(vehicles[vIdx].type));
    printf("  Rental Period  : %s to %s (%d day(s))\n", r.startDateTime, r.endDateTime, r.durationDays);
    printf("  Base Charge    : Rs. %.2f | Discount: Rs. %.2f | Est. Payable: Rs. %.2f\n",
           r.baseCharge, r.discountAmount, r.finalAmount);
}

/* Option 7: Return Vehicle */
void returnVehicle(void) {
    syncAllVehicleStatuses();

    printf("\n============================================================\n");
    printf("                       RETURN VEHICLE                       \n");
    printf("============================================================\n");

    int rentedCount = 0;
    for (int i = 0; i < activeRentalCount; i++) {
        if (activeRentals[i].status == RENTAL_RENTED) rentedCount++;
    }
    if (rentedCount == 0) {
        printf("[Info] No vehicles are currently rented out.\n");
        return;
    }

    displayActiveRentalsTable(RENTAL_RENTED);

    char rentalId[20];
    readValidatedString("Enter Active Rental ID to Return: ", rentalId, sizeof(rentalId), 0);
    int idx = findActiveRentalIndexById(rentalId);
    if (idx < 0) {
        printf("[Error] Active rental '%s' not found.\n", rentalId);
        return;
    }

    if (activeRentals[idx].status != RENTAL_RENTED) {
        printf("[Error] Record %s is currently %s (not checked out as RENTED).\n",
               activeRentals[idx].rentalId, rentalStatusToStr(activeRentals[idx].status));
        return;
    }

    char actualReturnDT[20];
    while (1) {
        readValidDateOrDateTime(
            "Enter Actual Return Date/Time (YYYY-MM-DD HH:MM, or Enter for now): ",
            actualReturnDT, sizeof(actualReturnDT), 1);

        int okStart = 0, okActual = 0;
        long long startMin  = dateTimeToMinutes(activeRentals[idx].startDateTime, &okStart);
        long long actualMin = dateTimeToMinutes(actualReturnDT, &okActual);
        if (!okStart || !okActual || actualMin < startMin) {
            printf("[Error] Actual return time (%s) cannot be earlier than rental start (%s).\n",
                   actualReturnDT, activeRentals[idx].startDateTime);
            continue;
        }
        break;
    }

    RentalRecord completed = activeRentals[idx];
    strcpy(completed.actualReturnDateTime, actualReturnDT);
    completed.lateHours = calculateLateHours(completed.endDateTime, actualReturnDT);
    completed.status = RENTAL_COMPLETED;
    computeRentalCharges(&completed, completed.dailyFee, completed.discountRate);

    int vIdx = findVehicleIndexById(completed.vehicleId);
    int cIdx = findCustomerIndexById(completed.customerId);

    displayRentalReceipt(&completed,
                         (vIdx >= 0) ? &vehicles[vIdx] : NULL,
                         (cIdx >= 0) ? &customers[cIdx] : NULL);

    /* Preserve completed rental permanently in append-only rental_history.txt */
    appendRentalHistoryToFile(&completed);
    if (rentalHistoryCount < MAX_RENTAL_HISTORY) {
        rentalHistory[rentalHistoryCount++] = completed;
    }

    /* Remove from active rentals */
    for (int i = idx; i < activeRentalCount - 1; i++) {
        activeRentals[i] = activeRentals[i + 1];
    }
    activeRentalCount--;

    syncAllVehicleStatuses();
    saveActiveRentals();
    saveVehicles();

    printf("\n[Success] Vehicle %s returned and payment recorded to %s!\n",
           completed.vehicleId, FILE_RENTAL_HISTORY);
}

/* Option 8: Register Maintenance */
void registerMaintenance(void) {
    syncAllVehicleStatuses();

    printf("\n============================================================\n");
    printf("                   VEHICLE MAINTENANCE                      \n");
    printf("============================================================\n");
    printf("  1. Register Vehicle for Maintenance\n");
    printf("  2. Complete Ongoing Maintenance\n");
    printf("  3. View Maintenance History\n");
    printf("  4. Back to Main Menu\n");

    int eof = 0;
    int choice = readIntInRange("Select Option (1-4): ", 1, 4, &eof);
    if (eof || choice == 4) return;

    if (choice == 1) {
        if (vehicleCount == 0) {
            printf("[Error] No vehicles registered.\n");
            return;
        }
        if (maintenanceCount >= MAX_MAINTENANCE) {
            printf("[Error] Maintenance log capacity reached.\n");
            return;
        }

        displayVehiclesList(-1);

        char vehicleId[20];
        readValidatedString("Enter Vehicle ID for Maintenance: ", vehicleId, sizeof(vehicleId), 0);
        int vIdx = findVehicleIndexById(vehicleId);
        if (vIdx < 0) {
            printf("[Error] Vehicle '%s' not found.\n", vehicleId);
            return;
        }

        if (vehicles[vIdx].status == VEH_STATUS_RENTED || hasActiveRentedRecord(vehicles[vIdx].vehicleId)) {
            printf("[Error] Vehicle %s is currently RENTED. It must be returned before maintenance.\n",
                   vehicles[vIdx].vehicleId);
            return;
        }
        if (vehicles[vIdx].status == VEH_STATUS_MAINTENANCE || hasActiveMaintenance(vehicles[vIdx].vehicleId)) {
            printf("[Error] Vehicle %s is already under MAINTENANCE.\n", vehicles[vIdx].vehicleId);
            return;
        }
        if (hasAnyActiveReservation(vehicles[vIdx].vehicleId)) {
            printf("[Error] Vehicle %s has active reservations. Cancel them before placing it under maintenance.\n",
                   vehicles[vIdx].vehicleId);
            return;
        }

        MaintenanceRecord m;
        memset(&m, 0, sizeof(m));
        generateNextMaintenanceId(m.maintenanceId, sizeof(m.maintenanceId));
        strcpy(m.vehicleId, vehicles[vIdx].vehicleId);
        readValidatedString("Enter Maintenance Description / Issue: ",
                            m.description, sizeof(m.description), 1);
        if (m.description[0] == '\0') return;

        readValidDate("Enter Maintenance Start Date (YYYY-MM-DD, Enter for today): ",
                      m.startDate, sizeof(m.startDate), 1);
        snprintf(m.endDate, sizeof(m.endDate), "N/A");
        m.cost = readDoubleInRange("Enter Estimated Maintenance Cost (Rs.): ", 0.0, 10000000.0);
        m.status = MAINT_IN_PROGRESS;

        maintenanceLogs[maintenanceCount++] = m;
        syncAllVehicleStatuses();
        saveMaintenance();
        saveVehicles();

        printf("\n[Success] Maintenance %s registered for Vehicle %s (%s).\n",
               m.maintenanceId, vehicles[vIdx].vehicleId, vehicles[vIdx].makeModel);
        printf("  Vehicle status is now MAINTENANCE and cannot be rented or reserved.\n");
        return;
    }

    if (choice == 2) {
        int activeCount = 0;
        printf("\nActive Maintenance Records:\n");
        printf("-------------------------------------------------------------------------------------------\n");
        printf("%-9s | %-9s | %-30s | %-10s | %-11s | %-11s\n",
               "Maint ID", "Veh ID", "Description", "Start Date", "Cost (Rs.)", "Status");
        printf("-------------------------------------------------------------------------------------------\n");
        for (int i = 0; i < maintenanceCount; i++) {
            if (maintenanceLogs[i].status == MAINT_IN_PROGRESS) {
                printf("%-9s | %-9s | %-30s | %-10s | %11.2f | %-11s\n",
                       maintenanceLogs[i].maintenanceId,
                       maintenanceLogs[i].vehicleId,
                       maintenanceLogs[i].description,
                       maintenanceLogs[i].startDate,
                       maintenanceLogs[i].cost,
                       maintenanceStatusToStr(maintenanceLogs[i].status));
                activeCount++;
            }
        }
        printf("-------------------------------------------------------------------------------------------\n");

        if (activeCount == 0) {
            printf("[Info] No vehicles are currently under maintenance.\n");
            return;
        }

        char maintId[20];
        readValidatedString("Enter Maintenance ID to Complete: ", maintId, sizeof(maintId), 0);
        int mIdx = findMaintenanceIndexById(maintId);
        if (mIdx < 0) {
            printf("[Error] Maintenance record '%s' not found.\n", maintId);
            return;
        }
        if (maintenanceLogs[mIdx].status != MAINT_IN_PROGRESS) {
            printf("[Error] Maintenance record '%s' is already COMPLETED.\n", maintId);
            return;
        }

        char endDate[12];
        while (1) {
            readValidDate("Enter Completion Date (YYYY-MM-DD, Enter for today): ",
                          endDate, sizeof(endDate), 1);
            int y1, m1, d1, y2, m2, d2;
            parseDate(maintenanceLogs[mIdx].startDate, &y1, &m1, &d1);
            parseDate(endDate, &y2, &m2, &d2);
            if (dateToSerialDay(y2, m2, d2) < dateToSerialDay(y1, m1, d1)) {
                printf("[Error] Completion date cannot be earlier than start date (%s).\n",
                       maintenanceLogs[mIdx].startDate);
                continue;
            }
            break;
        }

        double finalCost = readDoubleInRange("Enter Final Maintenance Cost (Rs.): ", 0.0, 10000000.0);
        strcpy(maintenanceLogs[mIdx].endDate, endDate);
        maintenanceLogs[mIdx].cost = finalCost;
        maintenanceLogs[mIdx].status = MAINT_COMPLETED;

        syncAllVehicleStatuses();
        saveMaintenance();
        saveVehicles();

        printf("\n[Success] Maintenance %s marked COMPLETED! Vehicle %s is now AVAILABLE.\n",
               maintenanceLogs[mIdx].maintenanceId, maintenanceLogs[mIdx].vehicleId);
        return;
    }

    /* Choice 3: View Maintenance History */
    printf("\nAll Maintenance Records (%d total):\n", maintenanceCount);
    printf("--------------------------------------------------------------------------------------------------------\n");
    printf("%-9s | %-9s | %-28s | %-10s | %-10s | %-11s | %-11s\n",
           "Maint ID", "Veh ID", "Description", "Start Date", "End Date", "Cost (Rs.)", "Status");
    printf("--------------------------------------------------------------------------------------------------------\n");
    if (maintenanceCount == 0) {
        printf("  (No maintenance records found.)\n");
    }
    for (int i = 0; i < maintenanceCount; i++) {
        printf("%-9s | %-9s | %-28s | %-10s | %-10s | %11.2f | %-11s\n",
               maintenanceLogs[i].maintenanceId,
               maintenanceLogs[i].vehicleId,
               maintenanceLogs[i].description,
               maintenanceLogs[i].startDate,
               maintenanceLogs[i].endDate,
               maintenanceLogs[i].cost,
               maintenanceStatusToStr(maintenanceLogs[i].status));
    }
    printf("--------------------------------------------------------------------------------------------------------\n");
}

/* Option 9: View Statistics */
void viewStatistics(void) {
    syncAllVehicleStatuses();

    int totalAvail = 0, totalReserved = 0, totalRented = 0, totalMaint = 0;
    int typeReg[NUM_VEHICLE_TYPES] = {0};
    int typeAvail[NUM_VEHICLE_TYPES] = {0};
    int typeRes[NUM_VEHICLE_TYPES] = {0};
    int typeRented[NUM_VEHICLE_TYPES] = {0};
    int typeMaint[NUM_VEHICLE_TYPES] = {0};

    for (int i = 0; i < vehicleCount; i++) {
        int t = (int)vehicles[i].type;
        typeReg[t]++;
        switch (vehicles[i].status) {
            case VEH_STATUS_AVAILABLE:   totalAvail++;    typeAvail[t]++;  break;
            case VEH_STATUS_RESERVED:    totalReserved++; typeRes[t]++;    break;
            case VEH_STATUS_RENTED:      totalRented++;   typeRented[t]++; break;
            case VEH_STATUS_MAINTENANCE: totalMaint++;    typeMaint[t]++;  break;
        }
    }

    int activeResCount = 0, activeRentCount = 0;
    int typeActiveRentals[NUM_VEHICLE_TYPES] = {0};
    for (int i = 0; i < activeRentalCount; i++) {
        if (activeRentals[i].status == RENTAL_RESERVED) {
            activeResCount++;
        } else if (activeRentals[i].status == RENTAL_RENTED) {
            activeRentCount++;
            typeActiveRentals[activeRentals[i].vehicleType]++;
        }
    }

    int completedCount = 0, cancelledCount = 0;
    int typeCompletedCount[NUM_VEHICLE_TYPES] = {0};
    double typeRevenue[NUM_VEHICLE_TYPES] = {0.0};

    int custRegistered[NUM_CUSTOMER_TYPES] = {0};
    int custCompleted[NUM_CUSTOMER_TYPES] = {0};
    double custRevenue[NUM_CUSTOMER_TYPES] = {0.0};

    for (int i = 0; i < customerCount; i++) {
        custRegistered[customers[i].type]++;
    }

    double totalBaseCharges = 0.0;
    double totalDiscounts = 0.0;
    double totalLateFees = 0.0;
    double totalRevenue = 0.0;

    for (int i = 0; i < rentalHistoryCount; i++) {
        if (rentalHistory[i].status == RENTAL_COMPLETED) {
            completedCount++;
            totalBaseCharges += rentalHistory[i].baseCharge;
            totalDiscounts   += rentalHistory[i].discountAmount;
            totalLateFees    += rentalHistory[i].lateCharge;
            totalRevenue     += rentalHistory[i].finalAmount;

            typeCompletedCount[rentalHistory[i].vehicleType]++;
            typeRevenue[rentalHistory[i].vehicleType] += rentalHistory[i].finalAmount;

            custCompleted[rentalHistory[i].customerType]++;
            custRevenue[rentalHistory[i].customerType] += rentalHistory[i].finalAmount;
        } else if (rentalHistory[i].status == RENTAL_CANCELLED) {
            cancelledCount++;
        }
    }

    double totalMaintCost = 0.0;
    int activeMaintCount = 0;
    for (int i = 0; i < maintenanceCount; i++) {
        totalMaintCost += maintenanceLogs[i].cost;
        if (maintenanceLogs[i].status == MAINT_IN_PROGRESS) activeMaintCount++;
    }

    printf("\n=================================================================================================\n");
    printf("                           VEHICLE RENTAL SYSTEM - STATISTICS REPORT                             \n");
    printf("=================================================================================================\n");
    printf("  FLEET STATUS SUMMARY (Registered: %d / %d max capacity)\n", vehicleCount, MAX_VEHICLES);
    printf("  ---------------------------------------------------------------------------------------------\n");
    printf("  Available Vehicles         : %d\n", totalAvail);
    printf("  Reserved Vehicles          : %d\n", totalReserved);
    printf("  Rented Vehicles            : %d\n", totalRented);
    printf("  Vehicles Under Maintenance : %d\n", totalMaint);

    printf("\n  VEHICLE-TYPE-WISE RENTAL & REVENUE STATISTICS\n");
    printf("  ---------------------------------------------------------------------------------------------\n");
    printf("  %-10s | %-7s | %-5s | %-5s | %-6s | %-5s | %-6s | %-9s | %-14s\n",
           "Type", "Reg/Cap", "Avail", "Resvd", "Rented", "Maint", "Active", "Completed", "Revenue (Rs.)");
    printf("  ---------------------------------------------------------------------------------------------\n");
    for (int t = 0; t < NUM_VEHICLE_TYPES; t++) {
        char regCap[16];
        snprintf(regCap, sizeof(regCap), "%d/%d", typeReg[t], getVehicleTypeCapacity((VehicleType)t));
        printf("  %-10s | %-7s | %5d | %5d | %6d | %5d | %6d | %9d | Rs. %10.2f\n",
               vehicleTypeToStr((VehicleType)t),
               regCap,
               typeAvail[t], typeRes[t], typeRented[t], typeMaint[t],
               typeActiveRentals[t], typeCompletedCount[t], typeRevenue[t]);
    }
    printf("  ---------------------------------------------------------------------------------------------\n");

    printf("\n  CUSTOMER-TYPE-WISE STATISTICS (Total Customers: %d)\n", customerCount);
    printf("  ---------------------------------------------------------------------------------------------\n");
    printf("  %-12s | %-8s | %-10s | %-18s | %-16s\n",
           "Customer Tier", "Discount", "Registered", "Completed Rentals", "Revenue (Rs.)");
    printf("  ---------------------------------------------------------------------------------------------\n");
    for (int c = 0; c < NUM_CUSTOMER_TYPES; c++) {
        printf("  %-12s | %6.0f%%  | %10d | %18d | Rs. %12.2f\n",
               customerTypeToStr((CustomerType)c),
               getCustomerDiscountRate((CustomerType)c),
               custRegistered[c], custCompleted[c], custRevenue[c]);
    }
    printf("  ---------------------------------------------------------------------------------------------\n");

    printf("\n  OPERATIONAL & FINANCIAL SUMMARY\n");
    printf("  ---------------------------------------------------------------------------------------------\n");
    printf("  Active Reservations        : %d\n", activeResCount);
    printf("  Active Rentals (Out)       : %d\n", activeRentCount);
    printf("  Completed Rentals          : %d\n", completedCount);
    printf("  Cancelled Reservations     : %d\n", cancelledCount);
    printf("  Maintenance Jobs (Active)  : %d (%d in progress)\n", maintenanceCount, activeMaintCount);
    printf("  ---------------------------------------------------------------------------------------------\n");
    printf("  Total Base Charges         : Rs. %12.2f\n", totalBaseCharges);
    printf("  Total Discounts Granted    : Rs. %12.2f\n", totalDiscounts);
    printf("  Total Late Return Fees     : Rs. %12.2f\n", totalLateFees);
    printf("  TOTAL RENTAL REVENUE       : Rs. %12.2f\n", totalRevenue);
    printf("  Total Maintenance Cost     : Rs. %12.2f\n", totalMaintCost);
    printf("=================================================================================================\n");
}

/* ============================================================================
 * 12. MAIN MENU & ENTRY POINT
 * ============================================================================ */

void mainMenu(void) {
    int choice = 0;
    int eof = 0;

    while (1) {
        printf("\nVEHICLE RENTAL SYSTEM\n");
        printf("=====================\n\n");
        printf("1. Register Vehicle\n");
        printf("2. Register Customer\n");
        printf("3. Check Availability\n");
        printf("4. Reserve Vehicle\n");
        printf("5. Cancel Reservation\n");
        printf("6. Rent Vehicle\n");
        printf("7. Return Vehicle\n");
        printf("8. Register Maintenance\n");
        printf("9. View Statistics\n");
        printf("10. Exit\n\n");

        choice = readIntInRange("Enter your choice (1-10): ", 1, 10, &eof);
        if (eof) {
            printf("\n[Info] End of input detected. Saving data and exiting...\n");
            saveData();
            break;
        }

        switch (choice) {
            case 1: registerVehicle();      break;
            case 2: registerCustomer();     break;
            case 3: checkAvailability();    break;
            case 4: reserveVehicle();       break;
            case 5: cancelReservation();    break;
            case 6: rentVehicle();          break;
            case 7: returnVehicle();        break;
            case 8: registerMaintenance();  break;
            case 9: viewStatistics();       break;
            case 10:
                saveData();
                printf("\n[Success] All records saved safely:\n");
                printf("  - %s (%d vehicles)\n", FILE_VEHICLES, vehicleCount);
                printf("  - %s (%d customers)\n", FILE_CUSTOMERS, customerCount);
                printf("  - %s (%d active bookings)\n", FILE_RENTALS, activeRentalCount);
                printf("  - %s (%d maintenance logs)\n", FILE_MAINTENANCE, maintenanceCount);
                printf("  - %s (%d historical records preserved)\n", FILE_RENTAL_HISTORY, rentalHistoryCount);
                printf("Thank you for using the Vehicle Rental Management System. Goodbye!\n");
                return;
        }
    }
}

int main(void) {
    printf("============================================================\n");
    printf("       VEHICLE RENTAL MANAGEMENT SYSTEM (Paper 05)          \n");
    printf("============================================================\n");

    loadData();
    printf("[Startup] Data restored: %d vehicle(s), %d customer(s), "
           "%d active rental(s), %d historical record(s), %d maintenance record(s).\n",
           vehicleCount, customerCount, activeRentalCount,
           rentalHistoryCount, maintenanceCount);

    mainMenu();
    return 0;
}
