/*
 * ============================================================================
 * Paper 01 - Hotel Reservation and Room Management System
 * C Programming Final Practical Examination
 * ============================================================================
 * Features:
 *   - 4 Room Categories (Standard: 40, Deluxe: 30, Executive: 20, Suite: 10)
 *   - 4 Customer Categories (VIP: 25%, Corporate: 15%, Registered: 10%, Guest: 0%)
 *   - Priority Order: VIP > Corporate > Registered > Guest
 *   - Date-overlap prevention, max 3 active reservations per customer,
 *     VIP priority allocation & priority waitlist promotion,
 *     10% cancellation fee within 24 hours of check-in
 *   - Full text file persistence:
 *       customers.txt    (state file, atomic temp-file rewrite)
 *       rooms.txt        (state file, atomic temp-file rewrite)
 *       reservations.txt (state file, atomic temp-file rewrite)
 *       payments.txt     (append-only transaction history using "a" mode)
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

#define MAX_ROOMS 100
#define MAX_CUSTOMERS 500
#define MAX_RESERVATIONS 1000
#define MAX_PAYMENTS 2000

#define STANDARD_ROOMS 40
#define DELUXE_ROOMS 30
#define EXECUTIVE_ROOMS 20
#define SUITE_ROOMS 10

#define RATE_STANDARD 5000.0
#define RATE_DELUXE 8000.0
#define RATE_EXECUTIVE 12000.0
#define RATE_SUITE 20000.0

#define DISCOUNT_VIP 25.0
#define DISCOUNT_CORPORATE 15.0
#define DISCOUNT_REGISTERED 10.0
#define DISCOUNT_GUEST 0.0

#define MAX_ACTIVE_RESERVATIONS 3
#define CANCELLATION_FEE_RATE 10.0
#define CHECKIN_HOUR 14 /* Standard hotel check-in time: 14:00 */

#define FILE_CUSTOMERS "customers.txt"
#define FILE_ROOMS "rooms.txt"
#define FILE_RESERVATIONS "reservations.txt"
#define FILE_PAYMENTS "payments.txt"

#define LINE_BUF_SIZE 512

/* ============================================================================
 * 2. ENUMERATIONS & STRUCTURES
 * ============================================================================ */

typedef enum {
    ROOM_STANDARD = 0,
    ROOM_DELUXE = 1,
    ROOM_EXECUTIVE = 2,
    ROOM_SUITE = 3
} RoomCategory;

typedef enum {
    CUST_VIP = 0,        /* Highest priority (0), 25% discount */
    CUST_CORPORATE = 1,  /* Priority 1, 15% discount */
    CUST_REGISTERED = 2, /* Priority 2, 10% discount */
    CUST_GUEST = 3       /* Lowest priority (3), 0% discount */
} CustomerCategory;

typedef enum {
    ROOM_STATUS_AVAILABLE = 0,
    ROOM_STATUS_RESERVED = 1,
    ROOM_STATUS_OCCUPIED = 2
} RoomStatus;

typedef enum {
    RES_RESERVED = 0,
    RES_CHECKED_IN = 1,
    RES_CHECKED_OUT = 2,
    RES_CANCELLED = 3,
    RES_WAITLISTED = 4
} ReservationStatus;

typedef struct {
    char customerId[20];
    char name[60];
    char phone[25];
    char email[60];
    CustomerCategory category;
} Customer;

typedef struct {
    int roomNumber;
    RoomCategory category;
    double ratePerNight;
    RoomStatus status;
} Room;

typedef struct {
    char reservationId[20];
    char customerId[20];
    int roomNumber; /* 0 when WAITLISTED */
    RoomCategory roomCategory;
    char checkInDate[12];  /* YYYY-MM-DD */
    char checkOutDate[12]; /* YYYY-MM-DD */
    int nights;
    double roomCharge;
    double discountAmount;
    double cancellationFee;
    double finalAmount;
    ReservationStatus status;
} Reservation;

typedef struct {
    char paymentId[20];
    char reservationId[20];
    char customerId[20];
    CustomerCategory customerCategory;
    RoomCategory roomCategory;
    char paymentType[20]; /* CHECKOUT or CANCELLATION_FEE */
    int nights;
    double grossCharge;
    double discountAmount;
    double cancellationFee;
    double amountPaid;
    char paymentDate[12]; /* YYYY-MM-DD */
} Payment;

/* ============================================================================
 * 3. GLOBAL STATE ARRAYS
 * ============================================================================ */

static Customer customers[MAX_CUSTOMERS];
static int customerCount = 0;

static Room rooms[MAX_ROOMS];
static int roomCount = 0;

static Reservation reservations[MAX_RESERVATIONS];
static int reservationCount = 0;

static Payment payments[MAX_PAYMENTS];
static int paymentCount = 0;

static int nextReservationSeq = 1;
static int nextPaymentSeq = 1;

/* ============================================================================
 * 4. FUNCTION DECLARATIONS
 * ============================================================================ */

/* Conversion & Helper Utilities */
const char *roomCategoryToStr(RoomCategory cat);
int strToRoomCategory(const char *str, RoomCategory *out);
double getRoomCategoryRate(RoomCategory cat);
int getRoomCategoryCapacity(RoomCategory cat);

const char *customerCategoryToStr(CustomerCategory cat);
int strToCustomerCategory(const char *str, CustomerCategory *out);
double getCustomerDiscountRate(CustomerCategory cat);
int getCustomerPriorityRank(CustomerCategory cat);

const char *roomStatusToStr(RoomStatus st);
int strToRoomStatus(const char *str, RoomStatus *out);

const char *reservationStatusToStr(ReservationStatus st);
int strToReservationStatus(const char *str, ReservationStatus *out);

/* Date & Time Utilities */
int isLeapYear(int year);
int daysInMonth(int year, int month);
long dateToSerialDay(int year, int month, int day);
int parseDate(const char *str, int *y, int *m, int *d);
int parseDateTime(const char *str, int *y, int *m, int *d, int *hh, int *mm);
int daysBetweenDates(const char *startDate, const char *endDate);
int datesOverlap(const char *s1, const char *e1, const char *s2, const char *e2);
void getCurrentDateStr(char *buf, size_t size);
void getCurrentDateTimeStr(char *buf, size_t size);

/* Safe Console Input Utilities */
int readLine(char *buf, size_t size);
void trimString(char *str);
int readIntInRange(const char *prompt, int minVal, int maxVal);
void readValidatedString(const char *prompt, char *out, size_t size, int allowSpaces);
void readValidDate(const char *prompt, char *dateOut, size_t size, int allowDefault, const char *defaultDate);
void readValidDateTimeOrNow(const char *prompt, char *dtOut, size_t size);

/* Lookup & Business Rule Helpers */
int findCustomerIndexById(const char *customerId);
int findRoomIndexByNumber(int roomNumber);
int findReservationIndexById(const char *reservationId);
int countActiveReservationsForCustomer(const char *customerId);
int isRoomAvailableForDates(int roomNumber, const char *checkIn, const char *checkOut, int ignoreResIndex);
int findAvailableRoomForCategory(RoomCategory cat, const char *checkIn, const char *checkOut);
int findPreemptableReservation(RoomCategory cat, CustomerCategory requesterCat,
                               const char *checkIn, const char *checkOut);
void syncAllRoomStatuses(void);
void promoteWaitlistedReservations(RoomCategory cat);
void generateNextReservationId(char *out, size_t size);
void generateNextPaymentId(char *out, size_t size);

/* File Loading & Saving Functions */
void initializeDefaultRooms(void);
void loadCustomers(void);
void loadRooms(void);
void loadReservations(void);
void loadPayments(void);
void loadAllData(void);

int saveCustomers(void);
int saveRooms(void);
int saveReservations(void);
int appendPaymentRecord(const Payment *p);
void saveAllStateData(void);

/* Core Menu Operations */
void registerCustomer(void);
void checkRoomAvailability(void);
void makeReservation(void);
void cancelReservation(void);
void checkInCustomer(void);
void checkOutCustomer(void);
void searchReservationMenu(void);
void searchByReservationId(void);
void displayCustomerReservationHistory(void);
void displayAllReservations(void);
void displayAllCustomers(void);
void viewRoomStatistics(void);
void viewRevenueReport(void);
void displayMainMenu(void);

/* ============================================================================
 * 5. CONVERSION & HELPER UTILITIES
 * ============================================================================ */

const char *roomCategoryToStr(RoomCategory cat) {
    switch (cat) {
        case ROOM_STANDARD:  return "Standard";
        case ROOM_DELUXE:    return "Deluxe";
        case ROOM_EXECUTIVE: return "Executive";
        case ROOM_SUITE:     return "Suite";
        default:             return "Unknown";
    }
}

int strToRoomCategory(const char *str, RoomCategory *out) {
    if (strcmp(str, "Standard") == 0)  { *out = ROOM_STANDARD;  return 1; }
    if (strcmp(str, "Deluxe") == 0)    { *out = ROOM_DELUXE;    return 1; }
    if (strcmp(str, "Executive") == 0) { *out = ROOM_EXECUTIVE; return 1; }
    if (strcmp(str, "Suite") == 0)     { *out = ROOM_SUITE;     return 1; }
    return 0;
}

double getRoomCategoryRate(RoomCategory cat) {
    switch (cat) {
        case ROOM_STANDARD:  return RATE_STANDARD;
        case ROOM_DELUXE:    return RATE_DELUXE;
        case ROOM_EXECUTIVE: return RATE_EXECUTIVE;
        case ROOM_SUITE:     return RATE_SUITE;
        default:             return 0.0;
    }
}

