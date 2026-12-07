/*
 * ============================================================================
 * Paper 08 - Parking Lot and Vehicle Wash Management System
 * C Programming Final Practical Examination
 * ============================================================================
 * Features:
 *   - 5 Vehicle Types with Parking Capacities & Hourly Rates (Total: 170 slots):
 *       Motorcycle    (50 slots, Rs. 20 first hr, Rs.  30 additional hr)
 *       Three-wheeler (30 slots, Rs. 30 first hr, Rs.  40 additional hr)
 *       Car           (60 slots, Rs. 40 first hr, Rs.  50 additional hr)
 *       Van           (20 slots, Rs. 50 first hr, Rs.  60 additional hr)
 *       Bus           (10 slots, Rs. 80 first hr, Rs. 100 additional hr)
 *   - 5 Customer Categories with Priority Order & Discounts:
 *       Disabled   (Priority 1, 60% discount)
 *       VIP        (Priority 2, 50% discount)
 *       Staff      (Priority 3, 30% discount)
 *       Registered (Priority 4, 10% discount)
 *       Guest      (Priority 5,  0% discount)
 *     Priority Order: Disabled > VIP > Staff > Registered > Guest
 *   - 4 Vehicle Washing Services & Pricing (3 Concurrent Wash Bays, 08:00-18:00):
 *       Basic Wash        (Rs.   500)
 *       Full Wash         (Rs. 1,000)
 *       Premium Wash      (Rs. 1,500)
 *       Interior Cleaning (Rs. 2,000)
 *   - Business Rules:
 *       * No duplicate active vehicle numbers in the parking lot
 *       * No vehicle can occupy more than one parking slot
 *       * Parking capacity per vehicle type can never be exceeded
 *       * Priority-based front-bay parking & washing bay allocation
 *       * Every washing appointment must have an available non-overlapping bay
 *       * Completed parking & washing services are permanently recorded
 *   - Full Text File Persistence:
 *       parking.txt          (current parked vehicles, atomic .tmp rewrite)
 *       parking_history.txt  (append-only completed parking records, "a" mode)
 *       washing.txt          (active/cancelled wash appointments, atomic .tmp)
 *       washing_history.txt  (append-only completed wash records, "a" mode)
 *       payments.txt         (append-only unified payment log, "a" mode)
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
#define NUM_CUSTOMER_CATEGORIES 5
#define NUM_WASH_SERVICES 4

/* Parking capacities per vehicle type (Total = 170 slots) */
#define CAP_MOTORCYCLE 50
#define CAP_THREE_WHEELER 30
#define CAP_CAR 60
#define CAP_VAN 20
#define CAP_BUS 10
#define MAX_PARKING_SLOTS (CAP_MOTORCYCLE + CAP_THREE_WHEELER + CAP_CAR + CAP_VAN + CAP_BUS)

/* Priority front bays per vehicle type (reserved first for Disabled/VIP/Staff) */
#define PRIO_BAYS_MOTORCYCLE 10
#define PRIO_BAYS_THREE_WHEELER 6
#define PRIO_BAYS_CAR 12
#define PRIO_BAYS_VAN 4
#define PRIO_BAYS_BUS 2

/* Parking First Hour Fees (Rs.) */
#define FIRST_HR_MOTORCYCLE 20.0
#define FIRST_HR_THREE_WHEELER 30.0
#define FIRST_HR_CAR 40.0
#define FIRST_HR_VAN 50.0
#define FIRST_HR_BUS 80.0

/* Parking Additional Hourly Charges (Rs.) */
#define ADD_HR_MOTORCYCLE 30.0
#define ADD_HR_THREE_WHEELER 40.0
#define ADD_HR_CAR 50.0
#define ADD_HR_VAN 60.0
#define ADD_HR_BUS 100.0

/* Customer Category Discounts (%) */
#define DISCOUNT_DISABLED 60.0
#define DISCOUNT_VIP 50.0
#define DISCOUNT_STAFF 30.0
#define DISCOUNT_REGISTERED 10.0
#define DISCOUNT_GUEST 0.0

/* Washing Service Prices (Rs.) */
#define PRICE_BASIC_WASH 500.0
#define PRICE_FULL_WASH 1000.0
#define PRICE_PREMIUM_WASH 1500.0
#define PRICE_INTERIOR_CLEANING 2000.0

/* Washing Bay & Operating Hours Configuration */
#define NUM_WASH_BAYS 3
#define WASH_OPEN_MINUTES (8 * 60)   /* 08:00 */
#define WASH_CLOSE_MINUTES (18 * 60) /* 18:00 (last appointment start) */
#define WASH_SLOT_DURATION_MINUTES 60

/* Record Array Capacities */
#define MAX_PARKING_HISTORY 5000
#define MAX_WASH_APPOINTMENTS 2000
#define MAX_WASH_HISTORY 5000
#define MAX_PAYMENTS 10000

/* Persistence File Names (Paper 08 Part D) */
#define FILE_PARKING "parking.txt"
#define FILE_PARKING_HISTORY "parking_history.txt"
#define FILE_WASHING "washing.txt"
#define FILE_WASHING_HISTORY "washing_history.txt"
#define FILE_PAYMENTS "payments.txt"

#define LINE_BUF_SIZE 1024

/* ============================================================================
 * 2. ENUMERATIONS & STRUCTURES
 * ============================================================================ */

typedef enum {
    VEH_MOTORCYCLE = 0,
    VEH_THREE_WHEELER = 1,
    VEH_CAR = 2,
    VEH_VAN = 3,
    VEH_BUS = 4
} VehicleType;

typedef enum {
    CUST_DISABLED = 0,   /* Priority 0 (Highest), 60% discount */
    CUST_VIP = 1,        /* Priority 1,           50% discount */
    CUST_STAFF = 2,      /* Priority 2,           30% discount */
    CUST_REGISTERED = 3, /* Priority 3,           10% discount */
    CUST_GUEST = 4       /* Priority 4 (Lowest),   0% discount */
} CustomerCategory;

typedef enum {
    WASH_BASIC = 0,
    WASH_FULL = 1,
    WASH_PREMIUM = 2,
    WASH_INTERIOR = 3
} WashServiceType;

typedef enum {
    WASH_STATUS_SCHEDULED = 0,
    WASH_STATUS_CANCELLED = 1
} WashStatus;

typedef enum {
    SERVICE_PARKING = 0,
    SERVICE_WASHING = 1
} ServiceCategory;

typedef struct {
    char ticketId[20];
    char vehicleNumber[25];
    VehicleType vehicleType;
    char slotCode[8];
    int slotNumber;
    char ownerName[60];
    char phone[25];
    CustomerCategory customerCategory;
    char entryDate[12]; /* YYYY-MM-DD */
    char entryTime[8];  /* HH:MM */
} ActiveParking;

typedef struct {
    char ticketId[20];
    char vehicleNumber[25];
    VehicleType vehicleType;
    char slotCode[8];
    char ownerName[60];
    char phone[25];
    CustomerCategory customerCategory;
    char entryDate[12];
    char entryTime[8];
    char exitDate[12];
    char exitTime[8];
    int durationMinutes;
    int billableHours;
    double baseCharge;
    double discountRate;
    double discountAmount;
    double finalAmount;
    char paymentId[20];
} ParkingHistory;

typedef struct {
    char appointmentId[20];
    char vehicleNumber[25];
    VehicleType vehicleType;
    char ownerName[60];
    char phone[25];
    CustomerCategory customerCategory;
    WashServiceType washType;
    char date[12];    /* YYYY-MM-DD */
    char timeSlot[8]; /* HH:MM */
    int bayNumber;    /* 1..NUM_WASH_BAYS */
    double servicePrice;
    WashStatus status;
    char notes[120];
} WashAppointment;

typedef struct {
    char appointmentId[20];
    char vehicleNumber[25];
    VehicleType vehicleType;
    char ownerName[60];
    char phone[25];
    CustomerCategory customerCategory;
    WashServiceType washType;
    char appointmentDate[12];
    char timeSlot[8];
    int bayNumber;
    char completionDate[12];
    char completionTime[8];
    double basePrice;
    double discountRate;
    double discountAmount;
    double finalAmount;
    char paymentId[20];
} WashHistory;

typedef struct {
    char paymentId[20];
    ServiceCategory serviceCategory;
    char referenceId[20];
    char vehicleNumber[25];
    VehicleType vehicleType;
    char ownerName[60];
    CustomerCategory customerCategory;
    char serviceDetail[64];
    char paymentDate[12];
    char paymentTime[8];
    double baseAmount;
    double discountRate;
    double discountAmount;
    double finalAmount;
} Payment;

/* ============================================================================
 * 3. GLOBAL STATE ARRAYS
 * ============================================================================ */

static ActiveParking activeParkings[MAX_PARKING_SLOTS];
static int activeParkingCount = 0;

static ParkingHistory parkingHistories[MAX_PARKING_HISTORY];
static int parkingHistoryCount = 0;

static WashAppointment washAppointments[MAX_WASH_APPOINTMENTS];
static int washAppointmentCount = 0;

static WashHistory washHistories[MAX_WASH_HISTORY];
static int washHistoryCount = 0;

static Payment payments[MAX_PAYMENTS];
static int paymentCount = 0;

static int nextParkingSeq = 1;
static int nextWashSeq = 1;
static int nextPaymentSeq = 1;

/* ============================================================================
 * 4. FUNCTION DECLARATIONS
 * ============================================================================ */

/* Conversion & Configuration Helpers */
const char *vehicleTypeToStr(VehicleType vt);
int strToVehicleType(const char *str, VehicleType *out);
char getVehicleSlotPrefix(VehicleType vt);
int getVehicleCapacity(VehicleType vt);
int getVehiclePriorityBayCount(VehicleType vt);
double getVehicleFirstHourFee(VehicleType vt);
double getVehicleAdditionalHourFee(VehicleType vt);
void formatSlotCode(VehicleType vt, int slotNumber, char *out, size_t size);

const char *customerCategoryToStr(CustomerCategory cat);
int strToCustomerCategory(const char *str, CustomerCategory *out);
double getCustomerDiscountRate(CustomerCategory cat);
int getCustomerPriorityRank(CustomerCategory cat);

const char *washServiceToStr(WashServiceType wt);
int strToWashService(const char *str, WashServiceType *out);
double getWashServicePrice(WashServiceType wt);

const char *washStatusToStr(WashStatus st);
int strToWashStatus(const char *str, WashStatus *out);

const char *serviceCategoryToStr(ServiceCategory sc);
int strToServiceCategory(const char *str, ServiceCategory *out);

/* String, Date & Time Utilities */
int equalsIgnoreCase(const char *a, const char *b);
int containsIgnoreCase(const char *haystack, const char *needle);
void trimString(char *str);
void toUpperCaseStr(char *str);
int splitPipeFields(char *line, char *fields[], int maxFields);
int isLeapYear(int year);
int daysInMonth(int year, int month);
int parseDate(const char *str, int *y, int *m, int *d);
long dateToSerialDay(const char *dateStr);
int parseTimeSlot(const char *str, int *hh, int *mm);
int timeSlotToMinutes(const char *timeSlot);
void minutesToTimeSlot(int totalMinutes, char *out, size_t size);
long minutesBetweenDateTimes(const char *startDate, const char *startTime,
                             const char *endDate, const char *endTime);
void getCurrentDateStr(char *buf, size_t size);
void getCurrentTimeStr(char *buf, size_t size);

/* Safe Console Input Utilities */
int readLine(char *buf, size_t size);
int readIntInRange(const char *prompt, int minVal, int maxVal);
void readValidatedString(const char *prompt, char *out, size_t size, int allowSpaces, int allowEmpty);
void readValidatedVehicleNumber(const char *prompt, char *out, size_t size);
void readValidatedPhone(const char *prompt, char *out, size_t size);
void readValidDate(const char *prompt, char *dateOut, size_t size, int allowDefault, const char *defaultDate);
void readValidTime(const char *prompt, char *timeOut, size_t size, int allowDefault, const char *defaultTime);
int readYesNo(const char *prompt);

/* Lookup & Business Rule Helpers */
int findActiveParkingByVehicle(const char *vehicleNumber);
int findActiveParkingByTicket(const char *ticketId);
int findActiveParkingBySlot(VehicleType vt, int slotNumber);
int countActiveParkingByType(VehicleType vt);
int allocateParkingSlot(VehicleType vt, CustomerCategory cat);
double calculateParkingBaseCharge(VehicleType vt, int durationMinutes, int *outBillableHours);

int findWashAppointmentById(const char *appointmentId);
int washTimesOverlap(int startMinA, int startMinB);
int findVehicleWashConflict(const char *vehicleNumber, const char *date, int startMin, int ignoreIdx);
int findAvailableWashBay(const char *date, int startMin, int ignoreIdx);
int findLowestPriorityPreemptableWash(const char *date, int startMin, int requesterPriority);
int findNextWashSlotForShift(const char *vehicleNumber, const char *date, int afterMin,
                             int ignoreIdx, int *outStartMin, int *outBay);
void displayWashSlotAvailability(const char *date);

/* File Loading & Saving Functions */
int extractNumericSuffix(const char *id, const char *prefix);
void loadActiveParkings(void);
void loadParkingHistory(void);
void loadWashAppointments(void);
void loadWashHistory(void);
void loadPayments(void);
void loadAllData(void);

int saveActiveParkings(void);
int appendParkingHistory(const ParkingHistory *rec);
int saveWashAppointments(void);
int appendWashHistory(const WashHistory *rec);
int appendPaymentRecord(const Payment *pay);
void saveAllStateData(void);

/* Display & Receipt Helpers */
void printParkingRatesTable(void);
void printCustomerCategoriesTable(void);
void printWashServicesTable(void);
void printParkingBillReceipt(const ParkingHistory *rec);
void printWashBillReceipt(const WashHistory *rec);
void displayParkingZoneGrid(VehicleType vt);
void listCurrentlyParkedVehicles(void);
void searchVehicleRecords(void);

/* Core Menu Operations (1-10) */
void enterVehicle(void);
void exitVehicle(void);
void checkParkingAvailability(void);
void viewParkingLayoutMenu(void);
void registerWashingAppointment(void);
void cancelWashingAppointment(void);
void completeWashingService(void);
void viewPaymentHistory(void);
void viewStatistics(void);
void displayMainMenu(void);

/* ============================================================================
 * 5. CONVERSION & CONFIGURATION HELPERS
 * ============================================================================ */