int getRoomCategoryCapacity(RoomCategory cat) {
    switch (cat) {
        case ROOM_STANDARD:  return STANDARD_ROOMS;
        case ROOM_DELUXE:    return DELUXE_ROOMS;
        case ROOM_EXECUTIVE: return EXECUTIVE_ROOMS;
        case ROOM_SUITE:     return SUITE_ROOMS;
        default:             return 0;
    }
}

const char *customerCategoryToStr(CustomerCategory cat) {
    switch (cat) {
        case CUST_VIP:        return "VIP";
        case CUST_CORPORATE:  return "Corporate";
        case CUST_REGISTERED: return "Registered";
        case CUST_GUEST:      return "Guest";
        default:              return "Unknown";
    }
}

int strToCustomerCategory(const char *str, CustomerCategory *out) {
    if (strcmp(str, "VIP") == 0)        { *out = CUST_VIP;        return 1; }
    if (strcmp(str, "Corporate") == 0)  { *out = CUST_CORPORATE;  return 1; }
    if (strcmp(str, "Registered") == 0) { *out = CUST_REGISTERED; return 1; }
    if (strcmp(str, "Guest") == 0)      { *out = CUST_GUEST;      return 1; }
    return 0;
}

double getCustomerDiscountRate(CustomerCategory cat) {
    switch (cat) {
        case CUST_VIP:        return DISCOUNT_VIP;
        case CUST_CORPORATE:  return DISCOUNT_CORPORATE;
        case CUST_REGISTERED: return DISCOUNT_REGISTERED;
        case CUST_GUEST:      return DISCOUNT_GUEST;
        default:              return 0.0;
    }
}

/* Lower number = higher priority: VIP(0) > Corporate(1) > Registered(2) > Guest(3) */
int getCustomerPriorityRank(CustomerCategory cat) {
    return (int)cat;
}

const char *roomStatusToStr(RoomStatus st) {
    switch (st) {
        case ROOM_STATUS_AVAILABLE: return "AVAILABLE";
        case ROOM_STATUS_RESERVED:  return "RESERVED";
        case ROOM_STATUS_OCCUPIED:  return "OCCUPIED";
        default:                    return "UNKNOWN";
    }
}

int strToRoomStatus(const char *str, RoomStatus *out) {
    if (strcmp(str, "AVAILABLE") == 0) { *out = ROOM_STATUS_AVAILABLE; return 1; }
    if (strcmp(str, "RESERVED") == 0)  { *out = ROOM_STATUS_RESERVED;  return 1; }
    if (strcmp(str, "OCCUPIED") == 0)  { *out = ROOM_STATUS_OCCUPIED;  return 1; }
    return 0;
}

const char *reservationStatusToStr(ReservationStatus st) {
    switch (st) {
        case RES_RESERVED:    return "RESERVED";
        case RES_CHECKED_IN:  return "CHECKED_IN";
        case RES_CHECKED_OUT: return "CHECKED_OUT";
        case RES_CANCELLED:   return "CANCELLED";
        case RES_WAITLISTED:  return "WAITLISTED";
        default:              return "UNKNOWN";
    }
}

int strToReservationStatus(const char *str, ReservationStatus *out) {
    if (strcmp(str, "RESERVED") == 0)    { *out = RES_RESERVED;    return 1; }
    if (strcmp(str, "CHECKED_IN") == 0)  { *out = RES_CHECKED_IN;  return 1; }
    if (strcmp(str, "CHECKED_OUT") == 0) { *out = RES_CHECKED_OUT; return 1; }
    if (strcmp(str, "CANCELLED") == 0)   { *out = RES_CANCELLED;   return 1; }
    if (strcmp(str, "WAITLISTED") == 0)  { *out = RES_WAITLISTED;  return 1; }
    return 0;
}

/* ============================================================================
 * 6. DATE & TIME UTILITIES
 * ============================================================================ */

int isLeapYear(int year) {
    return (year % 4 == 0 && year % 100 != 0) || (year % 400 == 0);
}

int daysInMonth(int year, int month) {
    static const int days[12] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    if (month < 1 || month > 12) return 0;
    if (month == 2 && isLeapYear(year)) return 29;
    return days[month - 1];
}

/* Converts Gregorian civil date to a monotonic serial day count (Howard Hinnant algorithm) */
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

int daysBetweenDates(const char *startDate, const char *endDate) {
    int y1, m1, d1, y2, m2, d2;
    if (!parseDate(startDate, &y1, &m1, &d1)) return -1;
    if (!parseDate(endDate, &y2, &m2, &d2)) return -1;
    return (int)(dateToSerialDay(y2, m2, d2) - dateToSerialDay(y1, m1, d1));
}

/* Standard hotel interval overlap check for [s1, e1) and [s2, e2) */
int datesOverlap(const char *s1, const char *e1, const char *s2, const char *e2) {
    int y, m, d;
    long start1, end1, start2, end2;
    if (!parseDate(s1, &y, &m, &d)) return 0;
    start1 = dateToSerialDay(y, m, d);
    if (!parseDate(e1, &y, &m, &d)) return 0;
    end1 = dateToSerialDay(y, m, d);
    if (!parseDate(s2, &y, &m, &d)) return 0;
    start2 = dateToSerialDay(y, m, d);
    if (!parseDate(e2, &y, &m, &d)) return 0;
    end2 = dateToSerialDay(y, m, d);
    return (start1 < end2) && (start2 < end1);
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
        snprintf(buf, size, "2026-01-01 12:00");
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
        /* Clear remaining characters in input buffer */
        int ch;
        while ((ch = getchar()) != '\n' && ch != EOF) {
            /* discard */
        }
    }
    return 1;
}