const char *vehicleTypeToStr(VehicleType vt) {
    switch (vt) {
        case VEH_MOTORCYCLE:    return "Motorcycle";
        case VEH_THREE_WHEELER: return "Three-wheeler";
        case VEH_CAR:           return "Car";
        case VEH_VAN:           return "Van";
        case VEH_BUS:           return "Bus";
        default:                return "Unknown";
    }
}

int strToVehicleType(const char *str, VehicleType *out) {
    if (equalsIgnoreCase(str, "Motorcycle")) {
        *out = VEH_MOTORCYCLE;
        return 1;
    }
    if (equalsIgnoreCase(str, "Three-wheeler") || equalsIgnoreCase(str, "ThreeWheeler")) {
        *out = VEH_THREE_WHEELER;
        return 1;
    }
    if (equalsIgnoreCase(str, "Car")) {
        *out = VEH_CAR;
        return 1;
    }
    if (equalsIgnoreCase(str, "Van")) {
        *out = VEH_VAN;
        return 1;
    }
    if (equalsIgnoreCase(str, "Bus")) {
        *out = VEH_BUS;
        return 1;
    }
    return 0;
}

char getVehicleSlotPrefix(VehicleType vt) {
    switch (vt) {
        case VEH_MOTORCYCLE:    return 'M';
        case VEH_THREE_WHEELER: return 'T';
        case VEH_CAR:           return 'C';
        case VEH_VAN:           return 'V';
        case VEH_BUS:           return 'B';
        default:                return 'X';
    }
}

int getVehicleCapacity(VehicleType vt) {
    switch (vt) {
        case VEH_MOTORCYCLE:    return CAP_MOTORCYCLE;
        case VEH_THREE_WHEELER: return CAP_THREE_WHEELER;
        case VEH_CAR:           return CAP_CAR;
        case VEH_VAN:           return CAP_VAN;
        case VEH_BUS:           return CAP_BUS;
        default:                return 0;
    }
}

int getVehiclePriorityBayCount(VehicleType vt) {
    switch (vt) {
        case VEH_MOTORCYCLE:    return PRIO_BAYS_MOTORCYCLE;
        case VEH_THREE_WHEELER: return PRIO_BAYS_THREE_WHEELER;
        case VEH_CAR:           return PRIO_BAYS_CAR;
        case VEH_VAN:           return PRIO_BAYS_VAN;
        case VEH_BUS:           return PRIO_BAYS_BUS;
        default:                return 0;
    }
}

double getVehicleFirstHourFee(VehicleType vt) {
    switch (vt) {
        case VEH_MOTORCYCLE:    return FIRST_HR_MOTORCYCLE;
        case VEH_THREE_WHEELER: return FIRST_HR_THREE_WHEELER;
        case VEH_CAR:           return FIRST_HR_CAR;
        case VEH_VAN:           return FIRST_HR_VAN;
        case VEH_BUS:           return FIRST_HR_BUS;
        default:                return 0.0;
    }
}

double getVehicleAdditionalHourFee(VehicleType vt) {
    switch (vt) {
        case VEH_MOTORCYCLE:    return ADD_HR_MOTORCYCLE;
        case VEH_THREE_WHEELER: return ADD_HR_THREE_WHEELER;
        case VEH_CAR:           return ADD_HR_CAR;
        case VEH_VAN:           return ADD_HR_VAN;
        case VEH_BUS:           return ADD_HR_BUS;
        default:                return 0.0;
    }
}

void formatSlotCode(VehicleType vt, int slotNumber, char *out, size_t size) {
    snprintf(out, size, "%c%02d", getVehicleSlotPrefix(vt), slotNumber);
}

const char *customerCategoryToStr(CustomerCategory cat) {
    switch (cat) {
        case CUST_DISABLED:   return "Disabled";
        case CUST_VIP:        return "VIP";
        case CUST_STAFF:      return "Staff";
        case CUST_REGISTERED: return "Registered";
        case CUST_GUEST:      return "Guest";
        default:              return "Unknown";
    }
}

int strToCustomerCategory(const char *str, CustomerCategory *out) {
    if (equalsIgnoreCase(str, "Disabled")) {
        *out = CUST_DISABLED;
        return 1;
    }
    if (equalsIgnoreCase(str, "VIP")) {
        *out = CUST_VIP;
        return 1;
    }
    if (equalsIgnoreCase(str, "Staff")) {
        *out = CUST_STAFF;
        return 1;
    }
    if (equalsIgnoreCase(str, "Registered")) {
        *out = CUST_REGISTERED;
        return 1;
    }
    if (equalsIgnoreCase(str, "Guest")) {
        *out = CUST_GUEST;
        return 1;
    }
    return 0;
}

double getCustomerDiscountRate(CustomerCategory cat) {
    switch (cat) {
        case CUST_DISABLED:   return DISCOUNT_DISABLED;
        case CUST_VIP:        return DISCOUNT_VIP;
        case CUST_STAFF:      return DISCOUNT_STAFF;
        case CUST_REGISTERED: return DISCOUNT_REGISTERED;
        case CUST_GUEST:      return DISCOUNT_GUEST;
        default:              return 0.0;
    }
}

int getCustomerPriorityRank(CustomerCategory cat) {
    /* Lower integer = Higher priority: Disabled(0) > VIP(1) > Staff(2) > Registered(3) > Guest(4) */
    return (int)cat;
}

const char *washServiceToStr(WashServiceType wt) {
    switch (wt) {
        case WASH_BASIC:    return "Basic Wash";
        case WASH_FULL:     return "Full Wash";
        case WASH_PREMIUM:  return "Premium Wash";
        case WASH_INTERIOR: return "Interior Cleaning";
        default:            return "Unknown";
    }
}

int strToWashService(const char *str, WashServiceType *out) {
    if (equalsIgnoreCase(str, "Basic Wash")) {
        *out = WASH_BASIC;
        return 1;
    }
    if (equalsIgnoreCase(str, "Full Wash")) {
        *out = WASH_FULL;
        return 1;
    }
    if (equalsIgnoreCase(str, "Premium Wash")) {
        *out = WASH_PREMIUM;
        return 1;
    }
    if (equalsIgnoreCase(str, "Interior Cleaning")) {
        *out = WASH_INTERIOR;
        return 1;
    }
    return 0;
}

double getWashServicePrice(WashServiceType wt) {
    switch (wt) {
        case WASH_BASIC:    return PRICE_BASIC_WASH;
        case WASH_FULL:     return PRICE_FULL_WASH;
        case WASH_PREMIUM:  return PRICE_PREMIUM_WASH;
        case WASH_INTERIOR: return PRICE_INTERIOR_CLEANING;
        default:            return 0.0;
    }
}

const char *washStatusToStr(WashStatus st) {
    switch (st) {
        case WASH_STATUS_SCHEDULED: return "SCHEDULED";
        case WASH_STATUS_CANCELLED: return "CANCELLED";
        default:                    return "UNKNOWN";
    }
}

int strToWashStatus(const char *str, WashStatus *out) {
    if (equalsIgnoreCase(str, "SCHEDULED")) {
        *out = WASH_STATUS_SCHEDULED;
        return 1;
    }
    if (equalsIgnoreCase(str, "CANCELLED")) {
        *out = WASH_STATUS_CANCELLED;
        return 1;
    }
    return 0;
}

const char *serviceCategoryToStr(ServiceCategory sc) {
    switch (sc) {
        case SERVICE_PARKING: return "PARKING";
        case SERVICE_WASHING: return "WASHING";
        default:              return "UNKNOWN";
    }
}

int strToServiceCategory(const char *str, ServiceCategory *out) {
    if (equalsIgnoreCase(str, "PARKING")) {
        *out = SERVICE_PARKING;
        return 1;
    }
    if (equalsIgnoreCase(str, "WASHING")) {
        *out = SERVICE_WASHING;
        return 1;
    }
    return 0;
}

/* ============================================================================
 * 6. STRING, DATE & TIME UTILITIES
 * ============================================================================ */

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
    if (!haystack || !needle) return 0;
    if (*needle == '\0') return 1;
    size_t needleLen = strlen(needle);
    for (const char *p = haystack; *p != '\0'; p++) {
        size_t i = 0;
        while (i < needleLen && p[i] != '\0' &&
               tolower((unsigned char)p[i]) == tolower((unsigned char)needle[i])) {
            i++;
        }
        if (i == needleLen) return 1;
    }
    return 0;
}

void trimString(char *str) {
    if (!str) return;
    size_t len = strlen(str);
    while (len > 0 && isspace((unsigned char)str[len - 1])) {
        str[--len] = '\0';
    }
    size_t start = 0;
    while (str[start] != '\0' && isspace((unsigned char)str[start])) {
        start++;
    }
    if (start > 0) {
        memmove(str, str + start, len - start + 1);
    }
}

void toUpperCaseStr(char *str) {
    if (!str) return;
    for (; *str != '\0'; str++) {
        *str = (char)toupper((unsigned char)*str);
    }
}

int splitPipeFields(char *line, char *fields[], int maxFields) {
    int count = 0;
    char *p = line;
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
    if (!str || strlen(str) != 10) return 0;
    if (str[4] != '-' || str[7] != '-') return 0;
    for (int i = 0; i < 10; i++) {
        if (i == 4 || i == 7) continue;
        if (!isdigit((unsigned char)str[i])) return 0;
    }
    int year = 0, month = 0, day = 0;
    char extra = '\0';
    if (sscanf(str, "%4d-%2d-%2d%c", &year, &month, &day, &extra) != 3) {
        return 0;
    }
    if (year < 2000 || year > 2100) return 0;
    if (month < 1 || month > 12) return 0;
    if (day < 1 || day > daysInMonth(year, month)) return 0;
    if (y) *y = year;
    if (m) *m = month;
    if (d) *d = day;
    return 1;
}

long dateToSerialDay(const char *dateStr) {
    int y = 0, m = 0, d = 0;
    if (!parseDate(dateStr, &y, &m, &d)) return -1;
    /* Civil date to serial day (Howard Hinnant algorithm, exact Gregorian calendar) */
    y -= (m <= 2);
    long era = (y >= 0 ? y : y - 399) / 400;
    unsigned yoe = (unsigned)(y - era * 400);
    unsigned doy = (153u * (unsigned)(m + (m > 2 ? -3 : 9)) + 2u) / 5u + (unsigned)d - 1u;
    unsigned doe = yoe * 365u + yoe / 4u - yoe / 100u + doy;
    return era * 146097L + (long)doe;
}

int parseTimeSlot(const char *str, int *hh, int *mm) {
    if (!str || strlen(str) != 5 || str[2] != ':') return 0;
    if (!isdigit((unsigned char)str[0]) || !isdigit((unsigned char)str[1]) ||
        !isdigit((unsigned char)str[3]) || !isdigit((unsigned char)str[4])) {
        return 0;
    }
    int h = (str[0] - '0') * 10 + (str[1] - '0');
    int m = (str[3] - '0') * 10 + (str[4] - '0');
    if (h < 0 || h > 23 || m < 0 || m > 59) return 0;
    if (hh) *hh = h;
    if (mm) *mm = m;
    return 1;
}

int timeSlotToMinutes(const char *timeSlot) {
    int hh = 0, mm = 0;
    if (!parseTimeSlot(timeSlot, &hh, &mm)) return -1;
    return hh * 60 + mm;
}

void minutesToTimeSlot(int totalMinutes, char *out, size_t size) {
    int hh = (totalMinutes / 60) % 24;
    int mm = totalMinutes % 60;
    snprintf(out, size, "%02d:%02d", hh, mm);
}

long minutesBetweenDateTimes(const char *startDate, const char *startTime,
                             const char *endDate, const char *endTime) {
    long d1 = dateToSerialDay(startDate);
    long d2 = dateToSerialDay(endDate);
    int m1 = timeSlotToMinutes(startTime);
    int m2 = timeSlotToMinutes(endTime);
    if (d1 < 0 || d2 < 0 || m1 < 0 || m2 < 0) return -1;
    return (d2 - d1) * 1440L + (long)(m2 - m1);
}

void getCurrentDateStr(char *buf, size_t size) {
    time_t now = time(NULL);
    struct tm *t = localtime(&now);
    if (t) {
        snprintf(buf, size, "%04d-%02d-%02d",
                 t->tm_year + 1900, t->tm_mon + 1, t->tm_mday);
    } else {
        snprintf(buf, size, "2026-12-07");
    }
}

void getCurrentTimeStr(char *buf, size_t size) {
    time_t now = time(NULL);
    struct tm *t = localtime(&now);
    if (t) {
        snprintf(buf, size, "%02d:%02d", t->tm_hour, t->tm_min);
    } else {
        snprintf(buf, size, "09:00");
    }
}

/* ============================================================================
 * 7. SAFE CONSOLE INPUT UTILITIES
 * ============================================================================ */

int readLine(char *buf, size_t size) {
    if (!fgets(buf, (int)size, stdin)) {
        buf[0] = '\0';
        return 0;
    }
    size_t len = strlen(buf);
    if (len > 0 && buf[len - 1] == '\n') {
        buf[len - 1] = '\0';
    } else {
        int ch;
        while ((ch = getchar()) != '\n' && ch != EOF) {
            /* Discard overflow characters cleanly */
        }
    }
    trimString(buf);
    return 1;
}

int readIntInRange(const char *prompt, int minVal, int maxVal) {
    char buf[128];
    while (1) {
        printf("%s", prompt);
        if (!readLine(buf, sizeof(buf))) {
            return -1; /* Clean EOF exit */
        }
        if (buf[0] == '\0') {
            printf("[Error] Input cannot be empty. Enter a number between %d and %d.\n",
                   minVal, maxVal);
            continue;
        }
        char *endPtr = NULL;
        long val = strtol(buf, &endPtr, 10);
        if (*endPtr != '\0' || val < minVal || val > maxVal) {
            printf("[Error] Invalid input. Please enter an integer between %d and %d.\n",
                   minVal, maxVal);
            continue;
        }
        return (int)val;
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
        if (buf[0] == '\0') {
            if (allowEmpty) {
                out[0] = '\0';
                return;
            }
            printf("[Error] This field cannot be empty.\n");
            continue;
        }
        if (strchr(buf, '|') != NULL) {
            printf("[Error] The '|' character is reserved for file storage and cannot be used.\n");
            continue;
        }
        if (!allowSpaces && strchr(buf, ' ') != NULL) {
            printf("[Error] Spaces are not allowed in this field.\n");
            continue;
        }
        if (strlen(buf) >= size) {
            printf("[Error] Input is too long (maximum %zu characters).\n", size - 1);
            continue;
        }
        strcpy(out, buf);
        return;
    }
}

void readValidatedVehicleNumber(const char *prompt, char *out, size_t size) {
    char buf[128];
    while (1) {
        printf("%s", prompt);
        if (!readLine(buf, sizeof(buf))) {
            out[0] = '\0';
            return;
        }
        if (buf[0] == '\0') {
            printf("[Error] Vehicle number cannot be empty (e.g., CAB-1234 or WP-KX-4521).\n");
            continue;
        }
        if (strlen(buf) < 3 || strlen(buf) >= size) {
            printf("[Error] Vehicle number must be between 3 and %zu characters.\n", size - 1);
            continue;
        }
        int valid = 1;
        int alnumCount = 0;
        for (size_t i = 0; buf[i] != '\0'; i++) {
            unsigned char c = (unsigned char)buf[i];
            if (isalnum(c)) {
                alnumCount++;
            } else if (c != '-' && c != ' ') {
                valid = 0;
                break;
            }
        }
        if (!valid || alnumCount < 3) {
            printf("[Error] Use only letters, digits, spaces, or hyphens (e.g., CAB-1234).\n");
            continue;
        }
        toUpperCaseStr(buf);
        strcpy(out, buf);
        return;
    }
}

void readValidatedPhone(const char *prompt, char *out, size_t size) {
    char buf[128];
    while (1) {
        printf("%s", prompt);
        if (!readLine(buf, sizeof(buf))) {
            out[0] = '\0';
            return;
        }
        if (buf[0] == '\0') {
            printf("[Error] Phone number cannot be empty.\n");
            continue;
        }
        if (strlen(buf) >= size) {
            printf("[Error] Phone number is too long (max %zu characters).\n", size - 1);
            continue;
        }
        int digits = 0;
        int valid = 1;
        for (size_t i = 0; buf[i] != '\0'; i++) {
            unsigned char c = (unsigned char)buf[i];
            if (isdigit(c)) {
                digits++;
            } else if (c != '+' && c != '-' && c != ' ') {
                valid = 0;
                break;
            }
        }
        if (!valid || digits < 7 || digits > 15) {
            printf("[Error] Enter a valid phone number (7-15 digits, e.g., 077-1234567).\n");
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
            if (allowDefault && defaultDate) {
                snprintf(dateOut, size, "%s", defaultDate);
            } else {
                dateOut[0] = '\0';
            }
            return;
        }
        if (buf[0] == '\0' && allowDefault && defaultDate) {
            snprintf(dateOut, size, "%s", defaultDate);
            return;
        }
        if (!parseDate(buf, NULL, NULL, NULL)) {
            printf("[Error] Invalid date. Use strict YYYY-MM-DD format (e.g., 2026-12-07).\n");
            continue;
        }
        snprintf(dateOut, size, "%s", buf);
        return;
    }
}