void trimString(char *str) {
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

int readIntInRange(const char *prompt, int minVal, int maxVal) {
    char buf[128];
    while (1) {
        printf("%s", prompt);
        if (!readLine(buf, sizeof(buf))) {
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
            printf("[Error] Value out of range. Please enter a value between %d and %d.\n",
                   minVal, maxVal);
            continue;
        }
        return (int)val;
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
            printf("[Error] Input is too long (maximum %lu characters).\n",
                   (unsigned long)(size - 1));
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
        trimString(buf);
        if (buf[0] == '\0' && allowDefault && defaultDate != NULL) {
            snprintf(dateOut, size, "%s", defaultDate);
            return;
        }
        if (!parseDate(buf, NULL, NULL, NULL)) {
            printf("[Error] Invalid date. Please use format YYYY-MM-DD (e.g., 2026-12-15).\n");
            continue;
        }
        snprintf(dateOut, size, "%s", buf);
        return;
    }
}

void readValidDateTimeOrNow(const char *prompt, char *dtOut, size_t size) {
    char buf[64];
    while (1) {
        printf("%s", prompt);
        if (!readLine(buf, sizeof(buf))) {
            getCurrentDateTimeStr(dtOut, size);
            return;
        }
        trimString(buf);
        if (buf[0] == '\0') {
            getCurrentDateTimeStr(dtOut, size);
            return;
        }
        if (!parseDateTime(buf, NULL, NULL, NULL, NULL, NULL)) {
            printf("[Error] Invalid date/time. Use format YYYY-MM-DD HH:MM (24-hour), or press Enter for current time.\n");
            continue;
        }
        snprintf(dtOut, size, "%s", buf);
        return;
    }
}

/* ============================================================================
 * 8. LOOKUP & BUSINESS RULE HELPERS
 * ============================================================================ */

int findCustomerIndexById(const char *customerId) {
    for (int i = 0; i < customerCount; i++) {
        if (strcmp(customers[i].customerId, customerId) == 0) {
            return i;
        }
    }
    return -1;
}

int findRoomIndexByNumber(int roomNumber) {
    for (int i = 0; i < roomCount; i++) {
        if (rooms[i].roomNumber == roomNumber) {
            return i;
        }
    }
    return -1;
}

int findReservationIndexById(const char *reservationId) {
    for (int i = 0; i < reservationCount; i++) {
        if (strcmp(reservations[i].reservationId, reservationId) == 0) {
            return i;
        }
    }
    return -1;
}

/* Active reservations = RESERVED, CHECKED_IN, or WAITLISTED */
int countActiveReservationsForCustomer(const char *customerId) {
    int count = 0;
    for (int i = 0; i < reservationCount; i++) {
        if (strcmp(reservations[i].customerId, customerId) == 0) {
            if (reservations[i].status == RES_RESERVED ||
                reservations[i].status == RES_CHECKED_IN ||
                reservations[i].status == RES_WAITLISTED) {
                count++;
            }
        }
    }
    return count;
}

/* Checks whether a specific room has any overlapping RESERVED/CHECKED_IN booking */
int isRoomAvailableForDates(int roomNumber, const char *checkIn,
                            const char *checkOut, int ignoreResIndex) {
    for (int i = 0; i < reservationCount; i++) {
        if (i == ignoreResIndex) continue;
        if (reservations[i].roomNumber != roomNumber) continue;
        if (reservations[i].status != RES_RESERVED &&
            reservations[i].status != RES_CHECKED_IN) {
            continue;
        }
        if (datesOverlap(checkIn, checkOut,
                         reservations[i].checkInDate, reservations[i].checkOutDate)) {
            return 0;
        }
    }
    return 1;
}

/* Returns the first available room number in the requested category, or -1 */
int findAvailableRoomForCategory(RoomCategory cat, const char *checkIn, const char *checkOut) {
    for (int i = 0; i < roomCount; i++) {
        if (rooms[i].category != cat) continue;
        if (isRoomAvailableForDates(rooms[i].roomNumber, checkIn, checkOut, -1)) {
            return rooms[i].roomNumber;
        }
    }
    return -1;
}

/*
 * VIP Priority Allocation:
 * When all rooms in a category are booked for the requested dates, a VIP customer
 * may preempt the lowest-priority (Guest > Registered > Corporate) un-checked-in
 * (RES_RESERVED) overlapping reservation in that category if freeing that single
 * booking makes the room completely free for the VIP's dates.
 */
int findPreemptableReservation(RoomCategory cat, CustomerCategory requesterCat,
                               const char *checkIn, const char *checkOut) {
    if (requesterCat != CUST_VIP) {
        return -1;
    }

    int bestIdx = -1;
    int worstPriorityRank = -1; /* Higher rank number = lower priority (Guest = 3) */

    for (int i = 0; i < reservationCount; i++) {
        if (reservations[i].roomCategory != cat) continue;
        if (reservations[i].status != RES_RESERVED) continue;
        if (!datesOverlap(checkIn, checkOut,
                          reservations[i].checkInDate, reservations[i].checkOutDate)) {
            continue;
        }

        int custIdx = findCustomerIndexById(reservations[i].customerId);
        if (custIdx < 0) continue;

        int rank = getCustomerPriorityRank(customers[custIdx].category);
        if (rank <= getCustomerPriorityRank(requesterCat)) {
            /* Never preempt same or higher priority (another VIP) */
            continue;
        }

        /* Ensure no OTHER reservation overlaps on that room during VIP's dates */
        if (!isRoomAvailableForDates(reservations[i].roomNumber, checkIn, checkOut, i)) {
            continue;
        }

        if (rank > worstPriorityRank) {
            worstPriorityRank = rank;
            bestIdx = i;
        }
    }
    return bestIdx;
}

/* Keeps every room's status strictly synchronized with active reservations */
void syncAllRoomStatuses(void) {
    for (int i = 0; i < roomCount; i++) {
        RoomStatus derived = ROOM_STATUS_AVAILABLE;
        for (int j = 0; j < reservationCount; j++) {
            if (reservations[j].roomNumber != rooms[i].roomNumber) continue;
            if (reservations[j].status == RES_CHECKED_IN) {
                derived = ROOM_STATUS_OCCUPIED;
                break;
            }
            if (reservations[j].status == RES_RESERVED) {
                derived = ROOM_STATUS_RESERVED;
            }
        }
        rooms[i].status = derived;
    }
}

/*
 * Promotes WAITLISTED reservations in priority order:
 * VIP (0) > Corporate (1) > Registered (2) > Guest (3), FIFO within same tier.
 */
void promoteWaitlistedReservations(RoomCategory cat) {
    for (int priority = 0; priority <= 3; priority++) {
        for (int i = 0; i < reservationCount; i++) {
            if (reservations[i].status != RES_WAITLISTED) continue;
            if (reservations[i].roomCategory != cat) continue;

            int custIdx = findCustomerIndexById(reservations[i].customerId);
            if (custIdx < 0) continue;
            if (getCustomerPriorityRank(customers[custIdx].category) != priority) continue;

            int freeRoom = findAvailableRoomForCategory(
                cat, reservations[i].checkInDate, reservations[i].checkOutDate);
            if (freeRoom != -1) {
                reservations[i].roomNumber = freeRoom;
                reservations[i].status = RES_RESERVED;
                printf("[Priority Promotion] Waitlisted reservation %s (%s - %s) "
                       "promoted and assigned Room %d!\n",
                       reservations[i].reservationId,
                       customers[custIdx].name,
                       customerCategoryToStr(customers[custIdx].category),
                       freeRoom);
            }
        }
    }
    syncAllRoomStatuses();
}

void generateNextReservationId(char *out, size_t size) {
    do {
        snprintf(out, size, "RES%04d", nextReservationSeq++);
    } while (findReservationIndexById(out) != -1);
}

void generateNextPaymentId(char *out, size_t size) {
    snprintf(out, size, "PAY%04d", nextPaymentSeq++);
}

/* ============================================================================
 * 9. FILE LOADING & SAVING FUNCTIONS
 * ============================================================================ */

void initializeDefaultRooms(void) {
    roomCount = 0;
    /* Standard: 101 - 140 (40 rooms, Rs. 5,000) */
    for (int i = 0; i < STANDARD_ROOMS; i++) {
        rooms[roomCount].roomNumber = 101 + i;
        rooms[roomCount].category = ROOM_STANDARD;
        rooms[roomCount].ratePerNight = RATE_STANDARD;
        rooms[roomCount].status = ROOM_STATUS_AVAILABLE;
        roomCount++;
    }
    /* Deluxe: 201 - 230 (30 rooms, Rs. 8,000) */
    for (int i = 0; i < DELUXE_ROOMS; i++) {
        rooms[roomCount].roomNumber = 201 + i;
        rooms[roomCount].category = ROOM_DELUXE;
        rooms[roomCount].ratePerNight = RATE_DELUXE;
        rooms[roomCount].status = ROOM_STATUS_AVAILABLE;
        roomCount++;
    }
    /* Executive: 301 - 320 (20 rooms, Rs. 12,000) */
    for (int i = 0; i < EXECUTIVE_ROOMS; i++) {
        rooms[roomCount].roomNumber = 301 + i;
        rooms[roomCount].category = ROOM_EXECUTIVE;
        rooms[roomCount].ratePerNight = RATE_EXECUTIVE;
        rooms[roomCount].status = ROOM_STATUS_AVAILABLE;
        roomCount++;
    }
    /* Suite: 401 - 410 (10 rooms, Rs. 20,000) */
    for (int i = 0; i < SUITE_ROOMS; i++) {
        rooms[roomCount].roomNumber = 401 + i;
        rooms[roomCount].category = ROOM_SUITE;
        rooms[roomCount].ratePerNight = RATE_SUITE;
        rooms[roomCount].status = ROOM_STATUS_AVAILABLE;
        roomCount++;
    }
}

void loadCustomers(void) {
    FILE *fp = fopen(FILE_CUSTOMERS, "r");
    customerCount = 0;
    if (fp == NULL) {
        return; /* First run: file does not exist yet */
    }

    char line[LINE_BUF_SIZE];
    while (fgets(line, sizeof(line), fp) != NULL && customerCount < MAX_CUSTOMERS) {
        trimString(line);
        if (line[0] == '\0' || line[0] == '#') continue;

        Customer c;
        char catStr[32];
        if (sscanf(line, "%19[^|]|%59[^|]|%24[^|]|%59[^|]|%31s",
                   c.customerId, c.name, c.phone, c.email, catStr) == 5) {
            if (strToCustomerCategory(catStr, &c.category) &&
                findCustomerIndexById(c.customerId) == -1) {
                customers[customerCount++] = c;
            }
        }
    }
    fclose(fp);
}

void loadRooms(void) {
    FILE *fp = fopen(FILE_ROOMS, "r");
    roomCount = 0;
    if (fp == NULL) {
        initializeDefaultRooms();
        saveRooms();
        return;
    }

    char line[LINE_BUF_SIZE];
    while (fgets(line, sizeof(line), fp) != NULL && roomCount < MAX_ROOMS) {
        trimString(line);
        if (line[0] == '\0' || line[0] == '#') continue;

        Room r;
        char catStr[32], stStr[32];
        if (sscanf(line, "%d|%31[^|]|%lf|%31s",
                   &r.roomNumber, catStr, &r.ratePerNight, stStr) == 4) {
            if (strToRoomCategory(catStr, &r.category) &&
                strToRoomStatus(stStr, &r.status)) {
                rooms[roomCount++] = r;
            }
        }
    }
    fclose(fp);

    if (roomCount != MAX_ROOMS) {
        printf("[Warning] %s missing or incomplete (%d rooms). Re-initializing all 100 rooms.\n",
               FILE_ROOMS, roomCount);
        initializeDefaultRooms();
        saveRooms();
    }
}

void loadReservations(void) {
    FILE *fp = fopen(FILE_RESERVATIONS, "r");
    reservationCount = 0;
    nextReservationSeq = 1;
    if (fp == NULL) {
        return;
    }

    char line[LINE_BUF_SIZE];
    while (fgets(line, sizeof(line), fp) != NULL && reservationCount < MAX_RESERVATIONS) {
        trimString(line);
        if (line[0] == '\0' || line[0] == '#') continue;

        Reservation r;
        char catStr[32], stStr[32];
        if (sscanf(line, "%19[^|]|%19[^|]|%d|%31[^|]|%11[^|]|%11[^|]|%d|%lf|%lf|%lf|%lf|%31s",
                   r.reservationId, r.customerId, &r.roomNumber, catStr,
                   r.checkInDate, r.checkOutDate, &r.nights,
                   &r.roomCharge, &r.discountAmount, &r.cancellationFee,
                   &r.finalAmount, stStr) == 12) {
            if (strToRoomCategory(catStr, &r.roomCategory) &&
                strToReservationStatus(stStr, &r.status)) {
                reservations[reservationCount++] = r;

                int seq = 0;
                if (sscanf(r.reservationId, "RES%d", &seq) == 1 && seq >= nextReservationSeq) {
                    nextReservationSeq = seq + 1;
                }
            }
        }
    }
    fclose(fp);
}

void loadPayments(void) {
    FILE *fp = fopen(FILE_PAYMENTS, "r");
    paymentCount = 0;
    nextPaymentSeq = 1;
    if (fp == NULL) {
        return;
    }

    char line[LINE_BUF_SIZE];
    while (fgets(line, sizeof(line), fp) != NULL && paymentCount < MAX_PAYMENTS) {
        trimString(line);
        if (line[0] == '\0' || line[0] == '#') continue;

        Payment p;
        char custCatStr[32], roomCatStr[32];
        if (sscanf(line, "%19[^|]|%19[^|]|%19[^|]|%31[^|]|%31[^|]|%19[^|]|%d|%lf|%lf|%lf|%lf|%11s",
                   p.paymentId, p.reservationId, p.customerId,
                   custCatStr, roomCatStr, p.paymentType, &p.nights,
                   &p.grossCharge, &p.discountAmount, &p.cancellationFee,
                   &p.amountPaid, p.paymentDate) == 12) {
            if (strToCustomerCategory(custCatStr, &p.customerCategory) &&
                strToRoomCategory(roomCatStr, &p.roomCategory)) {
                payments[paymentCount++] = p;

                int seq = 0;
                if (sscanf(p.paymentId, "PAY%d", &seq) == 1 && seq >= nextPaymentSeq) {
                    nextPaymentSeq = seq + 1;
                }
            }
        }
    }
    fclose(fp);
}

void loadAllData(void) {
    loadRooms();
    loadCustomers();
    loadReservations();
    loadPayments();
    syncAllRoomStatuses();
    saveRooms();
}

/* Safe atomic rewrite using temporary file + remove/rename */
static int replaceFileAtomically(const char *tmpPath, const char *targetPath) {
    remove(targetPath);
    if (rename(tmpPath, targetPath) != 0) {
        printf("[Error] Failed to update %s from temporary file.\n", targetPath);
        return 0;
    }
    return 1;
}

int saveCustomers(void) {
    const char *tmpFile = "customers.tmp";
    FILE *fp = fopen(tmpFile, "w");
    if (fp == NULL) {
        printf("[Error] Unable to open %s for writing.\n", tmpFile);
        return 0;
    }

    fprintf(fp, "# CustomerID|Name|Phone|Email|Category\n");
    for (int i = 0; i < customerCount; i++) {
        fprintf(fp, "%s|%s|%s|%s|%s\n",
                customers[i].customerId,
                customers[i].name,
                customers[i].phone,
                customers[i].email,
                customerCategoryToStr(customers[i].category));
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

int saveRooms(void) {
    const char *tmpFile = "rooms.tmp";
    FILE *fp = fopen(tmpFile, "w");
    if (fp == NULL) {
        printf("[Error] Unable to open %s for writing.\n", tmpFile);
        return 0;
    }

    fprintf(fp, "# RoomNumber|Category|RatePerNight|Status\n");
    for (int i = 0; i < roomCount; i++) {
        fprintf(fp, "%d|%s|%.2f|%s\n",
                rooms[i].roomNumber,
                roomCategoryToStr(rooms[i].category),
                rooms[i].ratePerNight,
                roomStatusToStr(rooms[i].status));
    }

    int err = ferror(fp);
    fclose(fp);
    if (err) {
        remove(tmpFile);
        printf("[Error] Write error while saving rooms.\n");
        return 0;
    }
    return replaceFileAtomically(tmpFile, FILE_ROOMS);
}

int saveReservations(void) {
    const char *tmpFile = "reservations.tmp";
    FILE *fp = fopen(tmpFile, "w");
    if (fp == NULL) {
        printf("[Error] Unable to open %s for writing.\n", tmpFile);
        return 0;
    }

    fprintf(fp, "# ReservationID|CustomerID|RoomNumber|RoomCategory|CheckInDate|"
                "CheckOutDate|Nights|RoomCharge|Discount|CancellationFee|FinalAmount|Status\n");
    for (int i = 0; i < reservationCount; i++) {
        fprintf(fp, "%s|%s|%d|%s|%s|%s|%d|%.2f|%.2f|%.2f|%.2f|%s\n",
                reservations[i].reservationId,
                reservations[i].customerId,
                reservations[i].roomNumber,
                roomCategoryToStr(reservations[i].roomCategory),
                reservations[i].checkInDate,
                reservations[i].checkOutDate,
                reservations[i].nights,
                reservations[i].roomCharge,
                reservations[i].discountAmount,
                reservations[i].cancellationFee,
                reservations[i].finalAmount,
                reservationStatusToStr(reservations[i].status));
    }

    int err = ferror(fp);
    fclose(fp);
    if (err) {
        remove(tmpFile);
        printf("[Error] Write error while saving reservations.\n");
        return 0;
    }
    return replaceFileAtomically(tmpFile, FILE_RESERVATIONS);
}

/* Append-only payment logging ("a" mode) to preserve all historical payment records */
int appendPaymentRecord(const Payment *p) {
    int needHeader = 0;
    FILE *check = fopen(FILE_PAYMENTS, "r");
    if (check == NULL) {
        needHeader = 1;
    } else {
        int ch = fgetc(check);
        if (ch == EOF) needHeader = 1;
        fclose(check);
    }

    FILE *fp = fopen(FILE_PAYMENTS, "a");
    if (fp == NULL) {
        printf("[Error] Unable to open %s for appending.\n", FILE_PAYMENTS);
        return 0;
    }

    if (needHeader) {
        fprintf(fp, "# PaymentID|ReservationID|CustomerID|CustomerCategory|RoomCategory|"
                    "PaymentType|Nights|GrossCharge|Discount|CancellationFee|AmountPaid|PaymentDate\n");
    }

    fprintf(fp, "%s|%s|%s|%s|%s|%s|%d|%.2f|%.2f|%.2f|%.2f|%s\n",
            p->paymentId,
            p->reservationId,
            p->customerId,
            customerCategoryToStr(p->customerCategory),
            roomCategoryToStr(p->roomCategory),
            p->paymentType,
            p->nights,
            p->grossCharge,
            p->discountAmount,
            p->cancellationFee,
            p->amountPaid,
            p->paymentDate);

    int err = ferror(fp);
    fclose(fp);
    if (err) {
        printf("[Error] Failed to append payment record to %s.\n", FILE_PAYMENTS);
        return 0;
    }

    if (paymentCount < MAX_PAYMENTS) {
        payments[paymentCount++] = *p;
    }
    return 1;
}

void saveAllStateData(void) {
    syncAllRoomStatuses();
    saveCustomers();
    saveRooms();
    saveReservations();
    /* Note: payments.txt is strictly append-only and never overwritten on exit */
}

/* ============================================================================
 * 10. CORE MENU OPERATIONS
 * ============================================================================ */

void registerCustomer(void) {
    printf("\n============================================================\n");
    printf("                    REGISTER NEW CUSTOMER                   \n");
    printf("============================================================\n");

    if (customerCount >= MAX_CUSTOMERS) {
        printf("[Error] Maximum customer storage capacity (%d) reached.\n", MAX_CUSTOMERS);
        return;
    }

    Customer c;
    while (1) {
        readValidatedString("Enter Customer ID (e.g., C001): ",
                            c.customerId, sizeof(c.customerId), 0);
        if (findCustomerIndexById(c.customerId) != -1) {
            printf("[Error] Customer ID '%s' already exists. Please use a unique ID.\n",
                   c.customerId);
            continue;
        }
        break;
    }

    readValidatedString("Enter Full Name               : ", c.name, sizeof(c.name), 1);
    readValidatedString("Enter Phone Number            : ", c.phone, sizeof(c.phone), 0);
    readValidatedString("Enter Email Address           : ", c.email, sizeof(c.email), 0);

    printf("\nSelect Customer Category (Priority & Discount):\n");
    printf("  1. VIP        (Priority 1 - 25%% Discount)\n");
    printf("  2. Corporate  (Priority 2 - 15%% Discount)\n");
    printf("  3. Registered (Priority 3 - 10%% Discount)\n");
    printf("  4. Guest      (Priority 4 -  0%% Discount)\n");
    int choice = readIntInRange("Enter Category (1-4)          : ", 1, 4);
    c.category = (CustomerCategory)(choice - 1);

    customers[customerCount++] = c;
    saveCustomers();

    printf("\n[Success] Customer registered successfully!\n");
    printf("  ID       : %s\n", c.customerId);
    printf("  Name     : %s\n", c.name);
    printf("  Category : %s (Discount: %.0f%%)\n",
           customerCategoryToStr(c.category), getCustomerDiscountRate(c.category));
}

void checkRoomAvailability(void) {
    printf("\n============================================================\n");
    printf("                   CHECK ROOM AVAILABILITY                  \n");
    printf("============================================================\n");

    char checkIn[12], checkOut[12];
    readValidDate("Enter Check-in Date  (YYYY-MM-DD): ", checkIn, sizeof(checkIn), 0, NULL);
    while (1) {
        readValidDate("Enter Check-out Date (YYYY-MM-DD): ", checkOut, sizeof(checkOut), 0, NULL);
        if (daysBetweenDates(checkIn, checkOut) <= 0) {
            printf("[Error] Check-out date must be after check-in date.\n");
            continue;
        }
        break;
    }

    int nights = daysBetweenDates(checkIn, checkOut);
    printf("\nAvailability for %s to %s (%d night%s):\n",
           checkIn, checkOut, nights, nights == 1 ? "" : "s");
    printf("----------------------------------------------------------------------\n");
    printf("%-12s | %-8s | %-10s | %-12s | %-18s\n",
           "Category", "Capacity", "Available", "Rate/Night", "Est. Base Total");
    printf("----------------------------------------------------------------------\n");

    int totalAvailable = 0;
    for (int cat = 0; cat < 4; cat++) {
        int cap = getRoomCategoryCapacity((RoomCategory)cat);
        double rate = getRoomCategoryRate((RoomCategory)cat);
        int avail = 0;
        for (int i = 0; i < roomCount; i++) {
            if (rooms[i].category == (RoomCategory)cat &&
                isRoomAvailableForDates(rooms[i].roomNumber, checkIn, checkOut, -1)) {
                avail++;
            }
        }
        totalAvailable += avail;
        printf("%-12s | %8d | %10d | Rs.%9.2f | Rs.%12.2f\n",
               roomCategoryToStr((RoomCategory)cat), cap, avail, rate, rate * nights);
    }
    printf("----------------------------------------------------------------------\n");
    printf("Total Rooms Available for Selected Dates: %d / %d\n", totalAvailable, roomCount);

    printf("\nView specific available room numbers for a category? (1 = Yes, 0 = No): ");
    int showList = readIntInRange("", 0, 1);
    if (showList == 1) {
        printf("  1. Standard   2. Deluxe   3. Executive   4. Suite\n");
        int catChoice = readIntInRange("Select Category (1-4): ", 1, 4);
        RoomCategory selectedCat = (RoomCategory)(catChoice - 1);

        printf("\nAvailable %s Rooms (%s to %s):\n  ",
               roomCategoryToStr(selectedCat), checkIn, checkOut);
        int shown = 0;
        for (int i = 0; i < roomCount; i++) {
            if (rooms[i].category == selectedCat &&
                isRoomAvailableForDates(rooms[i].roomNumber, checkIn, checkOut, -1)) {
                printf("%d ", rooms[i].roomNumber);
                shown++;
                if (shown % 10 == 0) printf("\n  ");
            }
        }
        if (shown == 0) {
            printf("None available for these dates.");
        }
        printf("\n");
    }
}

void makeReservation(void) {
    printf("\n============================================================\n");
    printf("                      MAKE RESERVATION                      \n");
    printf("============================================================\n");

    if (reservationCount >= MAX_RESERVATIONS) {
        printf("[Error] Maximum reservation capacity (%d) reached.\n", MAX_RESERVATIONS);
        return;
    }

    char customerId[20];
    readValidatedString("Enter Customer ID: ", customerId, sizeof(customerId), 0);
    int custIdx = findCustomerIndexById(customerId);
    if (custIdx == -1) {
        printf("[Error] Customer '%s' not found. Please register the customer first.\n",
               customerId);
        return;
    }

    Customer *cust = &customers[custIdx];
    int activeCount = countActiveReservationsForCustomer(cust->customerId);
    if (activeCount >= MAX_ACTIVE_RESERVATIONS) {
        printf("[Error] Business Rule Violation: Customer '%s' (%s) already has %d active "
               "reservations (maximum allowed: %d).\n",
               cust->customerId, cust->name, activeCount, MAX_ACTIVE_RESERVATIONS);
        return;
    }

    printf("Customer Found: %s | Category: %s (Discount: %.0f%%) | Active Bookings: %d/%d\n\n",
           cust->name, customerCategoryToStr(cust->category),
           getCustomerDiscountRate(cust->category), activeCount, MAX_ACTIVE_RESERVATIONS);

    printf("Select Room Category:\n");
    printf("  1. Standard  (Rs.  5,000 / night)\n");
    printf("  2. Deluxe    (Rs.  8,000 / night)\n");
    printf("  3. Executive (Rs. 12,000 / night)\n");
    printf("  4. Suite     (Rs. 20,000 / night)\n");
    int catChoice = readIntInRange("Enter Room Category (1-4): ", 1, 4);
    RoomCategory selectedCat = (RoomCategory)(catChoice - 1);

    char checkIn[12], checkOut[12];
    readValidDate("Enter Check-in Date  (YYYY-MM-DD): ", checkIn, sizeof(checkIn), 0, NULL);
    while (1) {
        readValidDate("Enter Check-out Date (YYYY-MM-DD): ", checkOut, sizeof(checkOut), 0, NULL);
        if (daysBetweenDates(checkIn, checkOut) <= 0) {
            printf("[Error] Check-out date must be after check-in date.\n");
            continue;
        }
        break;
    }

    int nights = daysBetweenDates(checkIn, checkOut);
    int assignedRoom = findAvailableRoomForCategory(selectedCat, checkIn, checkOut);
    ReservationStatus resStatus = RES_RESERVED;

    if (assignedRoom != -1) {
        /* Offer auto-assign or specific room selection within category */
        printf("\nRoom %d is available for %s to %s.\n", assignedRoom, checkIn, checkOut);
        printf("Use auto-assigned Room %d? (1 = Yes, 2 = Choose specific room): ", assignedRoom);
        int assignOpt = readIntInRange("", 1, 2);
        if (assignOpt == 2) {
            while (1) {
                int reqRoom = readIntInRange("Enter desired Room Number (or 0 to auto-assign): ",
                                             0, 999);
                if (reqRoom == 0) break;
                int rIdx = findRoomIndexByNumber(reqRoom);
                if (rIdx == -1 || rooms[rIdx].category != selectedCat) {
                    printf("[Error] Room %d does not belong to category %s.\n",
                           reqRoom, roomCategoryToStr(selectedCat));
                    continue;
                }
                if (!isRoomAvailableForDates(reqRoom, checkIn, checkOut, -1)) {
                    printf("[Error] Room %d is already booked during overlapping dates (%s to %s).\n",
                           reqRoom, checkIn, checkOut);
                    continue;
                }
                assignedRoom = reqRoom;
                break;
            }
        }
    } else {
        /* No room immediately free: apply VIP Priority Allocation or Priority Waitlist */
        printf("\n[Notice] All %s rooms are currently booked for %s to %s.\n",
               roomCategoryToStr(selectedCat), checkIn, checkOut);

        int preemptIdx = findPreemptableReservation(selectedCat, cust->category,
                                                    checkIn, checkOut);
        if (preemptIdx != -1) {
            int bumpedCustIdx = findCustomerIndexById(reservations[preemptIdx].customerId);
            assignedRoom = reservations[preemptIdx].roomNumber;
            reservations[preemptIdx].roomNumber = 0;
            reservations[preemptIdx].status = RES_WAITLISTED;
            resStatus = RES_RESERVED;

            printf("[VIP Priority Activated] Because %s is a VIP customer, Room %d has been "
                   "reallocated from lower-priority reservation %s (%s - %s), which has been "
                   "moved to the priority waitlist.\n",
                   cust->name, assignedRoom,
                   reservations[preemptIdx].reservationId,
                   bumpedCustIdx >= 0 ? customers[bumpedCustIdx].name : "Unknown",
                   bumpedCustIdx >= 0 ? customerCategoryToStr(customers[bumpedCustIdx].category)
                                      : "Unknown");
        } else {
            printf("No lower-priority un-checked-in booking can be reallocated.\n");
            int waitOpt = readIntInRange(
                "Would you like to join the Priority Waitlist? (1 = Yes, 0 = No): ", 0, 1);
            if (waitOpt == 0) {
                printf("[Info] Reservation cancelled by user.\n");
                return;
            }
            assignedRoom = 0;
            resStatus = RES_WAITLISTED;
        }
    }

    double rate = getRoomCategoryRate(selectedCat);
    double grossCharge = rate * nights;
    double discountPct = getCustomerDiscountRate(cust->category);
    double discountAmt = grossCharge * (discountPct / 100.0);
    double finalAmt = grossCharge - discountAmt;

    Reservation r;
    generateNextReservationId(r.reservationId, sizeof(r.reservationId));
    snprintf(r.customerId, sizeof(r.customerId), "%s", cust->customerId);
    r.roomNumber = assignedRoom;
    r.roomCategory = selectedCat;
    snprintf(r.checkInDate, sizeof(r.checkInDate), "%s", checkIn);
    snprintf(r.checkOutDate, sizeof(r.checkOutDate), "%s", checkOut);
    r.nights = nights;
    r.roomCharge = grossCharge;
    r.discountAmount = discountAmt;
    r.cancellationFee = 0.0;
    r.finalAmount = finalAmt;
    r.status = resStatus;

    reservations[reservationCount++] = r;
    syncAllRoomStatuses();
    saveReservations();
    saveRooms();

    printf("\n------------------------------------------------------------\n");
    printf("                 RESERVATION CONFIRMATION                   \n");
    printf("------------------------------------------------------------\n");
    printf("  Reservation ID   : %s\n", r.reservationId);
    printf("  Status           : %s\n", reservationStatusToStr(r.status));
    printf("  Customer         : %s (%s - %s)\n",
           cust->name, cust->customerId, customerCategoryToStr(cust->category));
    if (r.roomNumber > 0) {
        printf("  Assigned Room    : %d (%s)\n", r.roomNumber, roomCategoryToStr(r.roomCategory));
    } else {
        printf("  Assigned Room    : Pending (Priority Waitlist - %s)\n",
               roomCategoryToStr(r.roomCategory));
    }
    printf("  Stay Dates       : %s to %s (%d night%s)\n",
           r.checkInDate, r.checkOutDate, r.nights, r.nights == 1 ? "" : "s");
    printf("  Room Rate/Night  : Rs. %10.2f\n", rate);
    printf("  Gross Charge     : Rs. %10.2f\n", r.roomCharge);
    printf("  Discount (%2.0f%%)   : Rs. %10.2f\n", discountPct, r.discountAmount);
    printf("  Est. Net Payable : Rs. %10.2f\n", r.finalAmount);
    printf("------------------------------------------------------------\n");
}

void cancelReservation(void) {
    printf("\n============================================================\n");
    printf("                     CANCEL RESERVATION                     \n");
    printf("============================================================\n");

    char resId[20];
    readValidatedString("Enter Reservation ID to cancel: ", resId, sizeof(resId), 0);
    int idx = findReservationIndexById(resId);
    if (idx == -1) {
        printf("[Error] Reservation '%s' not found.\n", resId);
        return;
    }

    Reservation *r = &reservations[idx];
    if (r->status == RES_CHECKED_IN) {
        printf("[Error] Cannot cancel reservation %s because the customer is already checked in.\n",
               r->reservationId);
        return;
    }
    if (r->status == RES_CHECKED_OUT || r->status == RES_CANCELLED) {
        printf("[Error] Reservation %s is already %s.\n",
               r->reservationId, reservationStatusToStr(r->status));
        return;
    }

    int custIdx = findCustomerIndexById(r->customerId);
    CustomerCategory custCat = (custIdx >= 0) ? customers[custIdx].category : CUST_GUEST;

    double fee = 0.0;
    char cancelDateTime[20];
    char cancelDateOnly[12];
    getCurrentDateStr(cancelDateOnly, sizeof(cancelDateOnly));

    if (r->status == RES_RESERVED) {
        printf("\nScheduled Check-in: %s at %02d:00 (Standard Hotel Check-in Time)\n",
               r->checkInDate, CHECKIN_HOUR);
        readValidDateTimeOrNow(
            "Enter Cancellation Date & Time (YYYY-MM-DD HH:MM, Enter for now): ",
            cancelDateTime, sizeof(cancelDateTime));

        int cy, cm, cd, chh, cmm;
        int iy, im, id;
        parseDateTime(cancelDateTime, &cy, &cm, &cd, &chh, &cmm);
        parseDate(r->checkInDate, &iy, &im, &id);

        long long cancelTotalMin = (long long)dateToSerialDay(cy, cm, cd) * 1440LL
                                   + chh * 60LL + cmm;
        long long checkInTotalMin = (long long)dateToSerialDay(iy, im, id) * 1440LL
                                    + CHECKIN_HOUR * 60LL;
        long long diffMinutes = checkInTotalMin - cancelTotalMin;

        snprintf(cancelDateOnly, sizeof(cancelDateOnly), "%04d-%02d-%02d", cy, cm, cd);

        if (diffMinutes <= 24LL * 60LL) {
            /* Within 24 hours of check-in: 10% cancellation fee on net booking amount */
            double netBooking = r->roomCharge - r->discountAmount;
            fee = netBooking * (CANCELLATION_FEE_RATE / 100.0);
            printf("\n[Notice] Cancellation is within 24 hours of check-in (%.1f hours remaining).\n",
                   (double)diffMinutes / 60.0);
            printf("         A 10%% cancellation fee of Rs. %.2f applies.\n", fee);
        } else {
            printf("\n[Info] Cancellation is more than 24 hours before check-in (%.1f hours remaining).\n",
                   (double)diffMinutes / 60.0);
            printf("       No cancellation fee applies.\n");
        }
    } else {
        printf("\n[Info] Waitlisted reservation cancelled with no fee.\n");
    }

    int confirm = readIntInRange("Confirm cancellation? (1 = Yes, 0 = No): ", 0, 1);
    if (confirm == 0) {
        printf("[Info] Cancellation aborted.\n");
        return;
    }

    RoomCategory freedCat = r->roomCategory;
    r->status = RES_CANCELLED;
    r->cancellationFee = fee;
    r->finalAmount = fee;

    if (fee > 0.0) {
        Payment p;
        generateNextPaymentId(p.paymentId, sizeof(p.paymentId));
        snprintf(p.reservationId, sizeof(p.reservationId), "%s", r->reservationId);
        snprintf(p.customerId, sizeof(p.customerId), "%s", r->customerId);
        p.customerCategory = custCat;
        p.roomCategory = r->roomCategory;
        snprintf(p.paymentType, sizeof(p.paymentType), "CANCELLATION_FEE");
        p.nights = 0;
        p.grossCharge = r->roomCharge;
        p.discountAmount = r->discountAmount;
        p.cancellationFee = fee;
        p.amountPaid = fee;
        snprintf(p.paymentDate, sizeof(p.paymentDate), "%s", cancelDateOnly);
        appendPaymentRecord(&p);
    }

    syncAllRoomStatuses();
    promoteWaitlistedReservations(freedCat);
    saveReservations();
    saveRooms();

    printf("\n[Success] Reservation %s has been CANCELLED.\n", r->reservationId);
    if (fee > 0.0) {
        printf("  Cancellation Fee Recorded : Rs. %.2f (appended to %s)\n", fee, FILE_PAYMENTS);
    }
}

void checkInCustomer(void) {
    printf("\n============================================================\n");
    printf("                     CHECK-IN CUSTOMER                      \n");
    printf("============================================================\n");

    char resId[20];
    readValidatedString("Enter Reservation ID for check-in: ", resId, sizeof(resId), 0);
    int idx = findReservationIndexById(resId);
    if (idx == -1) {
        printf("[Error] Reservation '%s' not found.\n", resId);
        return;
    }

    Reservation *r = &reservations[idx];
    if (r->status != RES_RESERVED) {
        printf("[Error] Cannot check in reservation %s (current status: %s).\n",
               r->reservationId, reservationStatusToStr(r->status));
        return;
    }

    int rIdx = findRoomIndexByNumber(r->roomNumber);
    if (rIdx == -1) {
        printf("[Error] Assigned room %d not found.\n", r->roomNumber);
        return;
    }
    if (rooms[rIdx].status == ROOM_STATUS_OCCUPIED) {
        printf("[Error] Room %d is currently occupied by another guest. Please check out "
               "the previous guest first.\n", r->roomNumber);
        return;
    }

    r->status = RES_CHECKED_IN;
    syncAllRoomStatuses();
    saveReservations();
    saveRooms();

    int custIdx = findCustomerIndexById(r->customerId);
    printf("\n[Success] Check-in completed!\n");
    printf("  Reservation ID : %s\n", r->reservationId);
    printf("  Customer       : %s (%s)\n",
           custIdx >= 0 ? customers[custIdx].name : "Unknown", r->customerId);
    printf("  Room Number    : %d (%s)\n", r->roomNumber, roomCategoryToStr(r->roomCategory));
    printf("  Check-in Date  : %s\n", r->checkInDate);
    printf("  Check-out Date : %s\n", r->checkOutDate);
    printf("  Room Status    : OCCUPIED\n");
}

void checkOutCustomer(void) {
    printf("\n============================================================\n");
    printf("                     CHECK-OUT CUSTOMER                     \n");
    printf("============================================================\n");

    char resId[20];
    readValidatedString("Enter Reservation ID for check-out: ", resId, sizeof(resId), 0);
    int idx = findReservationIndexById(resId);
    if (idx == -1) {
        printf("[Error] Reservation '%s' not found.\n", resId);
        return;
    }

    Reservation *r = &reservations[idx];
    if (r->status != RES_CHECKED_IN) {
        printf("[Error] Cannot check out reservation %s (current status: %s). "
               "Customer must be checked in first.\n",
               r->reservationId, reservationStatusToStr(r->status));
        return;
    }

    int custIdx = findCustomerIndexById(r->customerId);
    CustomerCategory custCat = (custIdx >= 0) ? customers[custIdx].category : CUST_GUEST;
    const char *custName = (custIdx >= 0) ? customers[custIdx].name : "Unknown";

    char actualCheckOut[12];
    printf("Scheduled Check-out Date: %s\n", r->checkOutDate);
    while (1) {
        readValidDate("Enter Actual Check-out Date (YYYY-MM-DD, Enter for scheduled): ",
                      actualCheckOut, sizeof(actualCheckOut), 1, r->checkOutDate);
        int diff = daysBetweenDates(r->checkInDate, actualCheckOut);
        if (diff < 0) {
            printf("[Error] Check-out date cannot be before check-in date (%s).\n",
                   r->checkInDate);
            continue;
        }
        /* If extending stay beyond scheduled check-out, ensure no overlap on the room */
        if (daysBetweenDates(r->checkOutDate, actualCheckOut) > 0 &&
            !isRoomAvailableForDates(r->roomNumber, r->checkInDate, actualCheckOut, idx)) {
            printf("[Error] Cannot extend stay to %s: Room %d has another reservation during "
                   "those dates.\n", actualCheckOut, r->roomNumber);
            continue;
        }
        break;
    }

    int nightsStayed = daysBetweenDates(r->checkInDate, actualCheckOut);
    if (nightsStayed == 0) {
        nightsStayed = 1; /* Minimum 1 night charge for same-day checkout */
    }

    double rate = getRoomCategoryRate(r->roomCategory);
    double grossCharge = rate * nightsStayed;
    double discountPct = getCustomerDiscountRate(custCat);
    double discountAmt = grossCharge * (discountPct / 100.0);
    double finalPayable = grossCharge - discountAmt;

    snprintf(r->checkOutDate, sizeof(r->checkOutDate), "%s", actualCheckOut);
    r->nights = nightsStayed;
    r->roomCharge = grossCharge;
    r->discountAmount = discountAmt;
    r->cancellationFee = 0.0;
    r->finalAmount = finalPayable;
    r->status = RES_CHECKED_OUT;

    Payment p;
    generateNextPaymentId(p.paymentId, sizeof(p.paymentId));
    snprintf(p.reservationId, sizeof(p.reservationId), "%s", r->reservationId);
    snprintf(p.customerId, sizeof(p.customerId), "%s", r->customerId);
    p.customerCategory = custCat;
    p.roomCategory = r->roomCategory;
    snprintf(p.paymentType, sizeof(p.paymentType), "CHECKOUT");
    p.nights = nightsStayed;
    p.grossCharge = grossCharge;
    p.discountAmount = discountAmt;
    p.cancellationFee = 0.0;
    p.amountPaid = finalPayable;
    snprintf(p.paymentDate, sizeof(p.paymentDate), "%s", actualCheckOut);

    appendPaymentRecord(&p);
    syncAllRoomStatuses();
    promoteWaitlistedReservations(r->roomCategory);
    saveReservations();
    saveRooms();

    printf("\n============================================================\n");
    printf("                     FINAL HOTEL INVOICE                    \n");
    printf("============================================================\n");
    printf("  Payment ID       : %s\n", p.paymentId);
    printf("  Reservation ID   : %s\n", r->reservationId);
    printf("  Customer         : %s (%s)\n", custName, r->customerId);
    printf("  Customer Tier    : %s (Discount: %.0f%%)\n",
           customerCategoryToStr(custCat), discountPct);
    printf("  Room             : %d (%s)\n", r->roomNumber, roomCategoryToStr(r->roomCategory));
    printf("  Check-in Date    : %s\n", r->checkInDate);
    printf("  Check-out Date   : %s\n", r->checkOutDate);
    printf("  Total Nights     : %d\n", r->nights);
    printf("------------------------------------------------------------\n");
    printf("  Rate per Night   : Rs. %12.2f\n", rate);
    printf("  Room Charge      : Rs. %12.2f\n", r->roomCharge);
    printf("  Discount (%2.0f%%)   : Rs. %12.2f\n", discountPct, -r->discountAmount);
    printf("  Cancellation Fee : Rs. %12.2f\n", r->cancellationFee);
    printf("------------------------------------------------------------\n");
    printf("  FINAL PAYABLE    : Rs. %12.2f\n", r->finalAmount);
    printf("============================================================\n");
    printf("[Success] Check-out complete. Payment appended to %s.\n", FILE_PAYMENTS);
}

void searchByReservationId(void) {
    char resId[20];
    readValidatedString("\nEnter Reservation ID: ", resId, sizeof(resId), 0);
    int idx = findReservationIndexById(resId);
    if (idx == -1) {
        printf("[Error] No reservation found with ID '%s'.\n", resId);
        return;
    }

    Reservation *r = &reservations[idx];
    int custIdx = findCustomerIndexById(r->customerId);

    printf("\n------------------------------------------------------------\n");
    printf("                    RESERVATION DETAILS                     \n");
    printf("------------------------------------------------------------\n");
    printf("  Reservation ID   : %s\n", r->reservationId);
    printf("  Status           : %s\n", reservationStatusToStr(r->status));
    printf("  Customer ID      : %s\n", r->customerId);
    if (custIdx >= 0) {
        printf("  Customer Name    : %s\n", customers[custIdx].name);
        printf("  Customer Tier    : %s\n", customerCategoryToStr(customers[custIdx].category));
        printf("  Phone            : %s\n", customers[custIdx].phone);
    }
    if (r->roomNumber > 0) {
        printf("  Room Number      : %d (%s)\n", r->roomNumber, roomCategoryToStr(r->roomCategory));
    } else {
        printf("  Room Number      : Unassigned / Waitlisted (%s)\n",
               roomCategoryToStr(r->roomCategory));
    }
    printf("  Check-in Date    : %s\n", r->checkInDate);
    printf("  Check-out Date   : %s\n", r->checkOutDate);
    printf("  Nights           : %d\n", r->nights);
    printf("  Room Charge      : Rs. %.2f\n", r->roomCharge);
    printf("  Discount         : Rs. %.2f\n", r->discountAmount);
    printf("  Cancellation Fee : Rs. %.2f\n", r->cancellationFee);
    printf("  Final Amount     : Rs. %.2f\n", r->finalAmount);
    printf("------------------------------------------------------------\n");
}

void displayCustomerReservationHistory(void) {
    char custId[20];
    readValidatedString("\nEnter Customer ID: ", custId, sizeof(custId), 0);
    int custIdx = findCustomerIndexById(custId);
    if (custIdx == -1) {
        printf("[Error] Customer '%s' not found.\n", custId);
        return;
    }

    Customer *c = &customers[custIdx];
    printf("\n==========================================================================================\n");
    printf("  RESERVATION HISTORY FOR: %s (%s | %s | Discount: %.0f%%)\n",
           c->name, c->customerId, customerCategoryToStr(c->category),
           getCustomerDiscountRate(c->category));
    printf("==========================================================================================\n");
    printf("%-9s | %-5s | %-10s | %-10s | %-10s | %-6s | %-12s | %-11s\n",
           "Res ID", "Room", "Category", "Check-in", "Check-out", "Nights", "Final (Rs.)", "Status");
    printf("------------------------------------------------------------------------------------------\n");

    int found = 0;
    double totalSpent = 0.0;
    for (int i = 0; i < reservationCount; i++) {
        if (strcmp(reservations[i].customerId, custId) != 0) continue;
        Reservation *r = &reservations[i];
        char roomStr[10];
        if (r->roomNumber > 0) snprintf(roomStr, sizeof(roomStr), "%d", r->roomNumber);
        else snprintf(roomStr, sizeof(roomStr), "WAIT");

        printf("%-9s | %-5s | %-10s | %-10s | %-10s | %6d | %12.2f | %-11s\n",
               r->reservationId, roomStr, roomCategoryToStr(r->roomCategory),
               r->checkInDate, r->checkOutDate, r->nights,
               r->finalAmount, reservationStatusToStr(r->status));
        if (r->status == RES_CHECKED_OUT || r->status == RES_CANCELLED) {
            totalSpent += r->finalAmount;
        }
        found++;
    }

    if (found == 0) {
        printf("  No reservations found for this customer.\n");
    }
    printf("------------------------------------------------------------------------------------------\n");
    printf("Total Reservations: %d | Active: %d/%d | Total Billed (Completed/Fees): Rs. %.2f\n",
           found, countActiveReservationsForCustomer(custId), MAX_ACTIVE_RESERVATIONS, totalSpent);
}

void displayAllReservations(void) {
    printf("\n==================================================================================================\n");
    printf("                                      ALL RESERVATIONS (%d)                                        \n",
           reservationCount);
    printf("==================================================================================================\n");
    if (reservationCount == 0) {
        printf("  No reservations recorded yet.\n");
        return;
    }
    printf("%-9s | %-8s | %-5s | %-10s | %-10s | %-10s | %-12s | %-11s\n",
           "Res ID", "Cust ID", "Room", "Category", "Check-in", "Check-out", "Final (Rs.)", "Status");
    printf("--------------------------------------------------------------------------------------------------\n");
    for (int i = 0; i < reservationCount; i++) {
        Reservation *r = &reservations[i];
        char roomStr[10];
        if (r->roomNumber > 0) snprintf(roomStr, sizeof(roomStr), "%d", r->roomNumber);
        else snprintf(roomStr, sizeof(roomStr), "WAIT");

        printf("%-9s | %-8s | %-5s | %-10s | %-10s | %-10s | %12.2f | %-11s\n",
               r->reservationId, r->customerId, roomStr,
               roomCategoryToStr(r->roomCategory),
               r->checkInDate, r->checkOutDate,
               r->finalAmount, reservationStatusToStr(r->status));
    }
    printf("--------------------------------------------------------------------------------------------------\n");
}

void displayAllCustomers(void) {
    printf("\n==========================================================================================\n");
    printf("                                 REGISTERED CUSTOMERS (%d)                                \n",
           customerCount);
    printf("==========================================================================================\n");
    if (customerCount == 0) {
        printf("  No customers registered yet.\n");
        return;
    }
    printf("%-10s | %-22s | %-14s | %-24s | %-10s\n",
           "Cust ID", "Name", "Phone", "Email", "Category");
    printf("------------------------------------------------------------------------------------------\n");
    for (int i = 0; i < customerCount; i++) {
        printf("%-10s | %-22s | %-14s | %-24s | %-10s\n",
               customers[i].customerId, customers[i].name,
               customers[i].phone, customers[i].email,
               customerCategoryToStr(customers[i].category));
    }
    printf("------------------------------------------------------------------------------------------\n");
}

void searchReservationMenu(void) {
    printf("\n============================================================\n");
    printf("             SEARCH RESERVATIONS & CUSTOMER HISTORY         \n");
    printf("============================================================\n");
    printf("  1. Search Reservation by Reservation ID\n");
    printf("  2. Display Customer Reservation History (by Customer ID)\n");
    printf("  3. List All Reservations\n");
    printf("  4. List All Registered Customers\n");
    printf("  5. Back to Main Menu\n");

    int choice = readIntInRange("Select Option (1-5): ", 1, 5);
    switch (choice) {
        case 1: searchByReservationId(); break;
        case 2: displayCustomerReservationHistory(); break;
        case 3: displayAllReservations(); break;
        case 4: displayAllCustomers(); break;
        case 5: break;
    }
}

void viewRoomStatistics(void) {
    syncAllRoomStatuses();

    int totalOccupied = 0, totalReserved = 0, totalAvailable = 0;
    int catOcc[4] = {0}, catRes[4] = {0}, catAvail[4] = {0};

    for (int i = 0; i < roomCount; i++) {
        int c = (int)rooms[i].category;
        if (rooms[i].status == ROOM_STATUS_OCCUPIED) {
            totalOccupied++;
            catOcc[c]++;
        } else if (rooms[i].status == ROOM_STATUS_RESERVED) {
            totalReserved++;
            catRes[c]++;
        } else {
            totalAvailable++;
            catAvail[c]++;
        }
    }

    int statusCounts[5] = {0};
    int custCatResCounts[4] = {0};
    for (int i = 0; i < reservationCount; i++) {
        statusCounts[reservations[i].status]++;
        int cIdx = findCustomerIndexById(reservations[i].customerId);
        if (cIdx >= 0) {
            custCatResCounts[customers[cIdx].category]++;
        }
    }

    printf("\n======================================================================\n");
    printf("                      HOTEL ROOM & BOOKING STATISTICS                 \n");
    printf("======================================================================\n");
    printf("  Total Rooms      : %d\n", roomCount);
    printf("  Occupied Rooms   : %d (%.1f%%)\n",
           totalOccupied, roomCount > 0 ? (totalOccupied * 100.0 / roomCount) : 0.0);
    printf("  Reserved Rooms   : %d (%.1f%%)\n",
           totalReserved, roomCount > 0 ? (totalReserved * 100.0 / roomCount) : 0.0);
    printf("  Available Rooms  : %d (%.1f%%)\n",
           totalAvailable, roomCount > 0 ? (totalAvailable * 100.0 / roomCount) : 0.0);

    printf("\nRoom Breakdown by Category:\n");
    printf("----------------------------------------------------------------------\n");
    printf("%-12s | %-6s | %-8s | %-8s | %-9s | %-12s\n",
           "Category", "Total", "Occupied", "Reserved", "Available", "Rate/Night");
    printf("----------------------------------------------------------------------\n");
    for (int c = 0; c < 4; c++) {
        printf("%-12s | %6d | %8d | %8d | %9d | Rs.%9.2f\n",
               roomCategoryToStr((RoomCategory)c),
               getRoomCategoryCapacity((RoomCategory)c),
               catOcc[c], catRes[c], catAvail[c],
               getRoomCategoryRate((RoomCategory)c));
    }
    printf("----------------------------------------------------------------------\n");

    printf("\nReservations by Status (Total: %d):\n", reservationCount);
    printf("  RESERVED    : %d\n", statusCounts[RES_RESERVED]);
    printf("  CHECKED_IN  : %d\n", statusCounts[RES_CHECKED_IN]);
    printf("  CHECKED_OUT : %d\n", statusCounts[RES_CHECKED_OUT]);
    printf("  CANCELLED   : %d\n", statusCounts[RES_CANCELLED]);
    printf("  WAITLISTED  : %d\n", statusCounts[RES_WAITLISTED]);

    printf("\nReservations by Customer Category:\n");
    printf("----------------------------------------------------------------------\n");
    printf("%-14s | %-10s | %-14s\n", "Customer Tier", "Discount", "Reservations");
    printf("----------------------------------------------------------------------\n");
    for (int c = 0; c < 4; c++) {
        printf("%-14s | %8.0f%%  | %14d\n",
               customerCategoryToStr((CustomerCategory)c),
               getCustomerDiscountRate((CustomerCategory)c),
               custCatResCounts[c]);
    }
    printf("----------------------------------------------------------------------\n");
}

void viewRevenueReport(void) {
    double totalRevenue = 0.0;
    double checkoutRevenue = 0.0;
    double cancelFeeRevenue = 0.0;
    double totalDiscounts = 0.0;
    int totalNightsSold = 0;
    int completedCheckouts = 0;

    double revByCustCat[4] = {0.0};
    double revByRoomCat[4] = {0.0};
    int resByCustCat[4] = {0};

    for (int i = 0; i < reservationCount; i++) {
        int cIdx = findCustomerIndexById(reservations[i].customerId);
        if (cIdx >= 0) {
            resByCustCat[customers[cIdx].category]++;
        }
    }

    for (int i = 0; i < paymentCount; i++) {
        Payment *p = &payments[i];
        totalRevenue += p->amountPaid;
        revByCustCat[p->customerCategory] += p->amountPaid;
        revByRoomCat[p->roomCategory] += p->amountPaid;

        if (strcmp(p->paymentType, "CHECKOUT") == 0) {
            checkoutRevenue += p->amountPaid;
            totalDiscounts += p->discountAmount;
            totalNightsSold += p->nights;
            completedCheckouts++;
        } else {
            cancelFeeRevenue += p->cancellationFee;
        }
    }

    printf("\n==========================================================================\n");
    printf("                       HOTEL REVENUE & PAYMENT REPORT                     \n");
    printf("==========================================================================\n");
    printf("  Total Revenue (All Time)  : Rs. %12.2f\n", totalRevenue);
    printf("    - Checkout Revenue      : Rs. %12.2f (%d completed stays, %d nights)\n",
           checkoutRevenue, completedCheckouts, totalNightsSold);
    printf("    - Cancellation Fees     : Rs. %12.2f\n", cancelFeeRevenue);
    printf("  Total Discounts Granted   : Rs. %12.2f\n", totalDiscounts);
    printf("  Total Payment Records     : %d\n", paymentCount);

    printf("\nRevenue & Bookings by Customer Category:\n");
    printf("--------------------------------------------------------------------------\n");
    printf("%-14s | %-14s | %-18s\n", "Customer Tier", "Reservations", "Revenue (Rs.)");
    printf("--------------------------------------------------------------------------\n");
    for (int c = 0; c < 4; c++) {
        printf("%-14s | %14d | Rs. %14.2f\n",
               customerCategoryToStr((CustomerCategory)c),
               resByCustCat[c], revByCustCat[c]);
    }
    printf("--------------------------------------------------------------------------\n");

    printf("\nRevenue by Room Category:\n");
    printf("--------------------------------------------------------------------------\n");
    printf("%-14s | %-18s\n", "Room Category", "Revenue (Rs.)");
    printf("--------------------------------------------------------------------------\n");
    for (int c = 0; c < 4; c++) {
        printf("%-14s | Rs. %14.2f\n",
               roomCategoryToStr((RoomCategory)c), revByRoomCat[c]);
    }
    printf("--------------------------------------------------------------------------\n");

    if (paymentCount > 0) {
        printf("\nPayment Transaction History (%s):\n", FILE_PAYMENTS);
        printf("------------------------------------------------------------------------------------------\n");
        printf("%-8s | %-8s | %-7s | %-10s | %-16s | %-12s | %-10s\n",
               "Pay ID", "Res ID", "Cust ID", "Tier", "Type", "Paid (Rs.)", "Date");
        printf("------------------------------------------------------------------------------------------\n");
        for (int i = 0; i < paymentCount; i++) {
            Payment *p = &payments[i];
            printf("%-8s | %-8s | %-7s | %-10s | %-16s | %12.2f | %-10s\n",
                   p->paymentId, p->reservationId, p->customerId,
                   customerCategoryToStr(p->customerCategory),
                   p->paymentType, p->amountPaid, p->paymentDate);
        }
        printf("------------------------------------------------------------------------------------------\n");
    }
}

void displayMainMenu(void) {
    printf("\nHOTEL MANAGEMENT SYSTEM\n");
    printf("=======================\n\n");
    printf("1. Register Customer\n");
    printf("2. Check Room Availability\n");
    printf("3. Make Reservation\n");
    printf("4. Cancel Reservation\n");
    printf("5. Check-in Customer\n");
    printf("6. Check-out Customer\n");
    printf("7. Search Reservation\n");
    printf("8. View Room Statistics\n");
    printf("9. View Revenue Report\n");
    printf("10. Exit\n");
}

/* ============================================================================
 * 11. MAIN FUNCTION
 * ============================================================================ */

int main(void) {
    loadAllData();

    printf("============================================================\n");
    printf("      WELCOME TO HOTEL RESERVATION & MANAGEMENT SYSTEM      \n");
    printf("============================================================\n");
    printf("Restored Data -> Rooms: %d | Customers: %d | Reservations: %d | Payments: %d\n",
           roomCount, customerCount, reservationCount, paymentCount);

    int choice;
    do {
        displayMainMenu();
        choice = readIntInRange("\nEnter your choice (1-10): ", 1, 10);

        switch (choice) {
            case 1:  registerCustomer();      break;
            case 2:  checkRoomAvailability(); break;
            case 3:  makeReservation();       break;
            case 4:  cancelReservation();     break;
            case 5:  checkInCustomer();       break;
            case 6:  checkOutCustomer();      break;
            case 7:  searchReservationMenu(); break;
            case 8:  viewRoomStatistics();    break;
            case 9:  viewRevenueReport();     break;
            case 10:
                saveAllStateData();
                printf("\n[Success] All records saved safely. Historical payments preserved in %s.\n",
                       FILE_PAYMENTS);
                printf("Goodbye!\n");
                break;
        }
    } while (choice != 10);

    return 0;
}