void readValidTime(const char *prompt, char *timeOut, size_t size,
                   int allowDefault, const char *defaultTime) {
    char buf[64];
    while (1) {
        printf("%s", prompt);
        if (!readLine(buf, sizeof(buf))) {
            if (allowDefault && defaultTime) {
                snprintf(timeOut, size, "%s", defaultTime);
            } else {
                timeOut[0] = '\0';
            }
            return;
        }
        if (buf[0] == '\0' && allowDefault && defaultTime) {
            snprintf(timeOut, size, "%s", defaultTime);
            return;
        }
        if (!parseTimeSlot(buf, NULL, NULL)) {
            printf("[Error] Invalid time. Use 24-hour HH:MM format (00:00 to 23:59).\n");
            continue;
        }
        snprintf(timeOut, size, "%s", buf);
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

int findActiveParkingByVehicle(const char *vehicleNumber) {
    for (int i = 0; i < activeParkingCount; i++) {
        if (equalsIgnoreCase(activeParkings[i].vehicleNumber, vehicleNumber)) {
            return i;
        }
    }
    return -1;
}

int findActiveParkingByTicket(const char *ticketId) {
    for (int i = 0; i < activeParkingCount; i++) {
        if (equalsIgnoreCase(activeParkings[i].ticketId, ticketId)) {
            return i;
        }
    }
    return -1;
}

int findActiveParkingBySlot(VehicleType vt, int slotNumber) {
    for (int i = 0; i < activeParkingCount; i++) {
        if (activeParkings[i].vehicleType == vt &&
            activeParkings[i].slotNumber == slotNumber) {
            return i;
        }
    }
    return -1;
}

int countActiveParkingByType(VehicleType vt) {
    int count = 0;
    for (int i = 0; i < activeParkingCount; i++) {
        if (activeParkings[i].vehicleType == vt) {
            count++;
        }
    }
    return count;
}

/*
 * Priority-Aware Slot Allocation:
 *   - Disabled, VIP, and Staff (Priority 0..2) receive the closest available
 *     slot to the entrance starting from Slot 1 (Priority Front Bays first).
 *   - Registered and Guest (Priority 3..4) are placed in General Bays first
 *     (after the Priority Front Bays), falling back to front bays only when
 *     all general bays are occupied so total vehicle capacity is fully usable.
 */
int allocateParkingSlot(VehicleType vt, CustomerCategory cat) {
    int cap = getVehicleCapacity(vt);
    int prioBays = getVehiclePriorityBayCount(vt);
    if (countActiveParkingByType(vt) >= cap) {
        return -1;
    }

    if (getCustomerPriorityRank(cat) <= getCustomerPriorityRank(CUST_STAFF)) {
        for (int s = 1; s <= cap; s++) {
            if (findActiveParkingBySlot(vt, s) == -1) {
                return s;
            }
        }
    } else {
        for (int s = prioBays + 1; s <= cap; s++) {
            if (findActiveParkingBySlot(vt, s) == -1) {
                return s;
            }
        }
        for (int s = 1; s <= prioBays; s++) {
            if (findActiveParkingBySlot(vt, s) == -1) {
                return s;
            }
        }
    }
    return -1;
}

/*
 * Time-based Parking Fee Calculation:
 *   - Minimum charge is 1 hour (even for stays <= 60 minutes).
 *   - Any partial hour beyond the first hour is rounded up to the next hour.
 *   - Base Charge = FirstHourFee + (BillableHours - 1) * AdditionalHourFee.
 */
double calculateParkingBaseCharge(VehicleType vt, int durationMinutes, int *outBillableHours) {
    int billableHours = 1;
    if (durationMinutes > 60) {
        billableHours = (durationMinutes + 59) / 60;
    }
    if (outBillableHours) {
        *outBillableHours = billableHours;
    }
    double firstHr = getVehicleFirstHourFee(vt);
    double addHr = getVehicleAdditionalHourFee(vt);
    return firstHr + (double)(billableHours - 1) * addHr;
}

int findWashAppointmentById(const char *appointmentId) {
    for (int i = 0; i < washAppointmentCount; i++) {
        if (equalsIgnoreCase(washAppointments[i].appointmentId, appointmentId)) {
            return i;
        }
    }
    return -1;
}

int washTimesOverlap(int startMinA, int startMinB) {
    int diff = startMinA - startMinB;
    if (diff < 0) diff = -diff;
    return diff < WASH_SLOT_DURATION_MINUTES;
}

int findVehicleWashConflict(const char *vehicleNumber, const char *date,
                            int startMin, int ignoreIdx) {
    for (int i = 0; i < washAppointmentCount; i++) {
        if (i == ignoreIdx) continue;
        if (washAppointments[i].status != WASH_STATUS_SCHEDULED) continue;
        if (!equalsIgnoreCase(washAppointments[i].vehicleNumber, vehicleNumber)) continue;
        if (strcmp(washAppointments[i].date, date) != 0) continue;
        int existingMin = timeSlotToMinutes(washAppointments[i].timeSlot);
        if (washTimesOverlap(existingMin, startMin)) {
            return i;
        }
    }
    return -1;
}

int findAvailableWashBay(const char *date, int startMin, int ignoreIdx) {
    for (int bay = 1; bay <= NUM_WASH_BAYS; bay++) {
        int bayFree = 1;
        for (int i = 0; i < washAppointmentCount; i++) {
            if (i == ignoreIdx) continue;
            if (washAppointments[i].status != WASH_STATUS_SCHEDULED) continue;
            if (washAppointments[i].bayNumber != bay) continue;
            if (strcmp(washAppointments[i].date, date) != 0) continue;
            int existingMin = timeSlotToMinutes(washAppointments[i].timeSlot);
            if (washTimesOverlap(existingMin, startMin)) {
                bayFree = 0;
                break;
            }
        }
        if (bayFree) {
            return bay;
        }
    }
    return -1;
}

int findLowestPriorityPreemptableWash(const char *date, int startMin, int requesterPriority) {
    int candidateIdx = -1;
    int worstRank = -1;
    for (int i = 0; i < washAppointmentCount; i++) {
        if (washAppointments[i].status != WASH_STATUS_SCHEDULED) continue;
        if (strcmp(washAppointments[i].date, date) != 0) continue;
        int existingMin = timeSlotToMinutes(washAppointments[i].timeSlot);
        if (!washTimesOverlap(existingMin, startMin)) continue;

        int rank = getCustomerPriorityRank(washAppointments[i].customerCategory);
        if (rank > requesterPriority) {
            if (candidateIdx == -1 || rank > worstRank) {
                candidateIdx = i;
                worstRank = rank;
            }
        }
    }
    return candidateIdx;
}

int findNextWashSlotForShift(const char *vehicleNumber, const char *date, int afterMin,
                             int ignoreIdx, int *outStartMin, int *outBay) {
    for (int m = afterMin + WASH_SLOT_DURATION_MINUTES;
         m <= WASH_CLOSE_MINUTES;
         m += WASH_SLOT_DURATION_MINUTES) {
        if (findVehicleWashConflict(vehicleNumber, date, m, ignoreIdx) != -1) {
            continue;
        }
        int bay = findAvailableWashBay(date, m, ignoreIdx);
        if (bay != -1) {
            *outStartMin = m;
            *outBay = bay;
            return 1;
        }
    }
    return 0;
}

void displayWashSlotAvailability(const char *date) {
    printf("\nWashing Service Slot Availability for %s (3 Concurrent Bays, 60 min/slot):\n", date);
    printf("------------------------------------------------------------------------\n");
    printf("%-8s | %-12s | %-12s | %-12s | %-14s\n",
           "Time", "Bay 1", "Bay 2", "Bay 3", "Free Bays");
    printf("------------------------------------------------------------------------\n");

    for (int m = WASH_OPEN_MINUTES; m <= WASH_CLOSE_MINUTES; m += WASH_SLOT_DURATION_MINUTES) {
        char slotStr[8];
        minutesToTimeSlot(m, slotStr, sizeof(slotStr));

        char bayLabel[NUM_WASH_BAYS][16];
        int freeCount = 0;

        for (int b = 1; b <= NUM_WASH_BAYS; b++) {
            strcpy(bayLabel[b - 1], "[AVAILABLE]");
            int occupied = 0;
            for (int i = 0; i < washAppointmentCount; i++) {
                if (washAppointments[i].status != WASH_STATUS_SCHEDULED) continue;
                if (washAppointments[i].bayNumber != b) continue;
                if (strcmp(washAppointments[i].date, date) != 0) continue;
                int existingMin = timeSlotToMinutes(washAppointments[i].timeSlot);
                if (washTimesOverlap(existingMin, m)) {
                    snprintf(bayLabel[b - 1], sizeof(bayLabel[b - 1]), "%s",
                             washAppointments[i].appointmentId);
                    occupied = 1;
                    break;
                }
            }
            if (!occupied) freeCount++;
        }

        printf("%-8s | %-12s | %-12s | %-12s | %d / %d Free\n",
               slotStr, bayLabel[0], bayLabel[1], bayLabel[2], freeCount, NUM_WASH_BAYS);
    }
    printf("------------------------------------------------------------------------\n");
}

/* ============================================================================
 * 9. FILE LOADING & SAVING FUNCTIONS
 * ============================================================================ */

int extractNumericSuffix(const char *id, const char *prefix) {
    size_t prefLen = strlen(prefix);
    if (strlen(id) <= prefLen) return 0;
    for (size_t i = 0; i < prefLen; i++) {
        if (toupper((unsigned char)id[i]) != toupper((unsigned char)prefix[i])) {
            return 0;
        }
    }
    return atoi(id + prefLen);
}

void loadActiveParkings(void) {
    FILE *fp = fopen(FILE_PARKING, "r");
    if (!fp) return;

    char line[LINE_BUF_SIZE];
    while (fgets(line, sizeof(line), fp)) {
        trimString(line);
        if (line[0] == '\0' || line[0] == '#') continue;
        if (activeParkingCount >= MAX_PARKING_SLOTS) break;

        char *fields[12];
        int n = splitPipeFields(line, fields, 12);
        if (n < 10) continue;

        ActiveParking p;
        memset(&p, 0, sizeof(p));
        VehicleType vt;
        CustomerCategory cat;

        if (!strToVehicleType(fields[2], &vt)) continue;
        if (!strToCustomerCategory(fields[7], &cat)) continue;
        int slotNum = atoi(fields[4]);
        if (slotNum < 1 || slotNum > getVehicleCapacity(vt)) continue;

        /* Enforce business rules on restore: no duplicate vehicle or duplicate slot */
        if (findActiveParkingByVehicle(fields[1]) != -1) continue;
        if (findActiveParkingBySlot(vt, slotNum) != -1) continue;

        snprintf(p.ticketId, sizeof(p.ticketId), "%s", fields[0]);
        snprintf(p.vehicleNumber, sizeof(p.vehicleNumber), "%s", fields[1]);
        toUpperCaseStr(p.vehicleNumber);
        p.vehicleType = vt;
        snprintf(p.slotCode, sizeof(p.slotCode), "%s", fields[3]);
        p.slotNumber = slotNum;
        snprintf(p.ownerName, sizeof(p.ownerName), "%s", fields[5]);
        snprintf(p.phone, sizeof(p.phone), "%s", fields[6]);
        p.customerCategory = cat;
        snprintf(p.entryDate, sizeof(p.entryDate), "%s", fields[8]);
        snprintf(p.entryTime, sizeof(p.entryTime), "%s", fields[9]);

        activeParkings[activeParkingCount++] = p;

        int seq = extractNumericSuffix(p.ticketId, "PK");
        if (seq >= nextParkingSeq) nextParkingSeq = seq + 1;
    }
    fclose(fp);
}

void loadParkingHistory(void) {
    FILE *fp = fopen(FILE_PARKING_HISTORY, "r");
    if (!fp) return;

    char line[LINE_BUF_SIZE];
    while (fgets(line, sizeof(line), fp)) {
        trimString(line);
        if (line[0] == '\0' || line[0] == '#') continue;
        if (parkingHistoryCount >= MAX_PARKING_HISTORY) break;

        char *fields[20];
        int n = splitPipeFields(line, fields, 20);
        if (n < 18) continue;

        ParkingHistory h;
        memset(&h, 0, sizeof(h));
        VehicleType vt;
        CustomerCategory cat;

        if (!strToVehicleType(fields[2], &vt)) continue;
        if (!strToCustomerCategory(fields[6], &cat)) continue;

        snprintf(h.ticketId, sizeof(h.ticketId), "%s", fields[0]);
        snprintf(h.vehicleNumber, sizeof(h.vehicleNumber), "%s", fields[1]);
        toUpperCaseStr(h.vehicleNumber);
        h.vehicleType = vt;
        snprintf(h.slotCode, sizeof(h.slotCode), "%s", fields[3]);
        snprintf(h.ownerName, sizeof(h.ownerName), "%s", fields[4]);
        snprintf(h.phone, sizeof(h.phone), "%s", fields[5]);
        h.customerCategory = cat;
        snprintf(h.entryDate, sizeof(h.entryDate), "%s", fields[7]);
        snprintf(h.entryTime, sizeof(h.entryTime), "%s", fields[8]);
        snprintf(h.exitDate, sizeof(h.exitDate), "%s", fields[9]);
        snprintf(h.exitTime, sizeof(h.exitTime), "%s", fields[10]);
        h.durationMinutes = atoi(fields[11]);
        h.billableHours = atoi(fields[12]);
        h.baseCharge = atof(fields[13]);
        h.discountRate = atof(fields[14]);
        h.discountAmount = atof(fields[15]);
        h.finalAmount = atof(fields[16]);
        snprintf(h.paymentId, sizeof(h.paymentId), "%s", fields[17]);

        parkingHistories[parkingHistoryCount++] = h;

        int seq = extractNumericSuffix(h.ticketId, "PK");
        if (seq >= nextParkingSeq) nextParkingSeq = seq + 1;
        int pseq = extractNumericSuffix(h.paymentId, "PAY");
        if (pseq >= nextPaymentSeq) nextPaymentSeq = pseq + 1;
    }
    fclose(fp);
}

void loadWashAppointments(void) {
    FILE *fp = fopen(FILE_WASHING, "r");
    if (!fp) return;

    char line[LINE_BUF_SIZE];
    while (fgets(line, sizeof(line), fp)) {
        trimString(line);
        if (line[0] == '\0' || line[0] == '#') continue;
        if (washAppointmentCount >= MAX_WASH_APPOINTMENTS) break;

        char *fields[16];
        int n = splitPipeFields(line, fields, 16);
        if (n < 12) continue;

        WashAppointment w;
        memset(&w, 0, sizeof(w));
        VehicleType vt;
        CustomerCategory cat;
        WashServiceType wt;
        WashStatus st;

        if (!strToVehicleType(fields[2], &vt)) continue;
        if (!strToCustomerCategory(fields[5], &cat)) continue;
        if (!strToWashService(fields[6], &wt)) continue;
        if (!strToWashStatus(fields[11], &st)) continue;

        snprintf(w.appointmentId, sizeof(w.appointmentId), "%s", fields[0]);
        snprintf(w.vehicleNumber, sizeof(w.vehicleNumber), "%s", fields[1]);
        toUpperCaseStr(w.vehicleNumber);
        w.vehicleType = vt;
        snprintf(w.ownerName, sizeof(w.ownerName), "%s", fields[3]);
        snprintf(w.phone, sizeof(w.phone), "%s", fields[4]);
        w.customerCategory = cat;
        w.washType = wt;
        snprintf(w.date, sizeof(w.date), "%s", fields[7]);
        snprintf(w.timeSlot, sizeof(w.timeSlot), "%s", fields[8]);
        w.bayNumber = atoi(fields[9]);
        w.servicePrice = atof(fields[10]);
        w.status = st;
        if (n >= 13) {
            snprintf(w.notes, sizeof(w.notes), "%s", fields[12]);
        }

        washAppointments[washAppointmentCount++] = w;

        int seq = extractNumericSuffix(w.appointmentId, "WA");
        if (seq >= nextWashSeq) nextWashSeq = seq + 1;
    }
    fclose(fp);
}

void loadWashHistory(void) {
    FILE *fp = fopen(FILE_WASHING_HISTORY, "r");
    if (!fp) return;

    char line[LINE_BUF_SIZE];
    while (fgets(line, sizeof(line), fp)) {
        trimString(line);
        if (line[0] == '\0' || line[0] == '#') continue;
        if (washHistoryCount >= MAX_WASH_HISTORY) break;

        char *fields[20];
        int n = splitPipeFields(line, fields, 20);
        if (n < 17) continue;

        WashHistory h;
        memset(&h, 0, sizeof(h));
        VehicleType vt;
        CustomerCategory cat;
        WashServiceType wt;

        if (!strToVehicleType(fields[2], &vt)) continue;
        if (!strToCustomerCategory(fields[5], &cat)) continue;
        if (!strToWashService(fields[6], &wt)) continue;

        snprintf(h.appointmentId, sizeof(h.appointmentId), "%s", fields[0]);
        snprintf(h.vehicleNumber, sizeof(h.vehicleNumber), "%s", fields[1]);
        toUpperCaseStr(h.vehicleNumber);
        h.vehicleType = vt;
        snprintf(h.ownerName, sizeof(h.ownerName), "%s", fields[3]);
        snprintf(h.phone, sizeof(h.phone), "%s", fields[4]);
        h.customerCategory = cat;
        h.washType = wt;
        snprintf(h.appointmentDate, sizeof(h.appointmentDate), "%s", fields[7]);
        snprintf(h.timeSlot, sizeof(h.timeSlot), "%s", fields[8]);
        h.bayNumber = atoi(fields[9]);
        snprintf(h.completionDate, sizeof(h.completionDate), "%s", fields[10]);
        snprintf(h.completionTime, sizeof(h.completionTime), "%s", fields[11]);
        h.basePrice = atof(fields[12]);
        h.discountRate = atof(fields[13]);
        h.discountAmount = atof(fields[14]);
        h.finalAmount = atof(fields[15]);
        snprintf(h.paymentId, sizeof(h.paymentId), "%s", fields[16]);

        washHistories[washHistoryCount++] = h;

        int seq = extractNumericSuffix(h.appointmentId, "WA");
        if (seq >= nextWashSeq) nextWashSeq = seq + 1;
        int pseq = extractNumericSuffix(h.paymentId, "PAY");
        if (pseq >= nextPaymentSeq) nextPaymentSeq = pseq + 1;
    }
    fclose(fp);
}

void loadPayments(void) {
    FILE *fp = fopen(FILE_PAYMENTS, "r");
    if (!fp) return;

    char line[LINE_BUF_SIZE];
    while (fgets(line, sizeof(line), fp)) {
        trimString(line);
        if (line[0] == '\0' || line[0] == '#') continue;
        if (paymentCount >= MAX_PAYMENTS) break;

        char *fields[16];
        int n = splitPipeFields(line, fields, 16);
        if (n < 14) continue;

        Payment pay;
        memset(&pay, 0, sizeof(pay));
        ServiceCategory sc;
        VehicleType vt;
        CustomerCategory cat;

        if (!strToServiceCategory(fields[1], &sc)) continue;
        if (!strToVehicleType(fields[4], &vt)) continue;
        if (!strToCustomerCategory(fields[6], &cat)) continue;

        snprintf(pay.paymentId, sizeof(pay.paymentId), "%s", fields[0]);
        pay.serviceCategory = sc;
        snprintf(pay.referenceId, sizeof(pay.referenceId), "%s", fields[2]);
        snprintf(pay.vehicleNumber, sizeof(pay.vehicleNumber), "%s", fields[3]);
        toUpperCaseStr(pay.vehicleNumber);
        pay.vehicleType = vt;
        snprintf(pay.ownerName, sizeof(pay.ownerName), "%s", fields[5]);
        pay.customerCategory = cat;
        snprintf(pay.serviceDetail, sizeof(pay.serviceDetail), "%s", fields[7]);
        snprintf(pay.paymentDate, sizeof(pay.paymentDate), "%s", fields[8]);
        snprintf(pay.paymentTime, sizeof(pay.paymentTime), "%s", fields[9]);
        pay.baseAmount = atof(fields[10]);
        pay.discountRate = atof(fields[11]);
        pay.discountAmount = atof(fields[12]);
        pay.finalAmount = atof(fields[13]);

        payments[paymentCount++] = pay;

        int seq = extractNumericSuffix(pay.paymentId, "PAY");
        if (seq >= nextPaymentSeq) nextPaymentSeq = seq + 1;
    }
    fclose(fp);
}

void loadAllData(void) {
    loadActiveParkings();
    loadParkingHistory();
    loadWashAppointments();
    loadWashHistory();
    loadPayments();
}

static int fileNeedsHeader(const char *filename) {
    FILE *fp = fopen(filename, "r");
    if (!fp) return 1;
    int ch = fgetc(fp);
    fclose(fp);
    return (ch == EOF);
}

int saveActiveParkings(void) {
    const char *tmpFile = "parking.tmp";
    FILE *fp = fopen(tmpFile, "w");
    if (!fp) {
        printf("[Error] Could not open '%s' for saving parking state.\n", tmpFile);
        return 0;
    }

    fprintf(fp, "# TicketID|VehicleNumber|VehicleType|SlotCode|SlotNumber|OwnerName|Phone|CustomerCategory|EntryDate|EntryTime\n");
    for (int i = 0; i < activeParkingCount; i++) {
        const ActiveParking *p = &activeParkings[i];
        fprintf(fp, "%s|%s|%s|%s|%d|%s|%s|%s|%s|%s\n",
                p->ticketId, p->vehicleNumber, vehicleTypeToStr(p->vehicleType),
                p->slotCode, p->slotNumber, p->ownerName, p->phone,
                customerCategoryToStr(p->customerCategory),
                p->entryDate, p->entryTime);
    }

    if (ferror(fp)) {
        fclose(fp);
        remove(tmpFile);
        printf("[Error] Write error while saving '%s'.\n", FILE_PARKING);
        return 0;
    }
    fclose(fp);
    remove(FILE_PARKING);
    if (rename(tmpFile, FILE_PARKING) != 0) {
        printf("[Error] Could not finalize '%s'.\n", FILE_PARKING);
        return 0;
    }
    return 1;
}

int appendParkingHistory(const ParkingHistory *rec) {
    int needsHeader = fileNeedsHeader(FILE_PARKING_HISTORY);
    FILE *fp = fopen(FILE_PARKING_HISTORY, "a");
    if (!fp) {
        printf("[Error] Could not open '%s' for appending.\n", FILE_PARKING_HISTORY);
        return 0;
    }
    if (needsHeader) {
        fprintf(fp, "# TicketID|VehicleNumber|VehicleType|SlotCode|OwnerName|Phone|CustomerCategory|EntryDate|EntryTime|ExitDate|ExitTime|DurationMin|BillableHours|BaseCharge|DiscountRate|DiscountAmount|FinalAmount|PaymentID\n");
    }
    fprintf(fp, "%s|%s|%s|%s|%s|%s|%s|%s|%s|%s|%s|%d|%d|%.2f|%.2f|%.2f|%.2f|%s\n",
            rec->ticketId, rec->vehicleNumber, vehicleTypeToStr(rec->vehicleType),
            rec->slotCode, rec->ownerName, rec->phone,
            customerCategoryToStr(rec->customerCategory),
            rec->entryDate, rec->entryTime, rec->exitDate, rec->exitTime,
            rec->durationMinutes, rec->billableHours, rec->baseCharge,
            rec->discountRate, rec->discountAmount, rec->finalAmount,
            rec->paymentId);
    fclose(fp);
    return 1;
}

int saveWashAppointments(void) {
    const char *tmpFile = "washing.tmp";
    FILE *fp = fopen(tmpFile, "w");
    if (!fp) {
        printf("[Error] Could not open '%s' for saving washing appointments.\n", tmpFile);
        return 0;
    }

    fprintf(fp, "# AppointmentID|VehicleNumber|VehicleType|OwnerName|Phone|CustomerCategory|WashService|Date|TimeSlot|BayNumber|ServicePrice|Status|Notes\n");
    for (int i = 0; i < washAppointmentCount; i++) {
        const WashAppointment *w = &washAppointments[i];
        fprintf(fp, "%s|%s|%s|%s|%s|%s|%s|%s|%s|%d|%.2f|%s|%s\n",
                w->appointmentId, w->vehicleNumber, vehicleTypeToStr(w->vehicleType),
                w->ownerName, w->phone, customerCategoryToStr(w->customerCategory),
                washServiceToStr(w->washType), w->date, w->timeSlot, w->bayNumber,
                w->servicePrice, washStatusToStr(w->status), w->notes);
    }

    if (ferror(fp)) {
        fclose(fp);
        remove(tmpFile);
        printf("[Error] Write error while saving '%s'.\n", FILE_WASHING);
        return 0;
    }
    fclose(fp);
    remove(FILE_WASHING);
    if (rename(tmpFile, FILE_WASHING) != 0) {
        printf("[Error] Could not finalize '%s'.\n", FILE_WASHING);
        return 0;
    }
    return 1;
}

int appendWashHistory(const WashHistory *rec) {
    int needsHeader = fileNeedsHeader(FILE_WASHING_HISTORY);
    FILE *fp = fopen(FILE_WASHING_HISTORY, "a");
    if (!fp) {
        printf("[Error] Could not open '%s' for appending.\n", FILE_WASHING_HISTORY);
        return 0;
    }
    if (needsHeader) {
        fprintf(fp, "# AppointmentID|VehicleNumber|VehicleType|OwnerName|Phone|CustomerCategory|WashService|ApptDate|TimeSlot|BayNumber|CompletionDate|CompletionTime|BasePrice|DiscountRate|DiscountAmount|FinalAmount|PaymentID\n");
    }
    fprintf(fp, "%s|%s|%s|%s|%s|%s|%s|%s|%s|%d|%s|%s|%.2f|%.2f|%.2f|%.2f|%s\n",
            rec->appointmentId, rec->vehicleNumber, vehicleTypeToStr(rec->vehicleType),
            rec->ownerName, rec->phone, customerCategoryToStr(rec->customerCategory),
            washServiceToStr(rec->washType), rec->appointmentDate, rec->timeSlot,
            rec->bayNumber, rec->completionDate, rec->completionTime,
            rec->basePrice, rec->discountRate, rec->discountAmount,
            rec->finalAmount, rec->paymentId);
    fclose(fp);
    return 1;
}

int appendPaymentRecord(const Payment *pay) {
    int needsHeader = fileNeedsHeader(FILE_PAYMENTS);
    FILE *fp = fopen(FILE_PAYMENTS, "a");
    if (!fp) {
        printf("[Error] Could not open '%s' for appending.\n", FILE_PAYMENTS);
        return 0;
    }
    if (needsHeader) {
        fprintf(fp, "# PaymentID|ServiceCategory|ReferenceID|VehicleNumber|VehicleType|OwnerName|CustomerCategory|ServiceDetail|PaymentDate|PaymentTime|BaseAmount|DiscountRate|DiscountAmount|FinalAmount\n");
    }
    fprintf(fp, "%s|%s|%s|%s|%s|%s|%s|%s|%s|%s|%.2f|%.2f|%.2f|%.2f\n",
            pay->paymentId, serviceCategoryToStr(pay->serviceCategory),
            pay->referenceId, pay->vehicleNumber, vehicleTypeToStr(pay->vehicleType),
            pay->ownerName, customerCategoryToStr(pay->customerCategory),
            pay->serviceDetail, pay->paymentDate, pay->paymentTime,
            pay->baseAmount, pay->discountRate, pay->discountAmount, pay->finalAmount);
    fclose(fp);
    return 1;
}

void saveAllStateData(void) {
    saveActiveParkings();
    saveWashAppointments();
    /*
     * parking_history.txt, washing_history.txt, and payments.txt are strictly
     * append-only ("a" mode) and are NEVER overwritten on exit.
     */
}

/* ============================================================================
 * 10. DISPLAY & RECEIPT HELPERS
 * ============================================================================ */

void printParkingRatesTable(void) {
    printf("\nParking Capacities & Hourly Rates:\n");
    printf("------------------------------------------------------------------------\n");
    printf("%-4s | %-15s | %-8s | %-16s | %-18s\n",
           "No.", "Vehicle Type", "Capacity", "First Hour (Rs.)", "Additional Hr (Rs.)");
    printf("------------------------------------------------------------------------\n");
    for (int i = 0; i < NUM_VEHICLE_TYPES; i++) {
        VehicleType vt = (VehicleType)i;
        printf("%-4d | %-15s | %-8d | %16.2f | %18.2f\n",
               i + 1, vehicleTypeToStr(vt), getVehicleCapacity(vt),
               getVehicleFirstHourFee(vt), getVehicleAdditionalHourFee(vt));
    }
    printf("------------------------------------------------------------------------\n");
}

void printCustomerCategoriesTable(void) {
    printf("\nCustomer Categories (Priority Order: Disabled > VIP > Staff > Registered > Guest):\n");
    printf("--------------------------------------------------------------\n");
    printf("%-4s | %-14s | %-12s | %-14s\n",
           "No.", "Category", "Priority", "Discount");
    printf("--------------------------------------------------------------\n");
    for (int i = 0; i < NUM_CUSTOMER_CATEGORIES; i++) {
        CustomerCategory cat = (CustomerCategory)i;
        printf("%-4d | %-14s | Priority %-3d | %6.0f%%\n",
               i + 1, customerCategoryToStr(cat),
               getCustomerPriorityRank(cat) + 1, getCustomerDiscountRate(cat));
    }
    printf("--------------------------------------------------------------\n");
}

void printWashServicesTable(void) {
    printf("\nVehicle Washing Services & Pricing:\n");
    printf("------------------------------------------------\n");
    printf("%-4s | %-20s | %-14s\n", "No.", "Service Type", "Price (Rs.)");
    printf("------------------------------------------------\n");
    for (int i = 0; i < NUM_WASH_SERVICES; i++) {
        WashServiceType wt = (WashServiceType)i;
        printf("%-4d | %-20s | %14.2f\n",
               i + 1, washServiceToStr(wt), getWashServicePrice(wt));
    }
    printf("------------------------------------------------\n");
}

void printParkingBillReceipt(const ParkingHistory *rec) {
    int hrs = rec->durationMinutes / 60;
    int mins = rec->durationMinutes % 60;
    double firstHr = getVehicleFirstHourFee(rec->vehicleType);
    double addHr = getVehicleAdditionalHourFee(rec->vehicleType);
    int extraHrs = rec->billableHours > 1 ? rec->billableHours - 1 : 0;

    printf("\n============================================================\n");
    printf("              VEHICLE SERVICE CENTRE - PARKING BILL         \n");
    printf("============================================================\n");
    printf("  Payment ID       : %s\n", rec->paymentId);
    printf("  Parking Ticket   : %s\n", rec->ticketId);
    printf("  Vehicle Number   : %s (%s)\n", rec->vehicleNumber, vehicleTypeToStr(rec->vehicleType));
    printf("  Parking Slot     : %s\n", rec->slotCode);
    printf("  Owner Name       : %s (%s)\n", rec->ownerName, rec->phone);
    printf("  Customer Tier    : %s (%.0f%% Discount)\n",
           customerCategoryToStr(rec->customerCategory), rec->discountRate);
    printf("------------------------------------------------------------\n");
    printf("  Entry Date/Time  : %s %s\n", rec->entryDate, rec->entryTime);
    printf("  Exit Date/Time   : %s %s\n", rec->exitDate, rec->exitTime);
    printf("  Actual Duration  : %d hr %d min (%d total mins)\n", hrs, mins, rec->durationMinutes);
    printf("  Billable Hours   : %d hour(s)\n", rec->billableHours);
    printf("------------------------------------------------------------\n");
    printf("  First Hour Fee   : Rs. %10.2f\n", firstHr);
    printf("  Additional (%2d h): Rs. %10.2f (Rs. %.2f/hr)\n",
           extraHrs, (double)extraHrs * addHr, addHr);
    printf("  Base Parking Fee : Rs. %10.2f\n", rec->baseCharge);
    printf("  Discount (%4.0f%%) : Rs. -%9.2f\n", rec->discountRate, rec->discountAmount);
    printf("------------------------------------------------------------\n");
    printf("  FINAL PAYABLE    : Rs. %10.2f\n", rec->finalAmount);
    printf("============================================================\n");
}

void printWashBillReceipt(const WashHistory *rec) {
    printf("\n============================================================\n");
    printf("             VEHICLE SERVICE CENTRE - WASHING BILL          \n");
    printf("============================================================\n");
    printf("  Payment ID       : %s\n", rec->paymentId);
    printf("  Appointment ID   : %s\n", rec->appointmentId);
    printf("  Vehicle Number   : %s (%s)\n", rec->vehicleNumber, vehicleTypeToStr(rec->vehicleType));
    printf("  Owner Name       : %s (%s)\n", rec->ownerName, rec->phone);
    printf("  Customer Tier    : %s (%.0f%% Discount)\n",
           customerCategoryToStr(rec->customerCategory), rec->discountRate);
    printf("------------------------------------------------------------\n");
    printf("  Washing Service  : %s\n", washServiceToStr(rec->washType));
    printf("  Scheduled Slot   : %s %s (Wash Bay %d)\n",
           rec->appointmentDate, rec->timeSlot, rec->bayNumber);
    printf("  Completed At     : %s %s\n", rec->completionDate, rec->completionTime);
    printf("------------------------------------------------------------\n");
    printf("  Service Charge   : Rs. %10.2f\n", rec->basePrice);
    printf("  Discount (%4.0f%%) : Rs. -%9.2f\n", rec->discountRate, rec->discountAmount);
    printf("------------------------------------------------------------\n");
    printf("  FINAL PAYABLE    : Rs. %10.2f\n", rec->finalAmount);
    printf("============================================================\n");
}

void displayParkingZoneGrid(VehicleType vt) {
    int cap = getVehicleCapacity(vt);
    int prioBays = getVehiclePriorityBayCount(vt);
    int used = countActiveParkingByType(vt);
    int cols = (cap <= 10) ? 5 : 10;

    printf("\n--- %s Zone (%d/%d Occupied | Priority Front Bays: %c01-%c%02d) ---\n",
           vehicleTypeToStr(vt), used, cap,
           getVehicleSlotPrefix(vt), getVehicleSlotPrefix(vt), prioBays);

    for (int s = 1; s <= cap; s++) {
        char code[8];
        formatSlotCode(vt, s, code, sizeof(code));
        int idx = findActiveParkingBySlot(vt, s);
        if (idx != -1) {
            char tierChar = customerCategoryToStr(activeParkings[idx].customerCategory)[0];
            printf("[%s:%c*] ", code, tierChar);
        } else if (s <= prioBays) {
            printf("[%s:P ] ", code);
        } else {
            printf("[%s:--] ", code);
        }
        if (s % cols == 0 || s == cap) {
            printf("\n");
        }
    }
}

void listCurrentlyParkedVehicles(void) {
    printf("\n=====================================================================================================\n");
    printf("                       CURRENTLY PARKED VEHICLES (SORTED BY CUSTOMER PRIORITY)                       \n");
    printf("=====================================================================================================\n");

    if (activeParkingCount == 0) {
        printf("No vehicles are currently parked in the lot.\n");
        return;
    }

    printf("%-8s | %-6s | %-13s | %-13s | %-11s | %-18s | %-16s\n",
           "Ticket", "Slot", "Vehicle No.", "Type", "Category", "Owner", "Entry Time");
    printf("-----------------------------------------------------------------------------------------------------\n");

    for (int prio = 0; prio < NUM_CUSTOMER_CATEGORIES; prio++) {
        for (int i = 0; i < activeParkingCount; i++) {
            const ActiveParking *p = &activeParkings[i];
            if (getCustomerPriorityRank(p->customerCategory) == prio) {
                printf("%-8s | %-6s | %-13s | %-13s | %-11s | %-18.18s | %s %s\n",
                       p->ticketId, p->slotCode, p->vehicleNumber,
                       vehicleTypeToStr(p->vehicleType),
                       customerCategoryToStr(p->customerCategory),
                       p->ownerName, p->entryDate, p->entryTime);
            }
        }
    }
    printf("-----------------------------------------------------------------------------------------------------\n");
    printf("Total Currently Parked: %d / %d\n", activeParkingCount, MAX_PARKING_SLOTS);
}

void searchVehicleRecords(void) {
    printf("\n============================================================\n");
    printf("                        SEARCH VEHICLE                      \n");
    printf("============================================================\n");

    char query[40];
    readValidatedString("Enter Vehicle Number, Ticket ID, or Slot Code: ",
                        query, sizeof(query), 1, 0);

    int foundAny = 0;

    printf("\n--- Active Parking Records ---\n");
    int activeHits = 0;
    for (int i = 0; i < activeParkingCount; i++) {
        const ActiveParking *p = &activeParkings[i];
        if (containsIgnoreCase(p->vehicleNumber, query) ||
            equalsIgnoreCase(p->ticketId, query) ||
            equalsIgnoreCase(p->slotCode, query)) {
            printf("  [PARKED] Ticket: %s | Slot: %s | Vehicle: %s (%s) | Owner: %s (%s) | In: %s %s\n",
                   p->ticketId, p->slotCode, p->vehicleNumber,
                   vehicleTypeToStr(p->vehicleType), p->ownerName,
                   customerCategoryToStr(p->customerCategory),
                   p->entryDate, p->entryTime);
            activeHits++;
            foundAny = 1;
        }
    }
    if (activeHits == 0) printf("  No matching currently parked vehicle.\n");

    printf("\n--- Completed Parking History ---\n");
    int parkHistHits = 0;
    for (int i = 0; i < parkingHistoryCount; i++) {
        const ParkingHistory *h = &parkingHistories[i];
        if (containsIgnoreCase(h->vehicleNumber, query) ||
            equalsIgnoreCase(h->ticketId, query) ||
            equalsIgnoreCase(h->slotCode, query)) {
            printf("  [%s] %s (%s) | Slot %s | %s %s -> %s %s (%dh) | Paid: Rs. %.2f (%s)\n",
                   h->ticketId, h->vehicleNumber, vehicleTypeToStr(h->vehicleType),
                   h->slotCode, h->entryDate, h->entryTime, h->exitDate, h->exitTime,
                   h->billableHours, h->finalAmount, h->paymentId);
            parkHistHits++;
            foundAny = 1;
        }
    }
    if (parkHistHits == 0) printf("  No matching past parking records.\n");

    printf("\n--- Washing Appointments (Scheduled / Cancelled) ---\n");
    int washApptHits = 0;
    for (int i = 0; i < washAppointmentCount; i++) {
        const WashAppointment *w = &washAppointments[i];
        if (containsIgnoreCase(w->vehicleNumber, query) ||
            equalsIgnoreCase(w->appointmentId, query)) {
            printf("  [%s] %s | %s | %s %s (Bay %d) | %s | Rs. %.2f\n",
                   w->appointmentId, washStatusToStr(w->status), w->vehicleNumber,
                   w->date, w->timeSlot, w->bayNumber,
                   washServiceToStr(w->washType), w->servicePrice);
            washApptHits++;
            foundAny = 1;
        }
    }
    if (washApptHits == 0) printf("  No matching active/cancelled washing appointments.\n");

    printf("\n--- Completed Washing Service History ---\n");
    int washHistHits = 0;
    for (int i = 0; i < washHistoryCount; i++) {
        const WashHistory *wh = &washHistories[i];
        if (containsIgnoreCase(wh->vehicleNumber, query) ||
            equalsIgnoreCase(wh->appointmentId, query)) {
            printf("  [%s] %s | %s | Done: %s %s (Bay %d) | Paid: Rs. %.2f (%s)\n",
                   wh->appointmentId, wh->vehicleNumber, washServiceToStr(wh->washType),
                   wh->completionDate, wh->completionTime, wh->bayNumber,
                   wh->finalAmount, wh->paymentId);
            washHistHits++;
            foundAny = 1;
        }
    }
    if (washHistHits == 0) printf("  No matching completed washing records.\n");

    if (!foundAny) {
        printf("\n[Info] No records found matching '%s'.\n", query);
    }
}

/* ============================================================================
 * 11. CORE MENU OPERATIONS (OPTIONS 1-10)
 * ============================================================================ */

void enterVehicle(void) {
    printf("\n============================================================\n");
    printf("                       ENTER VEHICLE                        \n");
    printf("============================================================\n");

    if (activeParkingCount >= MAX_PARKING_SLOTS) {
        printf("[Error] Parking lot is completely full (%d/%d slots occupied).\n",
               activeParkingCount, MAX_PARKING_SLOTS);
        return;
    }

    char vehicleNum[25];
    readValidatedVehicleNumber("Enter Vehicle Number (e.g., CAB-1234): ",
                               vehicleNum, sizeof(vehicleNum));

    /* Business Rule: No duplicate active vehicle numbers / single slot per vehicle */
    int existingIdx = findActiveParkingByVehicle(vehicleNum);
    if (existingIdx != -1) {
        const ActiveParking *dup = &activeParkings[existingIdx];
        printf("[Error] Vehicle '%s' is ALREADY parked in Slot %s (Ticket: %s, Entered: %s %s).\n",
               dup->vehicleNumber, dup->slotCode, dup->ticketId,
               dup->entryDate, dup->entryTime);
        printf("        A vehicle cannot have duplicate active entries or occupy multiple slots.\n");
        return;
    }

    printParkingRatesTable();
    int vtChoice = readIntInRange("Select Vehicle Type (1-5): ", 1, NUM_VEHICLE_TYPES);
    if (vtChoice == -1) return;
    VehicleType vt = (VehicleType)(vtChoice - 1);

    /* Business Rule: Parking capacity must never be exceeded */
    int used = countActiveParkingByType(vt);
    int cap = getVehicleCapacity(vt);
    if (used >= cap) {
        printf("[Error] %s parking zone is FULL (%d/%d occupied). Cannot admit vehicle.\n",
               vehicleTypeToStr(vt), used, cap);
        return;
    }

    char ownerName[60];
    char phone[25];
    readValidatedString("Enter Owner/Driver Name  : ", ownerName, sizeof(ownerName), 1, 0);
    readValidatedPhone("Enter Contact Phone      : ", phone, sizeof(phone));

    printCustomerCategoriesTable();
    int catChoice = readIntInRange("Select Customer Category (1-5): ", 1, NUM_CUSTOMER_CATEGORIES);
    if (catChoice == -1) return;
    CustomerCategory cat = (CustomerCategory)(catChoice - 1);

    int slotNum = allocateParkingSlot(vt, cat);
    if (slotNum == -1) {
        printf("[Error] No available parking slot found for %s.\n", vehicleTypeToStr(vt));
        return;
    }

    char today[12], nowTime[8];
    getCurrentDateStr(today, sizeof(today));
    getCurrentTimeStr(nowTime, sizeof(nowTime));

    char entryDate[12], entryTime[8];
    char promptBuf[96];
    snprintf(promptBuf, sizeof(promptBuf),
             "Enter Entry Date (YYYY-MM-DD, Enter for %s): ", today);
    readValidDate(promptBuf, entryDate, sizeof(entryDate), 1, today);

    snprintf(promptBuf, sizeof(promptBuf),
             "Enter Entry Time (HH:MM 24h, Enter for %s): ", nowTime);
    readValidTime(promptBuf, entryTime, sizeof(entryTime), 1, nowTime);

    ActiveParking rec;
    memset(&rec, 0, sizeof(rec));
    snprintf(rec.ticketId, sizeof(rec.ticketId), "PK%04d", nextParkingSeq++);
    snprintf(rec.vehicleNumber, sizeof(rec.vehicleNumber), "%s", vehicleNum);
    rec.vehicleType = vt;
    rec.slotNumber = slotNum;
    formatSlotCode(vt, slotNum, rec.slotCode, sizeof(rec.slotCode));
    snprintf(rec.ownerName, sizeof(rec.ownerName), "%s", ownerName);
    snprintf(rec.phone, sizeof(rec.phone), "%s", phone);
    rec.customerCategory = cat;
    snprintf(rec.entryDate, sizeof(rec.entryDate), "%s", entryDate);
    snprintf(rec.entryTime, sizeof(rec.entryTime), "%s", entryTime);

    activeParkings[activeParkingCount++] = rec;
    saveActiveParkings();

    int isPrioBay = (slotNum <= getVehiclePriorityBayCount(vt));
    printf("\n[Success] Vehicle admitted to parking lot!\n");
    printf("  Parking Ticket : %s\n", rec.ticketId);
    printf("  Allocated Slot : %s (%s)\n",
           rec.slotCode, isPrioBay ? "Priority Front Bay" : "General Bay");
    printf("  Vehicle        : %s (%s)\n", rec.vehicleNumber, vehicleTypeToStr(rec.vehicleType));
    printf("  Customer       : %s - %s (%.0f%% Discount)\n",
           rec.ownerName, customerCategoryToStr(rec.customerCategory),
           getCustomerDiscountRate(rec.customerCategory));
    printf("  Entry Time     : %s %s\n", rec.entryDate, rec.entryTime);
}

void exitVehicle(void) {
    printf("\n============================================================\n");
    printf("                        EXIT VEHICLE                        \n");
    printf("============================================================\n");

    if (activeParkingCount == 0) {
        printf("[Info] There are currently no parked vehicles in the lot.\n");
        return;
    }

    listCurrentlyParkedVehicles();

    char key[30];
    readValidatedString("\nEnter Vehicle Number or Ticket ID to exit: ",
                        key, sizeof(key), 1, 0);

    int idx = findActiveParkingByVehicle(key);
    if (idx == -1) {
        idx = findActiveParkingByTicket(key);
    }
    if (idx == -1) {
        printf("[Error] No currently parked vehicle found matching '%s'.\n", key);
        return;
    }

    ActiveParking p = activeParkings[idx];
    printf("\nSelected Vehicle: %s (%s) | Ticket: %s | Slot: %s | Entered: %s %s\n",
           p.vehicleNumber, vehicleTypeToStr(p.vehicleType),
           p.ticketId, p.slotCode, p.entryDate, p.entryTime);

    char today[12], nowTime[8];
    getCurrentDateStr(today, sizeof(today));
    getCurrentTimeStr(nowTime, sizeof(nowTime));

    char exitDate[12], exitTime[8];
    long diffMins = -1;
    while (1) {
        char promptBuf[96];
        snprintf(promptBuf, sizeof(promptBuf),
                 "Enter Exit Date (YYYY-MM-DD, Enter for %s): ", today);
        readValidDate(promptBuf, exitDate, sizeof(exitDate), 1, today);

        snprintf(promptBuf, sizeof(promptBuf),
                 "Enter Exit Time (HH:MM 24h, Enter for %s): ", nowTime);
        readValidTime(promptBuf, exitTime, sizeof(exitTime), 1, nowTime);

        diffMins = minutesBetweenDateTimes(p.entryDate, p.entryTime, exitDate, exitTime);
        if (diffMins < 0) {
            printf("[Error] Exit date/time (%s %s) cannot be earlier than entry (%s %s).\n",
                   exitDate, exitTime, p.entryDate, p.entryTime);
            continue;
        }
        break;
    }

    int billableHours = 1;
    double baseCharge = calculateParkingBaseCharge(p.vehicleType, (int)diffMins, &billableHours);
    double discRate = getCustomerDiscountRate(p.customerCategory);
    double discAmt = baseCharge * (discRate / 100.0);
    double finalAmt = baseCharge - discAmt;

    char payId[20];
    snprintf(payId, sizeof(payId), "PAY%04d", nextPaymentSeq++);

    /* Create completed parking history record */
    ParkingHistory hist;
    memset(&hist, 0, sizeof(hist));
    snprintf(hist.ticketId, sizeof(hist.ticketId), "%s", p.ticketId);
    snprintf(hist.vehicleNumber, sizeof(hist.vehicleNumber), "%s", p.vehicleNumber);
    hist.vehicleType = p.vehicleType;
    snprintf(hist.slotCode, sizeof(hist.slotCode), "%s", p.slotCode);
    snprintf(hist.ownerName, sizeof(hist.ownerName), "%s", p.ownerName);
    snprintf(hist.phone, sizeof(hist.phone), "%s", p.phone);
    hist.customerCategory = p.customerCategory;
    snprintf(hist.entryDate, sizeof(hist.entryDate), "%s", p.entryDate);
    snprintf(hist.entryTime, sizeof(hist.entryTime), "%s", p.entryTime);
    snprintf(hist.exitDate, sizeof(hist.exitDate), "%s", exitDate);
    snprintf(hist.exitTime, sizeof(hist.exitTime), "%s", exitTime);
    hist.durationMinutes = (int)diffMins;
    hist.billableHours = billableHours;
    hist.baseCharge = baseCharge;
    hist.discountRate = discRate;
    hist.discountAmount = discAmt;
    hist.finalAmount = finalAmt;
    snprintf(hist.paymentId, sizeof(hist.paymentId), "%s", payId);

    /* Create unified payment record */
    Payment pay;
    memset(&pay, 0, sizeof(pay));
    snprintf(pay.paymentId, sizeof(pay.paymentId), "%s", payId);
    pay.serviceCategory = SERVICE_PARKING;
    snprintf(pay.referenceId, sizeof(pay.referenceId), "%s", p.ticketId);
    snprintf(pay.vehicleNumber, sizeof(pay.vehicleNumber), "%s", p.vehicleNumber);
    pay.vehicleType = p.vehicleType;
    snprintf(pay.ownerName, sizeof(pay.ownerName), "%s", p.ownerName);
    pay.customerCategory = p.customerCategory;
    snprintf(pay.serviceDetail, sizeof(pay.serviceDetail),
             "Parking %s (%dh)", p.slotCode, billableHours);
    snprintf(pay.paymentDate, sizeof(pay.paymentDate), "%s", exitDate);
    snprintf(pay.paymentTime, sizeof(pay.paymentTime), "%s", exitTime);
    pay.baseAmount = baseCharge;
    pay.discountRate = discRate;
    pay.discountAmount = discAmt;
    pay.finalAmount = finalAmt;

    /* Remove vehicle from active parking array */
    for (int i = idx; i < activeParkingCount - 1; i++) {
        activeParkings[i] = activeParkings[i + 1];
    }
    activeParkingCount--;

    if (parkingHistoryCount < MAX_PARKING_HISTORY) {
        parkingHistories[parkingHistoryCount++] = hist;
    }
    if (paymentCount < MAX_PAYMENTS) {
        payments[paymentCount++] = pay;
    }

    /* Persist state & append-only logs */
    saveActiveParkings();
    appendParkingHistory(&hist);
    appendPaymentRecord(&pay);

    printParkingBillReceipt(&hist);
    printf("[Success] Vehicle '%s' exited. Slot %s is now available.\n",
           hist.vehicleNumber, hist.slotCode);
}

void checkParkingAvailability(void) {
    printf("\n======================================================================================\n");
    printf("                             PARKING AVAILABILITY STATUS                              \n");
    printf("======================================================================================\n");
    printf("%-15s | %-8s | %-9s | %-9s | %-10s | %-11s | %-10s\n",
           "Vehicle Type", "Capacity", "Allocated", "Available", "Occupancy", "1st Hr (Rs)", "Add Hr (Rs)");
    printf("--------------------------------------------------------------------------------------\n");

    int totalCap = 0, totalUsed = 0, totalAvail = 0;
    for (int i = 0; i < NUM_VEHICLE_TYPES; i++) {
        VehicleType vt = (VehicleType)i;
        int cap = getVehicleCapacity(vt);
        int used = countActiveParkingByType(vt);
        int avail = cap - used;
        double occPct = cap > 0 ? ((double)used * 100.0 / (double)cap) : 0.0;

        totalCap += cap;
        totalUsed += used;
        totalAvail += avail;

        printf("%-15s | %-8d | %-9d | %-9d | %8.1f%% | %11.2f | %10.2f\n",
               vehicleTypeToStr(vt), cap, used, avail, occPct,
               getVehicleFirstHourFee(vt), getVehicleAdditionalHourFee(vt));
    }
    printf("--------------------------------------------------------------------------------------\n");
    printf("%-15s | %-8d | %-9d | %-9d | %8.1f%% |\n",
           "TOTAL", totalCap, totalUsed, totalAvail,
           totalCap > 0 ? ((double)totalUsed * 100.0 / (double)totalCap) : 0.0);
    printf("======================================================================================\n");
}

void viewParkingLayoutMenu(void) {
    printf("\n============================================================\n");
    printf("              PARKING LAYOUT & VEHICLE LOOKUP               \n");
    printf("============================================================\n");
    printf("  1. View Visual Parking Layout (Grid)\n");
    printf("  2. Search Vehicle (Active, History & Wash Records)\n");
    printf("  3. List All Currently Parked Vehicles\n");
    printf("  0. Back to Main Menu\n");

    int sub = readIntInRange("Select Option (0-3): ", 0, 3);
    if (sub <= 0) return;

    if (sub == 1) {
        printf("\nSelect Zone to Display:\n");
        printf("  0. All Vehicle Zones\n");
        for (int i = 0; i < NUM_VEHICLE_TYPES; i++) {
            printf("  %d. %s Zone (%d slots)\n",
                   i + 1, vehicleTypeToStr((VehicleType)i), getVehicleCapacity((VehicleType)i));
        }
        int zone = readIntInRange("Enter Choice (0-5): ", 0, NUM_VEHICLE_TYPES);
        if (zone == -1) return;

        printf("\nLegend: [--] Free General  |  [P ] Free Priority Front Bay\n");
        printf("        [D*/V*/S*/R*/G*] Occupied by Disabled/VIP/Staff/Registered/Guest\n");

        if (zone == 0) {
            for (int i = 0; i < NUM_VEHICLE_TYPES; i++) {
                displayParkingZoneGrid((VehicleType)i);
            }
        } else {
            displayParkingZoneGrid((VehicleType)(zone - 1));
        }
    } else if (sub == 2) {
        searchVehicleRecords();
    } else if (sub == 3) {
        listCurrentlyParkedVehicles();
    }
}

void registerWashingAppointment(void) {
    printf("\n============================================================\n");
    printf("                REGISTER WASHING APPOINTMENT                \n");
    printf("============================================================\n");

    if (washAppointmentCount >= MAX_WASH_APPOINTMENTS) {
        printf("[Error] Maximum washing appointment storage (%d) reached.\n",
               MAX_WASH_APPOINTMENTS);
        return;
    }

    char vehicleNum[25];
    readValidatedVehicleNumber("Enter Vehicle Number (e.g., CAB-1234): ",
                               vehicleNum, sizeof(vehicleNum));

    VehicleType vt = VEH_CAR;
    CustomerCategory cat = CUST_GUEST;
    char ownerName[60];
    char phone[25];
    int useParkedDetails = 0;

    /* Subsystem Interconnection: Auto-fill from currently parked vehicle if present */
    int parkedIdx = findActiveParkingByVehicle(vehicleNum);
    if (parkedIdx != -1) {
        const ActiveParking *p = &activeParkings[parkedIdx];
        printf("\n[Info] Vehicle '%s' is currently parked at Slot %s (Ticket: %s).\n",
               p->vehicleNumber, p->slotCode, p->ticketId);
        printf("       Type: %s | Owner: %s | Phone: %s | Tier: %s\n",
               vehicleTypeToStr(p->vehicleType), p->ownerName, p->phone,
               customerCategoryToStr(p->customerCategory));
        if (readYesNo("Use these details for the washing appointment? (Y/N): ")) {
            vt = p->vehicleType;
            cat = p->customerCategory;
            snprintf(ownerName, sizeof(ownerName), "%s", p->ownerName);
            snprintf(phone, sizeof(phone), "%s", p->phone);
            useParkedDetails = 1;
        }
    }

    if (!useParkedDetails) {
        printParkingRatesTable();
        int vtChoice = readIntInRange("Select Vehicle Type (1-5): ", 1, NUM_VEHICLE_TYPES);
        if (vtChoice == -1) return;
        vt = (VehicleType)(vtChoice - 1);

        readValidatedString("Enter Owner/Driver Name  : ", ownerName, sizeof(ownerName), 1, 0);
        readValidatedPhone("Enter Contact Phone      : ", phone, sizeof(phone));

        printCustomerCategoriesTable();
        int catChoice = readIntInRange("Select Customer Category (1-5): ",
                                       1, NUM_CUSTOMER_CATEGORIES);
        if (catChoice == -1) return;
        cat = (CustomerCategory)(catChoice - 1);
    }

    printWashServicesTable();
    int washChoice = readIntInRange("Select Washing Service Type (1-4): ", 1, NUM_WASH_SERVICES);
    if (washChoice == -1) return;
    WashServiceType wt = (WashServiceType)(washChoice - 1);

    char today[12];
    getCurrentDateStr(today, sizeof(today));
    char date[12];
    char promptBuf[96];
    snprintf(promptBuf, sizeof(promptBuf),
             "Enter Appointment Date (YYYY-MM-DD, Enter for %s): ", today);
    readValidDate(promptBuf, date, sizeof(date), 1, today);

    displayWashSlotAvailability(date);

    char timeSlot[8];
    int startMin = -1;
    while (1) {
        readValidTime("Enter Time Slot (HH:MM between 08:00 and 18:00): ",
                      timeSlot, sizeof(timeSlot), 0, NULL);
        startMin = timeSlotToMinutes(timeSlot);
        if (startMin < WASH_OPEN_MINUTES || startMin > WASH_CLOSE_MINUTES) {
            printf("[Error] Washing centre operates from 08:00 to 18:00.\n");
            continue;
        }
        break;
    }

    /* Prevent duplicate overlapping wash appointment for the same vehicle */
    int vehConflict = findVehicleWashConflict(vehicleNum, date, startMin, -1);
    if (vehConflict != -1) {
        const WashAppointment *c = &washAppointments[vehConflict];
        printf("[Error] Vehicle '%s' already has an overlapping washing appointment (%s at %s %s, Bay %d).\n",
               vehicleNum, c->appointmentId, c->date, c->timeSlot, c->bayNumber);
        return;
    }

    /* Business Rule: Washing appointment must have an available service bay */
    int assignedBay = findAvailableWashBay(date, startMin, -1);
    if (assignedBay == -1) {
        int reqPrio = getCustomerPriorityRank(cat);
        int victimIdx = findLowestPriorityPreemptableWash(date, startMin, reqPrio);

        if (victimIdx != -1) {
            int shiftedMin = 0, shiftedBay = 0;
            WashAppointment *victim = &washAppointments[victimIdx];
            if (findNextWashSlotForShift(victim->vehicleNumber, date,
                                         timeSlotToMinutes(victim->timeSlot),
                                         victimIdx, &shiftedMin, &shiftedBay)) {
                char oldSlot[8], newSlot[8];
                snprintf(oldSlot, sizeof(oldSlot), "%s", victim->timeSlot);
                minutesToTimeSlot(shiftedMin, newSlot, sizeof(newSlot));

                assignedBay = victim->bayNumber;
                snprintf(victim->timeSlot, sizeof(victim->timeSlot), "%s", newSlot);
                victim->bayNumber = shiftedBay;

                printf("\n[Priority Allocation] All bays were full at %s.\n", timeSlot);
                printf("  Because %s has higher priority than %s, appointment %s (%s)\n",
                       customerCategoryToStr(cat),
                       customerCategoryToStr(victim->customerCategory),
                       victim->appointmentId, victim->vehicleNumber);
                printf("  was automatically shifted from %s to %s (Bay %d).\n",
                       oldSlot, newSlot, shiftedBay);
            }
        }
    }

    if (assignedBay == -1) {
        printf("[Error] No washing service slot available on %s at %s (all %d bays occupied).\n",
               date, timeSlot, NUM_WASH_BAYS);
        int nextMin = 0, nextBay = 0;
        if (findNextWashSlotForShift(vehicleNum, date, startMin, -1, &nextMin, &nextBay)) {
            char nextStr[8];
            minutesToTimeSlot(nextMin, nextStr, sizeof(nextStr));
            printf("        Next available slot on %s: %s (Bay %d).\n", date, nextStr, nextBay);
        }
        return;
    }

    char notes[120];
    readValidatedString("Enter Special Notes (optional, press Enter to skip): ",
                        notes, sizeof(notes), 1, 1);

    WashAppointment appt;
    memset(&appt, 0, sizeof(appt));
    snprintf(appt.appointmentId, sizeof(appt.appointmentId), "WA%04d", nextWashSeq++);
    snprintf(appt.vehicleNumber, sizeof(appt.vehicleNumber), "%s", vehicleNum);
    appt.vehicleType = vt;
    snprintf(appt.ownerName, sizeof(appt.ownerName), "%s", ownerName);
    snprintf(appt.phone, sizeof(appt.phone), "%s", phone);
    appt.customerCategory = cat;
    appt.washType = wt;
    snprintf(appt.date, sizeof(appt.date), "%s", date);
    snprintf(appt.timeSlot, sizeof(appt.timeSlot), "%s", timeSlot);
    appt.bayNumber = assignedBay;
    appt.servicePrice = getWashServicePrice(wt);
    appt.status = WASH_STATUS_SCHEDULED;
    snprintf(appt.notes, sizeof(appt.notes), "%s", notes);

    washAppointments[washAppointmentCount++] = appt;
    saveWashAppointments();

    double discRate = getCustomerDiscountRate(cat);
    double estFinal = appt.servicePrice * (1.0 - discRate / 100.0);

    printf("\n[Success] Washing appointment registered!\n");
    printf("  Appointment ID  : %s\n", appt.appointmentId);
    printf("  Vehicle         : %s (%s)\n", appt.vehicleNumber, vehicleTypeToStr(appt.vehicleType));
    printf("  Service Type    : %s (Base: Rs. %.2f)\n",
           washServiceToStr(appt.washType), appt.servicePrice);
    printf("  Customer Tier   : %s (%.0f%% Discount -> Est. Final: Rs. %.2f)\n",
           customerCategoryToStr(appt.customerCategory), discRate, estFinal);
    printf("  Date & Slot     : %s at %s (Wash Bay %d)\n",
           appt.date, appt.timeSlot, appt.bayNumber);
}

static int listScheduledWashAppointments(void) {
    int count = 0;
    printf("\nScheduled Washing Appointments:\n");
    printf("--------------------------------------------------------------------------------------------------\n");
    printf("%-8s | %-12s | %-17s | %-10s | %-5s | %-5s | %-10s | %-14s\n",
           "Appt ID", "Vehicle No.", "Service", "Date", "Time", "Bay", "Category", "Owner");
    printf("--------------------------------------------------------------------------------------------------\n");

    for (int prio = 0; prio < NUM_CUSTOMER_CATEGORIES; prio++) {
        for (int i = 0; i < washAppointmentCount; i++) {
            const WashAppointment *w = &washAppointments[i];
            if (w->status != WASH_STATUS_SCHEDULED) continue;
            if (getCustomerPriorityRank(w->customerCategory) != prio) continue;
            printf("%-8s | %-12s | %-17s | %-10s | %-5s | Bay %-1d | %-10s | %-14.14s\n",
                   w->appointmentId, w->vehicleNumber, washServiceToStr(w->washType),
                   w->date, w->timeSlot, w->bayNumber,
                   customerCategoryToStr(w->customerCategory), w->ownerName);
            count++;
        }
    }
    printf("--------------------------------------------------------------------------------------------------\n");
    return count;
}

void cancelWashingAppointment(void) {
    printf("\n============================================================\n");
    printf("                 CANCEL WASHING APPOINTMENT                 \n");
    printf("============================================================\n");

    int scheduledCount = listScheduledWashAppointments();
    if (scheduledCount == 0) {
        printf("[Info] There are no scheduled washing appointments to cancel.\n");
        return;
    }

    char apptId[20];
    readValidatedString("\nEnter Appointment ID to cancel (e.g., WA0001): ",
                        apptId, sizeof(apptId), 0, 0);

    int idx = findWashAppointmentById(apptId);
    if (idx == -1) {
        printf("[Error] Washing appointment '%s' not found.\n", apptId);
        return;
    }

    WashAppointment *w = &washAppointments[idx];
    if (w->status == WASH_STATUS_CANCELLED) {
        printf("[Error] Appointment '%s' is already CANCELLED.\n", w->appointmentId);
        return;
    }

    char reason[80];
    readValidatedString("Enter Cancellation Reason (optional, Enter to skip): ",
                        reason, sizeof(reason), 1, 1);

    w->status = WASH_STATUS_CANCELLED;
    if (reason[0] != '\0') {
        snprintf(w->notes, sizeof(w->notes), "Cancelled: %s", reason);
    } else if (w->notes[0] == '\0') {
        snprintf(w->notes, sizeof(w->notes), "Cancelled by customer");
    }

    saveWashAppointments();

    printf("\n[Success] Washing appointment '%s' for vehicle '%s' has been CANCELLED.\n",
           w->appointmentId, w->vehicleNumber);
    printf("          Wash Bay %d on %s at %s is now available again.\n",
           w->bayNumber, w->date, w->timeSlot);
}

void completeWashingService(void) {
    printf("\n============================================================\n");
    printf("                  COMPLETE WASHING SERVICE                  \n");
    printf("============================================================\n");

    int scheduledCount = listScheduledWashAppointments();
    if (scheduledCount == 0) {
        printf("[Info] There are no scheduled washing appointments to complete.\n");
        return;
    }

    char apptId[20];
    readValidatedString("\nEnter Appointment ID to complete (e.g., WA0001): ",
                        apptId, sizeof(apptId), 0, 0);

    int idx = findWashAppointmentById(apptId);
    if (idx == -1) {
        printf("[Error] Washing appointment '%s' not found.\n", apptId);
        return;
    }

    WashAppointment w = washAppointments[idx];
    if (w.status != WASH_STATUS_SCHEDULED) {
        printf("[Error] Appointment '%s' cannot be completed (Status: %s).\n",
               w.appointmentId, washStatusToStr(w.status));
        return;
    }

    char today[12], nowTime[8];
    getCurrentDateStr(today, sizeof(today));
    getCurrentTimeStr(nowTime, sizeof(nowTime));

    char compDate[12], compTime[8];
    char promptBuf[96];
    snprintf(promptBuf, sizeof(promptBuf),
             "Enter Completion Date (YYYY-MM-DD, Enter for %s): ", w.date);
    readValidDate(promptBuf, compDate, sizeof(compDate), 1, w.date);

    snprintf(promptBuf, sizeof(promptBuf),
             "Enter Completion Time (HH:MM 24h, Enter for %s): ", nowTime);
    readValidTime(promptBuf, compTime, sizeof(compTime), 1, nowTime);

    double basePrice = w.servicePrice;
    double discRate = getCustomerDiscountRate(w.customerCategory);
    double discAmt = basePrice * (discRate / 100.0);
    double finalAmt = basePrice - discAmt;

    char payId[20];
    snprintf(payId, sizeof(payId), "PAY%04d", nextPaymentSeq++);

    /* Create completed washing history record */
    WashHistory hist;
    memset(&hist, 0, sizeof(hist));
    snprintf(hist.appointmentId, sizeof(hist.appointmentId), "%s", w.appointmentId);
    snprintf(hist.vehicleNumber, sizeof(hist.vehicleNumber), "%s", w.vehicleNumber);
    hist.vehicleType = w.vehicleType;
    snprintf(hist.ownerName, sizeof(hist.ownerName), "%s", w.ownerName);
    snprintf(hist.phone, sizeof(hist.phone), "%s", w.phone);
    hist.customerCategory = w.customerCategory;
    hist.washType = w.washType;
    snprintf(hist.appointmentDate, sizeof(hist.appointmentDate), "%s", w.date);
    snprintf(hist.timeSlot, sizeof(hist.timeSlot), "%s", w.timeSlot);
    hist.bayNumber = w.bayNumber;
    snprintf(hist.completionDate, sizeof(hist.completionDate), "%s", compDate);
    snprintf(hist.completionTime, sizeof(hist.completionTime), "%s", compTime);
    hist.basePrice = basePrice;
    hist.discountRate = discRate;
    hist.discountAmount = discAmt;
    hist.finalAmount = finalAmt;
    snprintf(hist.paymentId, sizeof(hist.paymentId), "%s", payId);

    /* Create unified payment record */
    Payment pay;
    memset(&pay, 0, sizeof(pay));
    snprintf(pay.paymentId, sizeof(pay.paymentId), "%s", payId);
    pay.serviceCategory = SERVICE_WASHING;
    snprintf(pay.referenceId, sizeof(pay.referenceId), "%s", w.appointmentId);
    snprintf(pay.vehicleNumber, sizeof(pay.vehicleNumber), "%s", w.vehicleNumber);
    pay.vehicleType = w.vehicleType;
    snprintf(pay.ownerName, sizeof(pay.ownerName), "%s", w.ownerName);
    pay.customerCategory = w.customerCategory;
    snprintf(pay.serviceDetail, sizeof(pay.serviceDetail),
             "%s (Bay %d)", washServiceToStr(w.washType), w.bayNumber);
    snprintf(pay.paymentDate, sizeof(pay.paymentDate), "%s", compDate);
    snprintf(pay.paymentTime, sizeof(pay.paymentTime), "%s", compTime);
    pay.baseAmount = basePrice;
    pay.discountRate = discRate;
    pay.discountAmount = discAmt;
    pay.finalAmount = finalAmt;

    /* Remove completed appointment from active washing array */
    for (int i = idx; i < washAppointmentCount - 1; i++) {
        washAppointments[i] = washAppointments[i + 1];
    }
    washAppointmentCount--;

    if (washHistoryCount < MAX_WASH_HISTORY) {
        washHistories[washHistoryCount++] = hist;
    }
    if (paymentCount < MAX_PAYMENTS) {
        payments[paymentCount++] = pay;
    }

    /* Persist state & append-only logs */
    saveWashAppointments();
    appendWashHistory(&hist);
    appendPaymentRecord(&pay);

    printWashBillReceipt(&hist);
    printf("[Success] Washing service '%s' completed and recorded in '%s' and '%s'.\n",
           hist.appointmentId, FILE_WASHING_HISTORY, FILE_PAYMENTS);
}

void viewPaymentHistory(void) {
    printf("\n============================================================\n");
    printf("                     VIEW PAYMENT HISTORY                   \n");
    printf("============================================================\n");

    if (paymentCount == 0) {
        printf("[Info] No payment transactions have been recorded yet.\n");
        return;
    }

    printf("  1. View All Payments\n");
    printf("  2. View Parking Payments Only\n");
    printf("  3. View Washing Payments Only\n");
    printf("  4. Search Payments by Vehicle Number / Payment ID\n");
    int opt = readIntInRange("Select Filter (1-4): ", 1, 4);
    if (opt == -1) return;

    char query[32] = "";
    if (opt == 4) {
        readValidatedString("Enter Vehicle Number or Payment ID: ",
                            query, sizeof(query), 1, 0);
    }

    printf("\n-------------------------------------------------------------------------------------------------------------\n");
    printf("%-8s | %-7s | %-7s | %-11s | %-10s | %-22s | %-16s | %10s\n",
           "Pay ID", "Service", "Ref ID", "Vehicle", "Tier", "Detail", "Date & Time", "Final (Rs)");
    printf("-------------------------------------------------------------------------------------------------------------\n");

    int shown = 0;
    double totalBase = 0.0, totalDisc = 0.0, totalFinal = 0.0;

    for (int i = 0; i < paymentCount; i++) {
        const Payment *pay = &payments[i];
        if (opt == 2 && pay->serviceCategory != SERVICE_PARKING) continue;
        if (opt == 3 && pay->serviceCategory != SERVICE_WASHING) continue;
        if (opt == 4 &&
            !containsIgnoreCase(pay->vehicleNumber, query) &&
            !equalsIgnoreCase(pay->paymentId, query) &&
            !equalsIgnoreCase(pay->referenceId, query)) {
            continue;
        }

        printf("%-8s | %-7s | %-7s | %-11s | %-10s | %-22.22s | %s %s | %10.2f\n",
               pay->paymentId, serviceCategoryToStr(pay->serviceCategory),
               pay->referenceId, pay->vehicleNumber,
               customerCategoryToStr(pay->customerCategory),
               pay->serviceDetail, pay->paymentDate, pay->paymentTime,
               pay->finalAmount);

        shown++;
        totalBase += pay->baseAmount;
        totalDisc += pay->discountAmount;
        totalFinal += pay->finalAmount;
    }

    printf("-------------------------------------------------------------------------------------------------------------\n");
    if (shown == 0) {
        printf("No payment records matched your filter.\n");
    } else {
        printf("Transactions Shown: %d | Gross: Rs. %.2f | Discounts: Rs. %.2f | Net Collected: Rs. %.2f\n",
               shown, totalBase, totalDisc, totalFinal);
    }
}

void viewStatistics(void) {
    printf("\n==========================================================================================\n");
    printf("                       VEHICLE SERVICE CENTRE - SYSTEM STATISTICS                         \n");
    printf("==========================================================================================\n");

    /* 1. Allocated & Available Parking Slots */
    int totalAllocated = activeParkingCount;
    int totalAvailable = MAX_PARKING_SLOTS - totalAllocated;
    double occPct = ((double)totalAllocated * 100.0) / (double)MAX_PARKING_SLOTS;

    int scheduledWashes = 0, cancelledWashes = 0;
    for (int i = 0; i < washAppointmentCount; i++) {
        if (washAppointments[i].status == WASH_STATUS_SCHEDULED) scheduledWashes++;
        else if (washAppointments[i].status == WASH_STATUS_CANCELLED) cancelledWashes++;
    }

    printf("\n[1] Parking & Washing Overview\n");
    printf("    Total Parking Capacity        : %d slots\n", MAX_PARKING_SLOTS);
    printf("    Allocated Parking Slots       : %d slots (%.1f%% occupied)\n", totalAllocated, occPct);
    printf("    Available Parking Slots       : %d slots\n", totalAvailable);
    printf("    Completed Parking Sessions    : %d\n", parkingHistoryCount);
    printf("    Active Washing Appointments   : %d scheduled (%d cancelled)\n",
           scheduledWashes, cancelledWashes);
    printf("    Completed Washing Services    : %d\n", washHistoryCount);

    /* 2. Vehicle-Type Statistics */
    printf("\n[2] Vehicle-Type Statistics\n");
    printf("------------------------------------------------------------------------------------------\n");
    printf("%-14s | %-6s | %-6s | %-6s | %-10s | %-10s | %15s\n",
           "Vehicle Type", "Cap.", "Parked", "Avail.", "Past Park", "Done Wash", "Total Rev (Rs.)");
    printf("------------------------------------------------------------------------------------------\n");
    for (int v = 0; v < NUM_VEHICLE_TYPES; v++) {
        VehicleType vt = (VehicleType)v;
        int cap = getVehicleCapacity(vt);
        int parked = countActiveParkingByType(vt);
        int pastPark = 0;
        int doneWash = 0;
        double rev = 0.0;

        for (int i = 0; i < parkingHistoryCount; i++) {
            if (parkingHistories[i].vehicleType == vt) {
                pastPark++;
                rev += parkingHistories[i].finalAmount;
            }
        }
        for (int i = 0; i < washHistoryCount; i++) {
            if (washHistories[i].vehicleType == vt) {
                doneWash++;
                rev += washHistories[i].finalAmount;
            }
        }
        printf("%-14s | %-6d | %-6d | %-6d | %-10d | %-10d | %15.2f\n",
               vehicleTypeToStr(vt), cap, parked, cap - parked, pastPark, doneWash, rev);
    }
    printf("------------------------------------------------------------------------------------------\n");

    /* 3. Customer-Type Statistics */
    printf("\n[3] Customer-Type Statistics\n");
    printf("------------------------------------------------------------------------------------------\n");
    printf("%-12s | %-8s | %-7s | %-10s | %-10s | %12s | %13s\n",
           "Category", "Discount", "Parked", "Past Park", "Done Wash", "Disc (Rs.)", "Net Rev (Rs.)");
    printf("------------------------------------------------------------------------------------------\n");
    for (int c = 0; c < NUM_CUSTOMER_CATEGORIES; c++) {
        CustomerCategory cat = (CustomerCategory)c;
        int parked = 0, pastPark = 0, doneWash = 0;
        double discSum = 0.0, revSum = 0.0;

        for (int i = 0; i < activeParkingCount; i++) {
            if (activeParkings[i].customerCategory == cat) parked++;
        }
        for (int i = 0; i < parkingHistoryCount; i++) {
            if (parkingHistories[i].customerCategory == cat) {
                pastPark++;
                discSum += parkingHistories[i].discountAmount;
                revSum += parkingHistories[i].finalAmount;
            }
        }
        for (int i = 0; i < washHistoryCount; i++) {
            if (washHistories[i].customerCategory == cat) {
                doneWash++;
                discSum += washHistories[i].discountAmount;
                revSum += washHistories[i].finalAmount;
            }
        }
        printf("%-12s | %6.0f%%  | %-7d | %-10d | %-10d | %12.2f | %13.2f\n",
               customerCategoryToStr(cat), getCustomerDiscountRate(cat),
               parked, pastPark, doneWash, discSum, revSum);
    }
    printf("------------------------------------------------------------------------------------------\n");

    /* 4. Washing Service Usage & Most Frequently Used Service */
    int washUsage[NUM_WASH_SERVICES] = {0};
    int washPending[NUM_WASH_SERVICES] = {0};
    double washRevByType[NUM_WASH_SERVICES] = {0.0};

    for (int i = 0; i < washAppointmentCount; i++) {
        if (washAppointments[i].status == WASH_STATUS_SCHEDULED) {
            washPending[washAppointments[i].washType]++;
        }
    }
    for (int i = 0; i < washHistoryCount; i++) {
        WashServiceType wt = washHistories[i].washType;
        washUsage[wt]++;
        washRevByType[wt] += washHistories[i].finalAmount;
    }

    int maxWashCount = 0;
    for (int w = 0; w < NUM_WASH_SERVICES; w++) {
        if (washUsage[w] > maxWashCount) {
            maxWashCount = washUsage[w];
        }
    }

    printf("\n[4] Washing Service Statistics\n");
    printf("--------------------------------------------------------------------------\n");
    printf("%-20s | %10s | %-10s | %-10s | %12s\n",
           "Washing Service", "Base (Rs.)", "Scheduled", "Completed", "Income (Rs.)");
    printf("--------------------------------------------------------------------------\n");
    for (int w = 0; w < NUM_WASH_SERVICES; w++) {
        WashServiceType wt = (WashServiceType)w;
        printf("%-20s | %10.2f | %-10d | %-10d | %12.2f\n",
               washServiceToStr(wt), getWashServicePrice(wt),
               washPending[w], washUsage[w], washRevByType[w]);
    }
    printf("--------------------------------------------------------------------------\n");

    printf("    Most Frequently Used Washing Service : ");
    if (maxWashCount == 0) {
        printf("None (no completed washing services yet)\n");
    } else {
        int printed = 0;
        for (int w = 0; w < NUM_WASH_SERVICES; w++) {
            if (washUsage[w] == maxWashCount) {
                if (printed > 0) printf(", ");
                printf("%s", washServiceToStr((WashServiceType)w));
                printed++;
            }
        }
        printf(" (%d completed service%s)\n", maxWashCount, maxWashCount == 1 ? "" : "s");
    }

    /* 5. Financial Summary */
    double parkingIncome = 0.0, washingIncome = 0.0;
    double totalGross = 0.0, totalDiscounts = 0.0;
    for (int i = 0; i < paymentCount; i++) {
        totalGross += payments[i].baseAmount;
        totalDiscounts += payments[i].discountAmount;
        if (payments[i].serviceCategory == SERVICE_PARKING) {
            parkingIncome += payments[i].finalAmount;
        } else if (payments[i].serviceCategory == SERVICE_WASHING) {
            washingIncome += payments[i].finalAmount;
        }
    }

    printf("\n[5] Financial Summary\n");
    printf("    Total Gross Charges           : Rs. %12.2f\n", totalGross);
    printf("    Total Discounts Granted       : Rs. %12.2f\n", totalDiscounts);
    printf("    Total Parking Income          : Rs. %12.2f\n", parkingIncome);
    printf("    Total Washing Income          : Rs. %12.2f\n", washingIncome);
    printf("    ------------------------------------------------\n");
    printf("    GRAND TOTAL SERVICE INCOME    : Rs. %12.2f\n", parkingIncome + washingIncome);
    printf("==========================================================================================\n");
}

void displayMainMenu(void) {
    printf("\nVEHICLE SERVICE CENTRE\n");
    printf("======================\n\n");
    printf("1. Enter Vehicle\n");
    printf("2. Exit Vehicle\n");
    printf("3. Check Parking Availability\n");
    printf("4. View Parking Layout\n");
    printf("5. Register Washing Appointment\n");
    printf("6. Cancel Washing Appointment\n");
    printf("7. Complete Washing Service\n");
    printf("8. View Payment History\n");
    printf("9. View Statistics\n");
    printf("10. Exit\n");
}

/* ============================================================================
 * 12. MAIN FUNCTION
 * ============================================================================ */

int main(void) {
    loadAllData();

    int scheduledWashCount = 0;
    for (int i = 0; i < washAppointmentCount; i++) {
        if (washAppointments[i].status == WASH_STATUS_SCHEDULED) {
            scheduledWashCount++;
        }
    }

    printf("========================================================================\n");
    printf("       PARKING LOT & VEHICLE WASH MANAGEMENT SYSTEM (PAPER 08)          \n");
    printf("========================================================================\n");
    printf("Restored Data -> Parked: %d/%d | Park History: %d | Wash Appts: %d | Wash History: %d | Payments: %d\n",
           activeParkingCount, MAX_PARKING_SLOTS, parkingHistoryCount,
           scheduledWashCount, washHistoryCount, paymentCount);

    int choice = 0;
    do {
        displayMainMenu();
        choice = readIntInRange("\nEnter your choice (1-10): ", 1, 10);
        if (choice == -1) {
            saveAllStateData();
            printf("\n[Info] End of input reached. State saved safely. Goodbye!\n");
            break;
        }

        switch (choice) {
            case 1:  enterVehicle(); break;
            case 2:  exitVehicle(); break;
            case 3:  checkParkingAvailability(); break;
            case 4:  viewParkingLayoutMenu(); break;
            case 5:  registerWashingAppointment(); break;
            case 6:  cancelWashingAppointment(); break;
            case 7:  completeWashingService(); break;
            case 8:  viewPaymentHistory(); break;
            case 9:  viewStatistics(); break;
            case 10:
                saveAllStateData();
                printf("\n[Success] All active parking & washing records saved. Historical logs preserved.\n");
                printf("Thank you for using the Vehicle Service Centre Management System!\n");
                break;
            default:
                printf("[Error] Invalid option. Please choose 1-10.\n");
                break;
        }
    } while (choice != 10);

    return 0;
}
