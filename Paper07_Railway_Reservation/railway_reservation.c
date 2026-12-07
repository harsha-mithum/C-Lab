/*
 * ============================================================================
 * Paper 07 - Railway Ticket Reservation System
 * C Programming Final Practical Examination
 * ============================================================================
 * Features:
 *   - 5 Train Categories with Fixed Seat Capacities & Ticket Prices:
 *       Express    (100 seats, Rs. 1,500)
 *       Intercity  (150 seats, Rs. 2,000)
 *       Normal     (200 seats, Rs.   800)
 *       Night Mail (120 seats, Rs. 1,200)
 *       Luxury     ( 80 seats, Rs. 3,000)
 *   - 5 Passenger Categories with Priority Order & Discounts:
 *       Disabled       (Priority 1, 50% discount)
 *       VIP            (Priority 2, 25% discount)
 *       Senior Citizen (Priority 3, 20% discount)
 *       Regular        (Priority 4,  0% discount)
 *       Student        (Priority 5, 10% discount)
 *     Priority Order: Disabled > VIP > Senior Citizen > Regular > Student
 *   - Business Rules:
 *       * A seat cannot be reserved twice for the same train journey
 *       * Each train has a fixed seat capacity
 *       * Disabled passengers receive dedicated priority accessible seating
 *         (first 10% of seats, auto-allocated or relocated if needed)
 *       * When all seats are occupied, new bookings enter a priority waiting
 *         list ordered by Disabled > VIP > Senior Citizen > Regular > Student
 *       * Cancelled seats are released immediately and automatically allocated
 *         to the highest-priority waitlisted passenger for that journey
 *       * A passenger cannot reserve the same journey schedule twice
 *   - Full Text File Persistence:
 *       passengers.txt     (state file, atomic temp-file rewrite)
 *       trains.txt         (state file, atomic temp-file rewrite)
 *       schedules.txt      (state file, atomic temp-file rewrite)
 *       tickets.txt        (active reservations, atomic temp-file rewrite)
 *       ticket_history.txt (append-only cancelled/completed log via "a" mode)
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

#define MAX_PASSENGERS 1000
#define MAX_TRAINS 200
#define MAX_SCHEDULES 500
#define MAX_TICKETS 5000
#define MAX_HISTORY 5000

#define NUM_TRAIN_TYPES 5
#define NUM_PASSENGER_CATEGORIES 5

/* Fixed Seat Capacities per Train Type (Part A) */
#define CAP_EXPRESS 100
#define CAP_INTERCITY 150
#define CAP_NORMAL 200
#define CAP_NIGHT_MAIL 120
#define CAP_LUXURY 80
#define MAX_SEATS_PER_TRAIN 200

/* Ticket Prices per Train Type in Rs. (Part A) */
#define PRICE_EXPRESS 1500.0
#define PRICE_INTERCITY 2000.0
#define PRICE_NORMAL 800.0
#define PRICE_NIGHT_MAIL 1200.0
#define PRICE_LUXURY 3000.0

/* Passenger Category Discounts in % (Part A) */
#define DISCOUNT_DISABLED 50.0
#define DISCOUNT_VIP 25.0
#define DISCOUNT_SENIOR_CITIZEN 20.0
#define DISCOUNT_REGULAR 0.0
#define DISCOUNT_STUDENT 10.0

/* Priority Seating Zone Percentage (first 10% of seats reserved for Disabled) */
#define PRIORITY_SEAT_PERCENT 10

/* Text Data File Names (Part D) */
#define FILE_PASSENGERS "passengers.txt"
#define FILE_TRAINS "trains.txt"
#define FILE_SCHEDULES "schedules.txt"
#define FILE_TICKETS "tickets.txt"
#define FILE_TICKET_HISTORY "ticket_history.txt"

#define LINE_BUF_SIZE 1024

/* ============================================================================
 * 2. ENUMERATIONS & STRUCTURES
 * ============================================================================ */

typedef enum {
    TRAIN_EXPRESS = 0,
    TRAIN_INTERCITY = 1,
    TRAIN_NORMAL = 2,
    TRAIN_NIGHT_MAIL = 3,
    TRAIN_LUXURY = 4
} TrainType;

typedef enum {
    PASS_DISABLED = 0,       /* Priority 0 (Highest), 50% discount */
    PASS_VIP = 1,            /* Priority 1,           25% discount */
    PASS_SENIOR_CITIZEN = 2, /* Priority 2,           20% discount */
    PASS_REGULAR = 3,        /* Priority 3,            0% discount */
    PASS_STUDENT = 4         /* Priority 4 (Lowest),  10% discount */
} PassengerCategory;

typedef enum {
    SCHED_ACTIVE = 0,
    SCHED_COMPLETED = 1
} ScheduleStatus;

typedef enum {
    TKT_CONFIRMED = 0,
    TKT_WAITLISTED = 1,
    TKT_CANCELLED = 2,
    TKT_COMPLETED = 3
} TicketStatus;

typedef enum {
    ZONE_NONE = 0,
    ZONE_PRIORITY = 1,
    ZONE_GENERAL = 2
} SeatZone;

typedef struct {
    char passengerId[20];
    char name[60];
    int age;
    char phone[25];
    PassengerCategory category;
} Passenger;

typedef struct {
    char trainId[20];
    char trainName[60];
    TrainType type;
    int seatCapacity;
    double ticketPrice;
} Train;

typedef struct {
    char scheduleId[20];
    char trainId[20];
    char source[50];
    char destination[50];
    char travelDate[12];    /* YYYY-MM-DD */
    char departureTime[8];  /* HH:MM (24-hour) */
    char arrivalTime[8];    /* HH:MM (24-hour) */
    ScheduleStatus status;
} Schedule;

typedef struct {
    char ticketId[20];
    char scheduleId[20];
    char trainId[20];
    char passengerId[20];
    PassengerCategory passengerCategory;
    int priorityRank; /* 0=Disabled, 1=VIP, 2=Senior Citizen, 3=Regular, 4=Student */
    int seatNumber;   /* 1..seatCapacity if CONFIRMED, 0 if WAITLISTED */
    SeatZone seatZone;
    char bookingDate[12]; /* YYYY-MM-DD */
    double basePrice;
    double discountRate;
    double discountAmount;
    double finalAmount;
    TicketStatus status; /* TKT_CONFIRMED or TKT_WAITLISTED */
    int waitlistOrder;   /* 0 if CONFIRMED, monotonic sequence if WAITLISTED */
} Ticket;

typedef struct {
    char ticketId[20];
    char scheduleId[20];
    char trainId[20];
    char passengerId[20];
    PassengerCategory passengerCategory;
    int priorityRank;
    int seatNumber;
    SeatZone seatZone;
    char bookingDate[12];
    char archiveDate[12];
    double basePrice;
    double discountRate;
    double discountAmount;
    double finalAmount;
    TicketStatus finalStatus; /* TKT_CANCELLED or TKT_COMPLETED */
    char remarks[120];
} TicketHistory;

/* ============================================================================
 * 3. GLOBAL STATE ARRAYS
 * ============================================================================ */

static Passenger passengers[MAX_PASSENGERS];
static int passengerCount = 0;

static Train trains[MAX_TRAINS];
static int trainCount = 0;

static Schedule schedules[MAX_SCHEDULES];
static int scheduleCount = 0;

static Ticket tickets[MAX_TICKETS];
static int ticketCount = 0;

static TicketHistory ticketHistory[MAX_HISTORY];
static int historyCount = 0;

static int nextPassengerSeq = 1;
static int nextTrainSeq = 1;
static int nextScheduleSeq = 1;
static int nextTicketSeq = 1;
static int nextWaitlistSeq = 1;

/* ============================================================================
 * 4. FUNCTION DECLARATIONS
 * ============================================================================ */

/* Conversion & Configuration Helpers */
const char *trainTypeToStr(TrainType type);
int strToTrainType(const char *str, TrainType *out);
int getTrainTypeCapacity(TrainType type);
double getTrainTypePrice(TrainType type);
int getPrioritySeatCount(int seatCapacity);

const char *passengerCategoryToStr(PassengerCategory cat);
int strToPassengerCategory(const char *str, PassengerCategory *out);
double getPassengerDiscountRate(PassengerCategory cat);
int getPassengerPriorityRank(PassengerCategory cat);

const char *scheduleStatusToStr(ScheduleStatus status);
int strToScheduleStatus(const char *str, ScheduleStatus *out);

const char *ticketStatusToStr(TicketStatus status);
int strToTicketStatus(const char *str, TicketStatus *out);

const char *seatZoneToStr(SeatZone zone);
int strToSeatZone(const char *str, SeatZone *out);

/* String, Date, Time & Parsing Utilities */
void safeCopyStr(char *dst, size_t dstSize, const char *src);
void trimWhitespace(char *str);
int equalsIgnoreCase(const char *a, const char *b);
int containsIgnoreCase(const char *haystack, const char *needle);
int splitPipeFields(char *line, char *fields[], int maxFields);
int extractSequenceNumber(const char *id, const char *prefix);
void getCurrentDateStr(char *buf, size_t size);
int isLeapYear(int year);
int daysInMonth(int year, int month);
int parseDate(const char *str, int *y, int *m, int *d);
int parseTimeSlot(const char *str, int *hh, int *mm);
int timeSlotToMinutes(const char *str);

/* Safe Console Input Utilities */
int readLine(const char *prompt, char *buf, size_t size);
int readIntInRange(const char *prompt, int minVal, int maxVal);
int readValidatedString(const char *prompt, char *buf, size_t size,
                        int allowEmpty, int maxLen);
int readValidatedPhone(const char *prompt, char *buf, size_t size);
int readValidDate(const char *prompt, char *buf, size_t size,
                  const char *defaultDate);
int readValidTimeSlot(const char *prompt, char *buf, size_t size);
int readYesNo(const char *prompt);
void pressEnterToContinue(void);

/* Lookup & Business Rule Helpers */
int findPassengerById(const char *passengerId);
int findTrainById(const char *trainId);
int findScheduleById(const char *scheduleId);
int findActiveTicketById(const char *ticketId);
int findHistoryTicketById(const char *ticketId);
int findPassengerTicketOnSchedule(const char *passengerId, const char *scheduleId);
int findTicketBySeat(const char *scheduleId, int seatNumber);
int countConfirmedSeats(const char *scheduleId);
int countWaitlistedPassengers(const char *scheduleId);
int countFreePrioritySeats(const char *scheduleId, int seatCapacity);
int countFreeGeneralSeats(const char *scheduleId, int seatCapacity);
int findFirstFreeSeatInRange(const char *scheduleId, int startSeat, int endSeat);
int relocateNonDisabledFromPrioritySeat(const char *scheduleId, int seatCapacity);
int allocateSeatForPassenger(const char *scheduleId, int seatCapacity,
                             PassengerCategory category, int requestedSeat,
                             int *allocatedSeat, SeatZone *allocatedZone,
                             char *errorMsg, size_t errorMsgSize);
int promoteHighestPriorityWaitlist(const char *scheduleId, int freedSeat);

/* File Loading & Saving Functions */
int writeFileHeaderIfEmpty(const char *filename, const char *header);
void loadPassengers(void);
void loadTrains(void);
void loadSchedules(void);
void loadTickets(void);
void loadTicketHistory(void);
void loadAllData(void);

int savePassengers(void);
int saveTrains(void);
int saveSchedules(void);
int saveTickets(void);
int appendTicketHistory(const TicketHistory *rec);
void saveAllStateData(void);

/* Display Helpers */
void displayTrainConfigTable(void);
void displayPassengerCategoryTable(void);
void displayAllSchedulesBrief(int activeOnly);
void displaySeatMap(const Schedule *sched, const Train *train);
void printFormattedTicket(const Ticket *tkt);
void printFormattedHistoryTicket(const TicketHistory *hist);

/* Core Menu Operations (Options 1-10) */
void registerPassenger(void);
void addTrainAndScheduleMenu(void);
void addNewTrain(void);
void addNewSchedule(const char *preselectedTrainId);
void listAllTrainsAndSchedules(void);
void searchTrains(void);
void checkSeatAvailability(void);
void reserveTicket(void);
void cancelTicket(void);
void viewTicketMenu(void);
void completeScheduleJourney(void);
void viewWaitingList(void);
void viewRevenueStatistics(void);
void displayMainMenu(void);

/* ============================================================================
 * 5. CONVERSION & CONFIGURATION HELPERS
 * ============================================================================ */

const char *trainTypeToStr(TrainType type) {
    switch (type) {
        case TRAIN_EXPRESS:
            return "Express";
        case TRAIN_INTERCITY:
            return "Intercity";
        case TRAIN_NORMAL:
            return "Normal";
        case TRAIN_NIGHT_MAIL:
            return "Night Mail";
        case TRAIN_LUXURY:
            return "Luxury";
        default:
            return "Unknown";
    }
}

int strToTrainType(const char *str, TrainType *out) {
    if (equalsIgnoreCase(str, "Express")) {
        *out = TRAIN_EXPRESS;
        return 1;
    }
    if (equalsIgnoreCase(str, "Intercity")) {
        *out = TRAIN_INTERCITY;
        return 1;
    }
    if (equalsIgnoreCase(str, "Normal")) {
        *out = TRAIN_NORMAL;
        return 1;
    }
    if (equalsIgnoreCase(str, "Night Mail")) {
        *out = TRAIN_NIGHT_MAIL;
        return 1;
    }
    if (equalsIgnoreCase(str, "Luxury")) {
        *out = TRAIN_LUXURY;
        return 1;
    }
    return 0;
}

int getTrainTypeCapacity(TrainType type) {
    switch (type) {
        case TRAIN_EXPRESS:
            return CAP_EXPRESS;
        case TRAIN_INTERCITY:
            return CAP_INTERCITY;
        case TRAIN_NORMAL:
            return CAP_NORMAL;
        case TRAIN_NIGHT_MAIL:
            return CAP_NIGHT_MAIL;
        case TRAIN_LUXURY:
            return CAP_LUXURY;
        default:
            return CAP_NORMAL;
    }
}

double getTrainTypePrice(TrainType type) {
    switch (type) {
        case TRAIN_EXPRESS:
            return PRICE_EXPRESS;
        case TRAIN_INTERCITY:
            return PRICE_INTERCITY;
        case TRAIN_NORMAL:
            return PRICE_NORMAL;
        case TRAIN_NIGHT_MAIL:
            return PRICE_NIGHT_MAIL;
        case TRAIN_LUXURY:
            return PRICE_LUXURY;
        default:
            return PRICE_NORMAL;
    }
}

int getPrioritySeatCount(int seatCapacity) {
    int count = (seatCapacity * PRIORITY_SEAT_PERCENT) / 100;
    if (count < 1 && seatCapacity > 0) {
        count = 1;
    }
    if (count > seatCapacity) {
        count = seatCapacity;
    }
    return count;
}

const char *passengerCategoryToStr(PassengerCategory cat) {
    switch (cat) {
        case PASS_DISABLED:
            return "Disabled";
        case PASS_VIP:
            return "VIP";
        case PASS_SENIOR_CITIZEN:
            return "Senior Citizen";
        case PASS_REGULAR:
            return "Regular";
        case PASS_STUDENT:
            return "Student";
        default:
            return "Unknown";
    }
}

int strToPassengerCategory(const char *str, PassengerCategory *out) {
    if (equalsIgnoreCase(str, "Disabled")) {
        *out = PASS_DISABLED;
        return 1;
    }
    if (equalsIgnoreCase(str, "VIP")) {
        *out = PASS_VIP;
        return 1;
    }
    if (equalsIgnoreCase(str, "Senior Citizen")) {
        *out = PASS_SENIOR_CITIZEN;
        return 1;
    }
    if (equalsIgnoreCase(str, "Regular")) {
        *out = PASS_REGULAR;
        return 1;
    }
    if (equalsIgnoreCase(str, "Student")) {
        *out = PASS_STUDENT;
        return 1;
    }
    return 0;
}

double getPassengerDiscountRate(PassengerCategory cat) {
    switch (cat) {
        case PASS_DISABLED:
            return DISCOUNT_DISABLED;
        case PASS_VIP:
            return DISCOUNT_VIP;
        case PASS_SENIOR_CITIZEN:
            return DISCOUNT_SENIOR_CITIZEN;
        case PASS_REGULAR:
            return DISCOUNT_REGULAR;
        case PASS_STUDENT:
            return DISCOUNT_STUDENT;
        default:
            return 0.0;
    }
}

int getPassengerPriorityRank(PassengerCategory cat) {
    return (int)cat; /* 0=Disabled < 1=VIP < 2=Senior Citizen < 3=Regular < 4=Student */
}

const char *scheduleStatusToStr(ScheduleStatus status) {
    switch (status) {
        case SCHED_ACTIVE:
            return "ACTIVE";
        case SCHED_COMPLETED:
            return "COMPLETED";
        default:
            return "UNKNOWN";
    }
}

int strToScheduleStatus(const char *str, ScheduleStatus *out) {
    if (equalsIgnoreCase(str, "ACTIVE")) {
        *out = SCHED_ACTIVE;
        return 1;
    }
    if (equalsIgnoreCase(str, "COMPLETED")) {
        *out = SCHED_COMPLETED;
        return 1;
    }
    return 0;
}

const char *ticketStatusToStr(TicketStatus status) {
    switch (status) {
        case TKT_CONFIRMED:
            return "CONFIRMED";
        case TKT_WAITLISTED:
            return "WAITLISTED";
        case TKT_CANCELLED:
            return "CANCELLED";
        case TKT_COMPLETED:
            return "COMPLETED";
        default:
            return "UNKNOWN";
    }
}

int strToTicketStatus(const char *str, TicketStatus *out) {
    if (equalsIgnoreCase(str, "CONFIRMED")) {
        *out = TKT_CONFIRMED;
        return 1;
    }
    if (equalsIgnoreCase(str, "WAITLISTED")) {
        *out = TKT_WAITLISTED;
        return 1;
    }
    if (equalsIgnoreCase(str, "CANCELLED")) {
        *out = TKT_CANCELLED;
        return 1;
    }
    if (equalsIgnoreCase(str, "COMPLETED")) {
        *out = TKT_COMPLETED;
        return 1;
    }
    return 0;
}

const char *seatZoneToStr(SeatZone zone) {
    switch (zone) {
        case ZONE_PRIORITY:
            return "PRIORITY";
        case ZONE_GENERAL:
            return "GENERAL";
        case ZONE_NONE:
        default:
            return "NONE";
    }
}

int strToSeatZone(const char *str, SeatZone *out) {
    if (equalsIgnoreCase(str, "PRIORITY")) {
        *out = ZONE_PRIORITY;
        return 1;
    }
    if (equalsIgnoreCase(str, "GENERAL")) {
        *out = ZONE_GENERAL;
        return 1;
    }
    if (equalsIgnoreCase(str, "NONE")) {
        *out = ZONE_NONE;
        return 1;
    }
    return 0;
}

/* ============================================================================
 * 6. STRING, DATE, TIME & PARSING UTILITIES
 * ============================================================================ */

void safeCopyStr(char *dst, size_t dstSize, const char *src) {
    if (dst == NULL || dstSize == 0) {
        return;
    }
    if (src == NULL) {
        dst[0] = '\0';
        return;
    }
    size_t len = strlen(src);
    if (len >= dstSize) {
        len = dstSize - 1;
    }
    memcpy(dst, src, len);
    dst[len] = '\0';
}

void trimWhitespace(char *str) {
    if (str == NULL) {
        return;
    }
    size_t len = strlen(str);
    while (len > 0 && isspace((unsigned char)str[len - 1])) {
        str[--len] = '\0';
    }
    size_t start = 0;
    while (str[start] != '\0' && isspace((unsigned char)str[start])) {
        start++;
    }
    if (start > 0) {
        memmove(str, str + start, strlen(str + start) + 1);
    }
}

int equalsIgnoreCase(const char *a, const char *b) {
    if (a == NULL || b == NULL) {
        return 0;
    }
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
    if (haystack == NULL || needle == NULL) {
        return 0;
    }
    if (*needle == '\0') {
        return 1;
    }
    size_t needleLen = strlen(needle);
    for (size_t i = 0; haystack[i] != '\0'; i++) {
        size_t j = 0;
        while (j < needleLen && haystack[i + j] != '\0' &&
               tolower((unsigned char)haystack[i + j]) ==
                   tolower((unsigned char)needle[j])) {
            j++;
        }
        if (j == needleLen) {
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
        char *pipe = strchr(p, '|');
        if (pipe == NULL) {
            break;
        }
        *pipe = '\0';
        p = pipe + 1;
    }
    for (int i = 0; i < count; i++) {
        trimWhitespace(fields[i]);
    }
    return count;
}

int extractSequenceNumber(const char *id, const char *prefix) {
    size_t prefixLen = strlen(prefix);
    if (strlen(id) <= prefixLen) {
        return 0;
    }
    for (size_t i = 0; i < prefixLen; i++) {
        if (tolower((unsigned char)id[i]) != tolower((unsigned char)prefix[i])) {
            return 0;
        }
    }
    const char *numPart = id + prefixLen;
    for (size_t i = 0; numPart[i] != '\0'; i++) {
        if (!isdigit((unsigned char)numPart[i])) {
            return 0;
        }
    }
    return atoi(numPart);
}

void getCurrentDateStr(char *buf, size_t size) {
    time_t now = time(NULL);
    struct tm *tmInfo = localtime(&now);
    if (tmInfo != NULL) {
        snprintf(buf, size, "%04d-%02d-%02d", tmInfo->tm_year + 1900,
                 tmInfo->tm_mon + 1, tmInfo->tm_mday);
    } else {
        safeCopyStr(buf, size, "2026-01-01");
    }
}

int isLeapYear(int year) {
    return (year % 4 == 0 && year % 100 != 0) || (year % 400 == 0);
}

int daysInMonth(int year, int month) {
    static const int days[12] = {31, 28, 31, 30, 31, 30,
                                 31, 31, 30, 31, 30, 31};
    if (month < 1 || month > 12) {
        return 0;
    }
    if (month == 2 && isLeapYear(year)) {
        return 29;
    }
    return days[month - 1];
}

int parseDate(const char *str, int *y, int *m, int *d) {
    if (str == NULL || strlen(str) != 10) {
        return 0;
    }
    if (str[4] != '-' || str[7] != '-') {
        return 0;
    }
    for (int i = 0; i < 10; i++) {
        if (i == 4 || i == 7) {
            continue;
        }
        if (!isdigit((unsigned char)str[i])) {
            return 0;
        }
    }
    int year = (str[0] - '0') * 1000 + (str[1] - '0') * 100 +
               (str[2] - '0') * 10 + (str[3] - '0');
    int month = (str[5] - '0') * 10 + (str[6] - '0');
    int day = (str[8] - '0') * 10 + (str[9] - '0');

    if (year < 2000 || year > 2100) {
        return 0;
    }
    if (month < 1 || month > 12) {
        return 0;
    }
    int maxDay = daysInMonth(year, month);
    if (day < 1 || day > maxDay) {
        return 0;
    }

    if (y != NULL) {
        *y = year;
    }
    if (m != NULL) {
        *m = month;
    }
    if (d != NULL) {
        *d = day;
    }
    return 1;
}

int parseTimeSlot(const char *str, int *hh, int *mm) {
    if (str == NULL || strlen(str) != 5) {
        return 0;
    }
    if (str[2] != ':') {
        return 0;
    }
    if (!isdigit((unsigned char)str[0]) || !isdigit((unsigned char)str[1]) ||
        !isdigit((unsigned char)str[3]) || !isdigit((unsigned char)str[4])) {
        return 0;
    }
    int hour = (str[0] - '0') * 10 + (str[1] - '0');
    int minute = (str[3] - '0') * 10 + (str[4] - '0');
    if (hour < 0 || hour > 23 || minute < 0 || minute > 59) {
        return 0;
    }
    if (hh != NULL) {
        *hh = hour;
    }
    if (mm != NULL) {
        *mm = minute;
    }
    return 1;
}

int timeSlotToMinutes(const char *str) {
    int hh = 0;
    int mm = 0;
    if (!parseTimeSlot(str, &hh, &mm)) {
        return -1;
    }
    return hh * 60 + mm;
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
    } else if (len == size - 1) {
        int ch;
        while ((ch = getchar()) != '\n' && ch != EOF) {
            /* discard remaining overflow characters */
        }
    }
    trimWhitespace(buf);
    return 1;
}

int readIntInRange(const char *prompt, int minVal, int maxVal) {
    char buf[128];
    while (1) {
        if (!readLine(prompt, buf, sizeof(buf))) {
            return -1;
        }
        if (buf[0] == '\0') {
            printf("  [Error] Input cannot be empty. Enter a number between %d and %d.\n",
                   minVal, maxVal);
            continue;
        }
        char *endPtr = NULL;
        long val = strtol(buf, &endPtr, 10);
        if (endPtr == buf || *endPtr != '\0') {
            printf("  [Error] Invalid integer '%s'. Please enter digits only.\n", buf);
            continue;
        }
        if (val < minVal || val > maxVal) {
            printf("  [Error] Value must be between %d and %d.\n", minVal, maxVal);
            continue;
        }
        return (int)val;
    }
}

int readValidatedString(const char *prompt, char *buf, size_t size,
                        int allowEmpty, int maxLen) {
    char temp[LINE_BUF_SIZE];
    while (1) {
        if (!readLine(prompt, temp, sizeof(temp))) {
            return 0;
        }
        if (!allowEmpty && temp[0] == '\0') {
            printf("  [Error] This field cannot be empty.\n");
            continue;
        }
        if (strchr(temp, '|') != NULL) {
            printf("  [Error] Character '|' is reserved for file storage and not allowed.\n");
            continue;
        }
        if ((int)strlen(temp) > maxLen || strlen(temp) >= size) {
            printf("  [Error] Input is too long (maximum %d characters).\n", maxLen);
            continue;
        }
        safeCopyStr(buf, size, temp);
        return 1;
    }
}

int readValidatedPhone(const char *prompt, char *buf, size_t size) {
    char temp[64];
    while (1) {
        if (!readLine(prompt, temp, sizeof(temp))) {
            return 0;
        }
        int digits = 0;
        int valid = 1;
        for (size_t i = 0; temp[i] != '\0'; i++) {
            unsigned char c = (unsigned char)temp[i];
            if (isdigit(c)) {
                digits++;
            } else if (c != '+' && c != '-' && c != ' ') {
                valid = 0;
                break;
            }
        }
        if (!valid || digits < 7 || digits > 15 || strlen(temp) >= size) {
            printf("  [Error] Enter a valid phone number (7-15 digits, optional +, -, space).\n");
            continue;
        }
        safeCopyStr(buf, size, temp);
        return 1;
    }
}

int readValidDate(const char *prompt, char *buf, size_t size,
                  const char *defaultDate) {
    char temp[64];
    while (1) {
        if (!readLine(prompt, temp, sizeof(temp))) {
            return 0;
        }
        if (temp[0] == '\0' && defaultDate != NULL) {
            safeCopyStr(buf, size, defaultDate);
            return 1;
        }
        if (!parseDate(temp, NULL, NULL, NULL)) {
            printf("  [Error] Invalid date '%s'. Use YYYY-MM-DD (e.g., 2026-12-15).\n",
                   temp);
            continue;
        }
        safeCopyStr(buf, size, temp);
        return 1;
    }
}

int readValidTimeSlot(const char *prompt, char *buf, size_t size) {
    char temp[64];
    while (1) {
        if (!readLine(prompt, temp, sizeof(temp))) {
            return 0;
        }
        if (!parseTimeSlot(temp, NULL, NULL)) {
            printf("  [Error] Invalid time '%s'. Use 24-hour HH:MM (e.g., 08:30 or 20:15).\n",
                   temp);
            continue;
        }
        safeCopyStr(buf, size, temp);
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

void pressEnterToContinue(void) {
    char dummy[16];
    printf("\nPress Enter to return to the menu...");
    fflush(stdout);
    (void)fgets(dummy, sizeof(dummy), stdin);
}

/* ============================================================================
 * 8. LOOKUP & BUSINESS RULE HELPERS
 * ============================================================================ */

int findPassengerById(const char *passengerId) {
    for (int i = 0; i < passengerCount; i++) {
        if (equalsIgnoreCase(passengers[i].passengerId, passengerId)) {
            return i;
        }
    }
    return -1;
}

int findTrainById(const char *trainId) {
    for (int i = 0; i < trainCount; i++) {
        if (equalsIgnoreCase(trains[i].trainId, trainId)) {
            return i;
        }
    }
    return -1;
}

int findScheduleById(const char *scheduleId) {
    for (int i = 0; i < scheduleCount; i++) {
        if (equalsIgnoreCase(schedules[i].scheduleId, scheduleId)) {
            return i;
        }
    }
    return -1;
}

int findActiveTicketById(const char *ticketId) {
    for (int i = 0; i < ticketCount; i++) {
        if (equalsIgnoreCase(tickets[i].ticketId, ticketId)) {
            return i;
        }
    }
    return -1;
}

int findHistoryTicketById(const char *ticketId) {
    for (int i = 0; i < historyCount; i++) {
        if (equalsIgnoreCase(ticketHistory[i].ticketId, ticketId)) {
            return i;
        }
    }
    return -1;
}

/* Rule: A passenger cannot reserve the same journey twice. */
int findPassengerTicketOnSchedule(const char *passengerId, const char *scheduleId) {
    for (int i = 0; i < ticketCount; i++) {
        if (equalsIgnoreCase(tickets[i].passengerId, passengerId) &&
            equalsIgnoreCase(tickets[i].scheduleId, scheduleId) &&
            (tickets[i].status == TKT_CONFIRMED ||
             tickets[i].status == TKT_WAITLISTED)) {
            return i;
        }
    }
    return -1;
}

/* Rule: A seat cannot be reserved twice for the same train journey. */
int findTicketBySeat(const char *scheduleId, int seatNumber) {
    if (seatNumber <= 0) {
        return -1;
    }
    for (int i = 0; i < ticketCount; i++) {
        if (tickets[i].status == TKT_CONFIRMED &&
            equalsIgnoreCase(tickets[i].scheduleId, scheduleId) &&
            tickets[i].seatNumber == seatNumber) {
            return i;
        }
    }
    return -1;
}

int countConfirmedSeats(const char *scheduleId) {
    int count = 0;
    for (int i = 0; i < ticketCount; i++) {
        if (tickets[i].status == TKT_CONFIRMED &&
            equalsIgnoreCase(tickets[i].scheduleId, scheduleId)) {
            count++;
        }
    }
    return count;
}

int countWaitlistedPassengers(const char *scheduleId) {
    int count = 0;
    for (int i = 0; i < ticketCount; i++) {
        if (tickets[i].status == TKT_WAITLISTED &&
            equalsIgnoreCase(tickets[i].scheduleId, scheduleId)) {
            count++;
        }
    }
    return count;
}

int countFreePrioritySeats(const char *scheduleId, int seatCapacity) {
    int prioCap = getPrioritySeatCount(seatCapacity);
    int freeCount = 0;
    for (int s = 1; s <= prioCap; s++) {
        if (findTicketBySeat(scheduleId, s) == -1) {
            freeCount++;
        }
    }
    return freeCount;
}

int countFreeGeneralSeats(const char *scheduleId, int seatCapacity) {
    int prioCap = getPrioritySeatCount(seatCapacity);
    int freeCount = 0;
    for (int s = prioCap + 1; s <= seatCapacity; s++) {
        if (findTicketBySeat(scheduleId, s) == -1) {
            freeCount++;
        }
    }
    return freeCount;
}

int findFirstFreeSeatInRange(const char *scheduleId, int startSeat, int endSeat) {
    for (int s = startSeat; s <= endSeat; s++) {
        if (findTicketBySeat(scheduleId, s) == -1) {
            return s;
        }
    }
    return 0;
}

/*
 * If all Priority Zone seats are occupied, check whether any Priority Zone seat
 * is held by a non-Disabled passenger and a General Zone seat is free. If so,
 * relocate that lowest-priority non-Disabled passenger to the free General seat
 * so the Disabled passenger receives a Priority Accessible seat.
 * Returns the freed Priority seat number, or 0 if relocation is not possible.
 */
int relocateNonDisabledFromPrioritySeat(const char *scheduleId, int seatCapacity) {
    int prioCap = getPrioritySeatCount(seatCapacity);
    int freeGeneral = findFirstFreeSeatInRange(scheduleId, prioCap + 1, seatCapacity);
    if (freeGeneral == 0) {
        return 0;
    }

    int candidateIdx = -1;
    for (int i = 0; i < ticketCount; i++) {
        if (tickets[i].status == TKT_CONFIRMED &&
            equalsIgnoreCase(tickets[i].scheduleId, scheduleId) &&
            tickets[i].seatNumber >= 1 && tickets[i].seatNumber <= prioCap &&
            tickets[i].passengerCategory != PASS_DISABLED) {
            if (candidateIdx == -1 ||
                tickets[i].priorityRank > tickets[candidateIdx].priorityRank) {
                candidateIdx = i;
            }
        }
    }

    if (candidateIdx == -1) {
        return 0;
    }

    int freedPrioritySeat = tickets[candidateIdx].seatNumber;
    tickets[candidateIdx].seatNumber = freeGeneral;
    tickets[candidateIdx].seatZone = ZONE_GENERAL;

    printf("  [Priority Seating] Relocated %s (%s) from Priority Seat #%d to General Seat #%d.\n",
           tickets[candidateIdx].ticketId,
           passengerCategoryToStr(tickets[candidateIdx].passengerCategory),
           freedPrioritySeat, freeGeneral);
    return freedPrioritySeat;
}

/*
 * Seat Allocation Engine:
 *   requestedSeat == 0 -> Auto-allocate best seat for category
 *   requestedSeat >  0 -> Validate & allocate specific seat
 * Returns 1 on success, 0 on validation failure (errorMsg populated).
 */
int allocateSeatForPassenger(const char *scheduleId, int seatCapacity,
                             PassengerCategory category, int requestedSeat,
                             int *allocatedSeat, SeatZone *allocatedZone,
                             char *errorMsg, size_t errorMsgSize) {
    int prioCap = getPrioritySeatCount(seatCapacity);

    if (requestedSeat == 0) {
        /* Auto-Allocation */
        if (category == PASS_DISABLED) {
            int seat = findFirstFreeSeatInRange(scheduleId, 1, prioCap);
            if (seat == 0) {
                seat = relocateNonDisabledFromPrioritySeat(scheduleId, seatCapacity);
            }
            if (seat > 0) {
                *allocatedSeat = seat;
                *allocatedZone = ZONE_PRIORITY;
                return 1;
            }
            /* All priority seats already held by Disabled passengers; use general zone */
            seat = findFirstFreeSeatInRange(scheduleId, prioCap + 1, seatCapacity);
            if (seat > 0) {
                *allocatedSeat = seat;
                *allocatedZone = ZONE_GENERAL;
                return 1;
            }
        } else {
            /* Non-Disabled: prefer General Zone first; fall back to Priority Zone only if General is full */
            int seat = findFirstFreeSeatInRange(scheduleId, prioCap + 1, seatCapacity);
            if (seat > 0) {
                *allocatedSeat = seat;
                *allocatedZone = ZONE_GENERAL;
                return 1;
            }
            seat = findFirstFreeSeatInRange(scheduleId, 1, prioCap);
            if (seat > 0) {
                *allocatedSeat = seat;
                *allocatedZone = ZONE_PRIORITY;
                return 1;
            }
        }
        safeCopyStr(errorMsg, errorMsgSize, "No available seats remain on this schedule.");
        return 0;
    }

    /* Manual Seat Selection */
    if (requestedSeat < 1 || requestedSeat > seatCapacity) {
        snprintf(errorMsg, errorMsgSize,
                 "Invalid seat number %d. Valid range for this train is 1 to %d.",
                 requestedSeat, seatCapacity);
        return 0;
    }

    int existingIdx = findTicketBySeat(scheduleId, requestedSeat);
    if (existingIdx != -1) {
        snprintf(errorMsg, errorMsgSize,
                 "Duplicate Seat Prevented: Seat #%d is already reserved by Ticket %s (Passenger %s).",
                 requestedSeat, tickets[existingIdx].ticketId,
                 tickets[existingIdx].passengerId);
        return 0;
    }

    /* Protect Priority Zone (Seats 1..prioCap) for Disabled passengers while General seats remain */
    if (requestedSeat <= prioCap && category != PASS_DISABLED) {
        int freeGeneral = countFreeGeneralSeats(scheduleId, seatCapacity);
        if (freeGeneral > 0) {
            snprintf(errorMsg, errorMsgSize,
                     "Priority Seating Rule: Seats 1-%d are reserved for Disabled passengers (%d general seats still available in %d-%d).",
                     prioCap, freeGeneral, prioCap + 1, seatCapacity);
            return 0;
        }
    }

    *allocatedSeat = requestedSeat;
    *allocatedZone = (requestedSeat <= prioCap) ? ZONE_PRIORITY : ZONE_GENERAL;
    return 1;
}

/*
 * Promotes the highest-priority waitlisted passenger for `scheduleId` into `freedSeat`.
 * Priority Order: Disabled (0) > VIP (1) > Senior Citizen (2) > Regular (3) > Student (4)
 * Ties within the same category are broken by earliest waitlistOrder (FIFO).
 * Returns index of promoted ticket in tickets[], or -1 if waiting list is empty.
 */
int promoteHighestPriorityWaitlist(const char *scheduleId, int freedSeat) {
    int schedIdx = findScheduleById(scheduleId);
    if (schedIdx == -1) {
        return -1;
    }
    int trainIdx = findTrainById(schedules[schedIdx].trainId);
    if (trainIdx == -1) {
        return -1;
    }
    int seatCapacity = trains[trainIdx].seatCapacity;
    int prioCap = getPrioritySeatCount(seatCapacity);

    int bestIdx = -1;
    for (int i = 0; i < ticketCount; i++) {
        if (tickets[i].status == TKT_WAITLISTED &&
            equalsIgnoreCase(tickets[i].scheduleId, scheduleId)) {
            if (bestIdx == -1) {
                bestIdx = i;
            } else if (tickets[i].priorityRank < tickets[bestIdx].priorityRank) {
                bestIdx = i;
            } else if (tickets[i].priorityRank == tickets[bestIdx].priorityRank &&
                       tickets[i].waitlistOrder < tickets[bestIdx].waitlistOrder) {
                bestIdx = i;
            }
        }
    }

    if (bestIdx == -1) {
        return -1;
    }

    int assignedSeat = freedSeat;
    /* If promoted passenger is Disabled and freed seat is General, try to give them a Priority seat */
    if (tickets[bestIdx].passengerCategory == PASS_DISABLED && freedSeat > prioCap) {
        int prioSeat = findFirstFreeSeatInRange(scheduleId, 1, prioCap);
        if (prioSeat == 0) {
            prioSeat = relocateNonDisabledFromPrioritySeat(scheduleId, seatCapacity);
        }
        if (prioSeat > 0) {
            assignedSeat = prioSeat;
        }
    }

    tickets[bestIdx].status = TKT_CONFIRMED;
    tickets[bestIdx].seatNumber = assignedSeat;
    tickets[bestIdx].seatZone =
        (assignedSeat <= prioCap) ? ZONE_PRIORITY : ZONE_GENERAL;
    tickets[bestIdx].waitlistOrder = 0;

    return bestIdx;
}

/* ============================================================================
 * 9. FILE LOADING & SAVING FUNCTIONS
 * ============================================================================ */

int writeFileHeaderIfEmpty(const char *filename, const char *header) {
    FILE *check = fopen(filename, "r");
    int needsHeader = 1;
    if (check != NULL) {
        if (fgetc(check) != EOF) {
            needsHeader = 0;
        }
        fclose(check);
    }
    if (needsHeader) {
        FILE *fp = fopen(filename, "a");
        if (fp == NULL) {
            return 0;
        }
        fprintf(fp, "%s\n", header);
        int err = ferror(fp);
        fclose(fp);
        if (err) {
            return 0;
        }
    }
    return 1;
}

void loadPassengers(void) {
    FILE *fp = fopen(FILE_PASSENGERS, "r");
    if (fp == NULL) {
        return;
    }
    char line[LINE_BUF_SIZE];
    while (fgets(line, sizeof(line), fp) != NULL) {
        trimWhitespace(line);
        if (line[0] == '\0' || line[0] == '#') {
            continue;
        }
        if (passengerCount >= MAX_PASSENGERS) {
            break;
        }
        char *fields[6];
        if (splitPipeFields(line, fields, 6) < 5) {
            continue;
        }
        Passenger p;
        memset(&p, 0, sizeof(p));
        safeCopyStr(p.passengerId, sizeof(p.passengerId), fields[0]);
        safeCopyStr(p.name, sizeof(p.name), fields[1]);
        p.age = atoi(fields[2]);
        safeCopyStr(p.phone, sizeof(p.phone), fields[3]);
        if (!strToPassengerCategory(fields[4], &p.category)) {
            continue;
        }
        passengers[passengerCount++] = p;
        int seq = extractSequenceNumber(p.passengerId, "P");
        if (seq >= nextPassengerSeq) {
            nextPassengerSeq = seq + 1;
        }
    }
    fclose(fp);
}

void loadTrains(void) {
    FILE *fp = fopen(FILE_TRAINS, "r");
    if (fp == NULL) {
        return;
    }
    char line[LINE_BUF_SIZE];
    while (fgets(line, sizeof(line), fp) != NULL) {
        trimWhitespace(line);
        if (line[0] == '\0' || line[0] == '#') {
            continue;
        }
        if (trainCount >= MAX_TRAINS) {
            break;
        }
        char *fields[6];
        if (splitPipeFields(line, fields, 6) < 5) {
            continue;
        }
        Train t;
        memset(&t, 0, sizeof(t));
        safeCopyStr(t.trainId, sizeof(t.trainId), fields[0]);
        safeCopyStr(t.trainName, sizeof(t.trainName), fields[1]);
        if (!strToTrainType(fields[2], &t.type)) {
            continue;
        }
        t.seatCapacity = atoi(fields[3]);
        t.ticketPrice = atof(fields[4]);
        if (t.seatCapacity <= 0) {
            t.seatCapacity = getTrainTypeCapacity(t.type);
        }
        if (t.ticketPrice <= 0.0) {
            t.ticketPrice = getTrainTypePrice(t.type);
        }
        trains[trainCount++] = t;
        int seq = extractSequenceNumber(t.trainId, "TR");
        if (seq >= nextTrainSeq) {
            nextTrainSeq = seq + 1;
        }
    }
    fclose(fp);
}

void loadSchedules(void) {
    FILE *fp = fopen(FILE_SCHEDULES, "r");
    if (fp == NULL) {
        return;
    }
    char line[LINE_BUF_SIZE];
    while (fgets(line, sizeof(line), fp) != NULL) {
        trimWhitespace(line);
        if (line[0] == '\0' || line[0] == '#') {
            continue;
        }
        if (scheduleCount >= MAX_SCHEDULES) {
            break;
        }
        char *fields[9];
        if (splitPipeFields(line, fields, 9) < 8) {
            continue;
        }
        Schedule s;
        memset(&s, 0, sizeof(s));
        safeCopyStr(s.scheduleId, sizeof(s.scheduleId), fields[0]);
        safeCopyStr(s.trainId, sizeof(s.trainId), fields[1]);
        safeCopyStr(s.source, sizeof(s.source), fields[2]);
        safeCopyStr(s.destination, sizeof(s.destination), fields[3]);
        safeCopyStr(s.travelDate, sizeof(s.travelDate), fields[4]);
        safeCopyStr(s.departureTime, sizeof(s.departureTime), fields[5]);
        safeCopyStr(s.arrivalTime, sizeof(s.arrivalTime), fields[6]);
        if (!strToScheduleStatus(fields[7], &s.status)) {
            continue;
        }
        schedules[scheduleCount++] = s;
        int seq = extractSequenceNumber(s.scheduleId, "SCH");
        if (seq >= nextScheduleSeq) {
            nextScheduleSeq = seq + 1;
        }
    }
    fclose(fp);
}

void loadTickets(void) {
    FILE *fp = fopen(FILE_TICKETS, "r");
    if (fp == NULL) {
        return;
    }
    char line[LINE_BUF_SIZE];
    while (fgets(line, sizeof(line), fp) != NULL) {
        trimWhitespace(line);
        if (line[0] == '\0' || line[0] == '#') {
            continue;
        }
        if (ticketCount >= MAX_TICKETS) {
            break;
        }
        char *fields[16];
        if (splitPipeFields(line, fields, 16) < 15) {
            continue;
        }
        Ticket t;
        memset(&t, 0, sizeof(t));
        safeCopyStr(t.ticketId, sizeof(t.ticketId), fields[0]);
        safeCopyStr(t.scheduleId, sizeof(t.scheduleId), fields[1]);
        safeCopyStr(t.trainId, sizeof(t.trainId), fields[2]);
        safeCopyStr(t.passengerId, sizeof(t.passengerId), fields[3]);
        if (!strToPassengerCategory(fields[4], &t.passengerCategory)) {
            continue;
        }
        t.priorityRank = atoi(fields[5]);
        t.seatNumber = atoi(fields[6]);
        if (!strToSeatZone(fields[7], &t.seatZone)) {
            t.seatZone = ZONE_NONE;
        }
        safeCopyStr(t.bookingDate, sizeof(t.bookingDate), fields[8]);
        t.basePrice = atof(fields[9]);
        t.discountRate = atof(fields[10]);
        t.discountAmount = atof(fields[11]);
        t.finalAmount = atof(fields[12]);
        if (!strToTicketStatus(fields[13], &t.status)) {
            continue;
        }
        t.waitlistOrder = atoi(fields[14]);
        tickets[ticketCount++] = t;

        int seq = extractSequenceNumber(t.ticketId, "TKT");
        if (seq >= nextTicketSeq) {
            nextTicketSeq = seq + 1;
        }
        if (t.waitlistOrder >= nextWaitlistSeq) {
            nextWaitlistSeq = t.waitlistOrder + 1;
        }
    }
    fclose(fp);
}

void loadTicketHistory(void) {
    FILE *fp = fopen(FILE_TICKET_HISTORY, "r");
    if (fp == NULL) {
        return;
    }
    char line[LINE_BUF_SIZE];
    while (fgets(line, sizeof(line), fp) != NULL) {
        trimWhitespace(line);
        if (line[0] == '\0' || line[0] == '#') {
            continue;
        }
        if (historyCount >= MAX_HISTORY) {
            break;
        }
        char *fields[17];
        if (splitPipeFields(line, fields, 17) < 15) {
            continue;
        }
        TicketHistory h;
        memset(&h, 0, sizeof(h));
        safeCopyStr(h.ticketId, sizeof(h.ticketId), fields[0]);
        safeCopyStr(h.scheduleId, sizeof(h.scheduleId), fields[1]);
        safeCopyStr(h.trainId, sizeof(h.trainId), fields[2]);
        safeCopyStr(h.passengerId, sizeof(h.passengerId), fields[3]);
        if (!strToPassengerCategory(fields[4], &h.passengerCategory)) {
            continue;
        }
        h.priorityRank = atoi(fields[5]);
        h.seatNumber = atoi(fields[6]);
        if (!strToSeatZone(fields[7], &h.seatZone)) {
            h.seatZone = ZONE_NONE;
        }
        safeCopyStr(h.bookingDate, sizeof(h.bookingDate), fields[8]);
        safeCopyStr(h.archiveDate, sizeof(h.archiveDate), fields[9]);
        h.basePrice = atof(fields[10]);
        h.discountRate = atof(fields[11]);
        h.discountAmount = atof(fields[12]);
        h.finalAmount = atof(fields[13]);
        if (!strToTicketStatus(fields[14], &h.finalStatus)) {
            continue;
        }
        if (fields[15] != NULL) {
            safeCopyStr(h.remarks, sizeof(h.remarks), fields[15]);
        }
        ticketHistory[historyCount++] = h;

        int seq = extractSequenceNumber(h.ticketId, "TKT");
        if (seq >= nextTicketSeq) {
            nextTicketSeq = seq + 1;
        }
    }
    fclose(fp);
}

void loadAllData(void) {
    loadPassengers();
    loadTrains();
    loadSchedules();
    loadTickets();
    loadTicketHistory();
}

int savePassengers(void) {
    const char *tmpFile = "passengers.tmp";
    FILE *fp = fopen(tmpFile, "w");
    if (fp == NULL) {
        printf("  [Error] Could not open '%s' for writing.\n", tmpFile);
        return 0;
    }
    fprintf(fp, "# PassengerID|Name|Age|Phone|Category\n");
    for (int i = 0; i < passengerCount; i++) {
        const Passenger *p = &passengers[i];
        fprintf(fp, "%s|%s|%d|%s|%s\n", p->passengerId, p->name, p->age,
                p->phone, passengerCategoryToStr(p->category));
    }
    int writeErr = ferror(fp);
    if (fclose(fp) != 0 || writeErr) {
        remove(tmpFile);
        printf("  [Error] Failed while writing '%s'.\n", FILE_PASSENGERS);
        return 0;
    }
    remove(FILE_PASSENGERS);
    if (rename(tmpFile, FILE_PASSENGERS) != 0) {
        printf("  [Error] Could not replace '%s'.\n", FILE_PASSENGERS);
        return 0;
    }
    return 1;
}

int saveTrains(void) {
    const char *tmpFile = "trains.tmp";
    FILE *fp = fopen(tmpFile, "w");
    if (fp == NULL) {
        printf("  [Error] Could not open '%s' for writing.\n", tmpFile);
        return 0;
    }
    fprintf(fp, "# TrainID|TrainName|TrainType|SeatCapacity|TicketPrice\n");
    for (int i = 0; i < trainCount; i++) {
        const Train *t = &trains[i];
        fprintf(fp, "%s|%s|%s|%d|%.2f\n", t->trainId, t->trainName,
                trainTypeToStr(t->type), t->seatCapacity, t->ticketPrice);
    }
    int writeErr = ferror(fp);
    if (fclose(fp) != 0 || writeErr) {
        remove(tmpFile);
        printf("  [Error] Failed while writing '%s'.\n", FILE_TRAINS);
        return 0;
    }
    remove(FILE_TRAINS);
    if (rename(tmpFile, FILE_TRAINS) != 0) {
        printf("  [Error] Could not replace '%s'.\n", FILE_TRAINS);
        return 0;
    }
    return 1;
}

int saveSchedules(void) {
    const char *tmpFile = "schedules.tmp";
    FILE *fp = fopen(tmpFile, "w");
    if (fp == NULL) {
        printf("  [Error] Could not open '%s' for writing.\n", tmpFile);
        return 0;
    }
    fprintf(fp,
            "# ScheduleID|TrainID|Source|Destination|TravelDate|DepartureTime|ArrivalTime|Status\n");
    for (int i = 0; i < scheduleCount; i++) {
        const Schedule *s = &schedules[i];
        fprintf(fp, "%s|%s|%s|%s|%s|%s|%s|%s\n", s->scheduleId, s->trainId,
                s->source, s->destination, s->travelDate, s->departureTime,
                s->arrivalTime, scheduleStatusToStr(s->status));
    }
    int writeErr = ferror(fp);
    if (fclose(fp) != 0 || writeErr) {
        remove(tmpFile);
        printf("  [Error] Failed while writing '%s'.\n", FILE_SCHEDULES);
        return 0;
    }
    remove(FILE_SCHEDULES);
    if (rename(tmpFile, FILE_SCHEDULES) != 0) {
        printf("  [Error] Could not replace '%s'.\n", FILE_SCHEDULES);
        return 0;
    }
    return 1;
}

int saveTickets(void) {
    const char *tmpFile = "tickets.tmp";
    FILE *fp = fopen(tmpFile, "w");
    if (fp == NULL) {
        printf("  [Error] Could not open '%s' for writing.\n", tmpFile);
        return 0;
    }
    fprintf(fp,
            "# TicketID|ScheduleID|TrainID|PassengerID|PassengerCategory|PriorityRank|"
            "SeatNumber|SeatZone|BookingDate|BasePrice|DiscountRate|DiscountAmount|"
            "FinalAmount|Status|WaitlistOrder\n");
    for (int i = 0; i < ticketCount; i++) {
        const Ticket *t = &tickets[i];
        fprintf(fp, "%s|%s|%s|%s|%s|%d|%d|%s|%s|%.2f|%.2f|%.2f|%.2f|%s|%d\n",
                t->ticketId, t->scheduleId, t->trainId, t->passengerId,
                passengerCategoryToStr(t->passengerCategory), t->priorityRank,
                t->seatNumber, seatZoneToStr(t->seatZone), t->bookingDate,
                t->basePrice, t->discountRate, t->discountAmount, t->finalAmount,
                ticketStatusToStr(t->status), t->waitlistOrder);
    }
    int writeErr = ferror(fp);
    if (fclose(fp) != 0 || writeErr) {
        remove(tmpFile);
        printf("  [Error] Failed while writing '%s'.\n", FILE_TICKETS);
        return 0;
    }
    remove(FILE_TICKETS);
    if (rename(tmpFile, FILE_TICKETS) != 0) {
        printf("  [Error] Could not replace '%s'.\n", FILE_TICKETS);
        return 0;
    }
    return 1;
}

/* Append-only historical log ("a" mode) - never overwrites previous history */
int appendTicketHistory(const TicketHistory *rec) {
    const char *header =
        "# TicketID|ScheduleID|TrainID|PassengerID|PassengerCategory|PriorityRank|"
        "SeatNumber|SeatZone|BookingDate|ArchiveDate|BasePrice|DiscountRate|"
        "DiscountAmount|FinalAmount|FinalStatus|Remarks";
    if (!writeFileHeaderIfEmpty(FILE_TICKET_HISTORY, header)) {
        printf("  [Error] Could not initialize '%s'.\n", FILE_TICKET_HISTORY);
        return 0;
    }
    FILE *fp = fopen(FILE_TICKET_HISTORY, "a");
    if (fp == NULL) {
        printf("  [Error] Could not open '%s' for appending.\n", FILE_TICKET_HISTORY);
        return 0;
    }
    fprintf(fp, "%s|%s|%s|%s|%s|%d|%d|%s|%s|%s|%.2f|%.2f|%.2f|%.2f|%s|%s\n",
            rec->ticketId, rec->scheduleId, rec->trainId, rec->passengerId,
            passengerCategoryToStr(rec->passengerCategory), rec->priorityRank,
            rec->seatNumber, seatZoneToStr(rec->seatZone), rec->bookingDate,
            rec->archiveDate, rec->basePrice, rec->discountRate,
            rec->discountAmount, rec->finalAmount,
            ticketStatusToStr(rec->finalStatus), rec->remarks);
    int err = ferror(fp);
    if (fclose(fp) != 0 || err) {
        printf("  [Error] Failed while appending to '%s'.\n", FILE_TICKET_HISTORY);
        return 0;
    }
    return 1;
}

void saveAllStateData(void) {
    savePassengers();
    saveTrains();
    saveSchedules();
    saveTickets();
    /* Note: ticket_history.txt is strictly append-only and never overwritten. */
}

/* ============================================================================
 * 10. DISPLAY HELPERS
 * ============================================================================ */

void displayTrainConfigTable(void) {
    printf("\n+----+------------+---------------+-------------------+------------------+\n");
    printf("| No | Train Type | Seat Capacity | Priority Seats    | Ticket Price     |\n");
    printf("+----+------------+---------------+-------------------+------------------+\n");
    for (int i = 0; i < NUM_TRAIN_TYPES; i++) {
        TrainType tt = (TrainType)i;
        int cap = getTrainTypeCapacity(tt);
        int prio = getPrioritySeatCount(cap);
        printf("| %2d | %-10s | %13d | Seats 1-%-9d | Rs. %12.2f |\n", i + 1,
               trainTypeToStr(tt), cap, prio, getTrainTypePrice(tt));
    }
    printf("+----+------------+---------------+-------------------+------------------+\n");
}

void displayPassengerCategoryTable(void) {
    printf("\n+----+----------------+----------+----------+\n");
    printf("| No | Category       | Priority | Discount |\n");
    printf("+----+----------------+----------+----------+\n");
    for (int i = 0; i < NUM_PASSENGER_CATEGORIES; i++) {
        PassengerCategory cat = (PassengerCategory)i;
        printf("| %2d | %-14s | %8d | %7.0f%% |\n", i + 1,
               passengerCategoryToStr(cat), i + 1, getPassengerDiscountRate(cat));
    }
    printf("+----+----------------+----------+----------+\n");
}

void displayAllSchedulesBrief(int activeOnly) {
    int shown = 0;
    printf("\n+---------+--------+----------------------+------------------------------+------------+-------------+-----------+--------+-------+\n");
    printf("| SchedID | Train  | Train Name           | Route (Source -> Dest)       | Date       | Dep -> Arr  | Price     | Seats  | WList |\n");
    printf("+---------+--------+----------------------+------------------------------+------------+-------------+-----------+--------+-------+\n");
    for (int i = 0; i < scheduleCount; i++) {
        const Schedule *s = &schedules[i];
        if (activeOnly && s->status != SCHED_ACTIVE) {
            continue;
        }
        int tIdx = findTrainById(s->trainId);
        const char *tName = (tIdx != -1) ? trains[tIdx].trainName : "Unknown";
        int cap = (tIdx != -1) ? trains[tIdx].seatCapacity : 0;
        double price = (tIdx != -1) ? trains[tIdx].ticketPrice : 0.0;
        int occ = countConfirmedSeats(s->scheduleId);
        int wl = countWaitlistedPassengers(s->scheduleId);

        char route[64];
        snprintf(route, sizeof(route), "%s -> %s", s->source, s->destination);
        char times[20];
        snprintf(times, sizeof(times), "%s-%s", s->departureTime, s->arrivalTime);
        char seatStr[16];
        snprintf(seatStr, sizeof(seatStr), "%d/%d", occ, cap);

        printf("| %-7s | %-6s | %-20.20s | %-28.28s | %-10s | %-11s | %9.2f | %-6s | %5d |\n",
               s->scheduleId, s->trainId, tName, route, s->travelDate, times,
               price, seatStr, wl);
        shown++;
    }
    printf("+---------+--------+----------------------+------------------------------+------------+-------------+-----------+--------+-------+\n");
    if (shown == 0) {
        printf("  (No %sschedules found.)\n", activeOnly ? "active " : "");
    }
}

void displaySeatMap(const Schedule *sched, const Train *train) {
    int cap = train->seatCapacity;
    int prioCap = getPrioritySeatCount(cap);
    int occ = countConfirmedSeats(sched->scheduleId);
    int freePrio = countFreePrioritySeats(sched->scheduleId, cap);
    int freeGen = countFreeGeneralSeats(sched->scheduleId, cap);
    int wl = countWaitlistedPassengers(sched->scheduleId);

    printf("\n===========================================================================\n");
    printf(" SEAT AVAILABILITY: %s | %s (%s - %s)\n", sched->scheduleId,
           train->trainId, train->trainName, trainTypeToStr(train->type));
    printf(" Route: %s -> %s | Date: %s | Time: %s -> %s%s\n", sched->source,
           sched->destination, sched->travelDate, sched->departureTime,
           sched->arrivalTime,
           (timeSlotToMinutes(sched->arrivalTime) <
            timeSlotToMinutes(sched->departureTime))
               ? " (Next Day)"
               : "");
    printf(" Status: %s | Base Fare: Rs. %.2f\n",
           scheduleStatusToStr(sched->status), train->ticketPrice);
    printf("---------------------------------------------------------------------------\n");
    printf(" Total Capacity : %3d | Occupied : %3d | Available : %3d | Waitlist : %3d\n",
           cap, occ, cap - occ, wl);
    printf(" Priority Zone (Seats 1-%d, Disabled Priority) : %d Free / %d Total\n",
           prioCap, freePrio, prioCap);
    printf(" General Zone  (Seats %d-%d)                    : %d Free / %d Total\n",
           prioCap + 1, cap, freeGen, cap - prioCap);
    printf("---------------------------------------------------------------------------\n");
    printf(" Legend: [P] Free Priority  [.] Free General  [D] Disabled Occ  [X] Occupied\n\n");

    for (int s = 1; s <= cap; s++) {
        int tIdx = findTicketBySeat(sched->scheduleId, s);
        char marker;
        if (tIdx != -1) {
            marker = (tickets[tIdx].passengerCategory == PASS_DISABLED) ? 'D' : 'X';
        } else {
            marker = (s <= prioCap) ? 'P' : '.';
        }
        printf("%3d[%c] ", s, marker);
        if (s % 10 == 0 || s == cap) {
            printf("\n");
        }
    }
    printf("===========================================================================\n");
}

void printFormattedTicket(const Ticket *tkt) {
    int pIdx = findPassengerById(tkt->passengerId);
    int sIdx = findScheduleById(tkt->scheduleId);
    int trIdx = findTrainById(tkt->trainId);

    const char *pName = (pIdx != -1) ? passengers[pIdx].name : "Unknown";
    const char *pPhone = (pIdx != -1) ? passengers[pIdx].phone : "-";
    const char *trName = (trIdx != -1) ? trains[trIdx].trainName : "Unknown";
    const char *trType =
        (trIdx != -1) ? trainTypeToStr(trains[trIdx].type) : "Unknown";

    printf("\n+==================================================================+\n");
    printf("|                    RAILWAY TICKET RECEIPT                        |\n");
    printf("+==================================================================+\n");
    printf("| Ticket ID      : %-14s   Status       : %-15s |\n", tkt->ticketId,
           ticketStatusToStr(tkt->status));
    printf("| Booking Date   : %-14s   Priority Rank: #%-14d |\n",
           tkt->bookingDate, tkt->priorityRank + 1);
    printf("+------------------------------------------------------------------+\n");
    printf("| Passenger ID   : %-14s   Category     : %-15s |\n",
           tkt->passengerId, passengerCategoryToStr(tkt->passengerCategory));
    printf("| Passenger Name : %-47.47s |\n", pName);
    printf("| Phone          : %-47.47s |\n", pPhone);
    printf("+------------------------------------------------------------------+\n");
    printf("| Schedule ID    : %-14s   Train        : %-6s %-8.8s |\n",
           tkt->scheduleId, tkt->trainId, trType);
    printf("| Train Name     : %-47.47s |\n", trName);
    if (sIdx != -1) {
        char route[64];
        snprintf(route, sizeof(route), "%s -> %s", schedules[sIdx].source,
                 schedules[sIdx].destination);
        printf("| Route          : %-47.47s |\n", route);
        printf("| Travel Date    : %-14s   Time         : %s -> %-6s |\n",
               schedules[sIdx].travelDate, schedules[sIdx].departureTime,
               schedules[sIdx].arrivalTime);
    }
    if (tkt->status == TKT_CONFIRMED) {
        printf("| Allocated Seat : Seat #%-3d (%-8s)%-26s |\n",
               tkt->seatNumber, seatZoneToStr(tkt->seatZone),
               (tkt->seatZone == ZONE_PRIORITY) ? " [ACCESSIBLE]" : "");
    } else {
        printf("| Allocated Seat : WAITLISTED (Queue Seq #%-4d)                    |\n",
               tkt->waitlistOrder);
    }
    printf("+------------------------------------------------------------------+\n");
    printf("| Base Ticket Price      : Rs. %10.2f                          |\n",
           tkt->basePrice);
    printf("| Category Discount      : %5.0f%% (-Rs. %9.2f)                 |\n",
           tkt->discountRate, tkt->discountAmount);
    printf("| FINAL PAYABLE AMOUNT   : Rs. %10.2f%26s|\n", tkt->finalAmount,
           (tkt->status == TKT_WAITLISTED) ? " (Due on Confirmation) " : "");
    printf("+==================================================================+\n");
}

void printFormattedHistoryTicket(const TicketHistory *hist) {
    int pIdx = findPassengerById(hist->passengerId);
    int sIdx = findScheduleById(hist->scheduleId);
    int trIdx = findTrainById(hist->trainId);

    const char *pName = (pIdx != -1) ? passengers[pIdx].name : "Unknown";
    const char *trName = (trIdx != -1) ? trains[trIdx].trainName : "Unknown";

    printf("\n+==================================================================+\n");
    printf("|               ARCHIVED RAILWAY TICKET RECORD                     |\n");
    printf("+==================================================================+\n");
    printf("| Ticket ID      : %-14s   Final Status : %-15s |\n", hist->ticketId,
           ticketStatusToStr(hist->finalStatus));
    printf("| Booking Date   : %-14s   Archive Date : %-15s |\n",
           hist->bookingDate, hist->archiveDate);
    printf("| Passenger      : %-10s - %-34.34s |\n", hist->passengerId, pName);
    printf("| Category       : %-14s   Train        : %-6s %-8.8s |\n",
           passengerCategoryToStr(hist->passengerCategory), hist->trainId,
           trName);
    if (sIdx != -1) {
        char route[64];
        snprintf(route, sizeof(route), "%s -> %s (%s)", schedules[sIdx].source,
                 schedules[sIdx].destination, schedules[sIdx].travelDate);
        printf("| Journey        : %-47.47s |\n", route);
    }
    if (hist->seatNumber > 0) {
        printf("| Seat           : Seat #%-3d (%-8s)                            |\n",
               hist->seatNumber, seatZoneToStr(hist->seatZone));
    } else {
        printf("| Seat           : None (Waitlisted)                               |\n");
    }
    printf("| Fare Summary   : Base Rs. %.2f | Disc %.0f%% | Final Rs. %.2f\n",
           hist->basePrice, hist->discountRate, hist->finalAmount);
    printf("| Remarks        : %-47.47s |\n",
           hist->remarks[0] != '\0' ? hist->remarks : "-");
    printf("+==================================================================+\n");
}

/* ============================================================================
 * 11. CORE MENU OPERATIONS (OPTIONS 1-10)
 * ============================================================================ */

/* Option 1: Register Passenger */
void registerPassenger(void) {
    printf("\n============================================================\n");
    printf("                  1. REGISTER PASSENGER\n");
    printf("============================================================\n");

    if (passengerCount >= MAX_PASSENGERS) {
        printf("  [Error] Passenger registry is full (max %d).\n", MAX_PASSENGERS);
        return;
    }

    Passenger p;
    memset(&p, 0, sizeof(p));

    char autoId[20];
    snprintf(autoId, sizeof(autoId), "P%03d", nextPassengerSeq);

    while (1) {
        char prompt[100];
        snprintf(prompt, sizeof(prompt),
                 "Enter Passenger ID (Press Enter for auto '%s'): ", autoId);
        if (!readValidatedString(prompt, p.passengerId, sizeof(p.passengerId), 1,
                                 18)) {
            return;
        }
        if (p.passengerId[0] == '\0') {
            safeCopyStr(p.passengerId, sizeof(p.passengerId), autoId);
        }
        if (findPassengerById(p.passengerId) != -1) {
            printf("  [Error] Passenger ID '%s' already exists. IDs must be unique.\n",
                   p.passengerId);
            continue;
        }
        break;
    }

    if (!readValidatedString("Enter Full Name: ", p.name, sizeof(p.name), 0, 58)) {
        return;
    }
    p.age = readIntInRange("Enter Age (1-120): ", 1, 120);
    if (p.age == -1) {
        return;
    }
    if (!readValidatedPhone("Enter Phone Number: ", p.phone, sizeof(p.phone))) {
        return;
    }

    displayPassengerCategoryTable();
    int catChoice =
        readIntInRange("Select Passenger Category (1-5): ", 1, NUM_PASSENGER_CATEGORIES);
    if (catChoice == -1) {
        return;
    }
    p.category = (PassengerCategory)(catChoice - 1);

    passengers[passengerCount++] = p;
    int seq = extractSequenceNumber(p.passengerId, "P");
    if (seq >= nextPassengerSeq) {
        nextPassengerSeq = seq + 1;
    }

    if (savePassengers()) {
        printf("\n  [Success] Passenger registered and saved to '%s'!\n",
               FILE_PASSENGERS);
        printf("  ID: %s | Name: %s | Category: %s (Priority #%d, %.0f%% Discount)\n",
               p.passengerId, p.name, passengerCategoryToStr(p.category),
               getPassengerPriorityRank(p.category) + 1,
               getPassengerDiscountRate(p.category));
    }
}

/* Option 2 Helper: Add a New Train */
void addNewTrain(void) {
    printf("\n--- REGISTER NEW TRAIN ---\n");
    if (trainCount >= MAX_TRAINS) {
        printf("  [Error] Maximum train limit (%d) reached.\n", MAX_TRAINS);
        return;
    }

    Train t;
    memset(&t, 0, sizeof(t));

    char autoId[20];
    snprintf(autoId, sizeof(autoId), "TR%03d", nextTrainSeq);

    while (1) {
        char prompt[100];
        snprintf(prompt, sizeof(prompt),
                 "Enter Train ID (Press Enter for auto '%s'): ", autoId);
        if (!readValidatedString(prompt, t.trainId, sizeof(t.trainId), 1, 18)) {
            return;
        }
        if (t.trainId[0] == '\0') {
            safeCopyStr(t.trainId, sizeof(t.trainId), autoId);
        }
        if (findTrainById(t.trainId) != -1) {
            printf("  [Error] Train ID '%s' already exists.\n", t.trainId);
            continue;
        }
        break;
    }

    if (!readValidatedString("Enter Train Name (e.g., Udarata Menike): ",
                             t.trainName, sizeof(t.trainName), 0, 58)) {
        return;
    }

    displayTrainConfigTable();
    int typeChoice =
        readIntInRange("Select Train Type (1-5): ", 1, NUM_TRAIN_TYPES);
    if (typeChoice == -1) {
        return;
    }

    t.type = (TrainType)(typeChoice - 1);
    t.seatCapacity = getTrainTypeCapacity(t.type);
    t.ticketPrice = getTrainTypePrice(t.type);

    trains[trainCount++] = t;
    int seq = extractSequenceNumber(t.trainId, "TR");
    if (seq >= nextTrainSeq) {
        nextTrainSeq = seq + 1;
    }

    if (saveTrains()) {
        printf("\n  [Success] Train '%s - %s' (%s) saved to '%s'!\n", t.trainId,
               t.trainName, trainTypeToStr(t.type), FILE_TRAINS);
        printf("  Fixed Seat Capacity: %d (Priority Zone: Seats 1-%d) | Ticket Price: Rs. %.2f\n",
               t.seatCapacity, getPrioritySeatCount(t.seatCapacity),
               t.ticketPrice);
    }

    if (readYesNo("\nWould you like to add a journey schedule for this train now? (Y/N): ")) {
        addNewSchedule(t.trainId);
    }
}

/* Option 2 Helper: Add a New Journey Schedule */
void addNewSchedule(const char *preselectedTrainId) {
    printf("\n--- ADD TRAIN JOURNEY SCHEDULE ---\n");
    if (trainCount == 0) {
        printf("  [Error] No trains registered yet. Please register a train first.\n");
        return;
    }
    if (scheduleCount >= MAX_SCHEDULES) {
        printf("  [Error] Maximum schedule limit (%d) reached.\n", MAX_SCHEDULES);
        return;
    }

    Schedule s;
    memset(&s, 0, sizeof(s));

    int trainIdx = -1;
    if (preselectedTrainId != NULL) {
        trainIdx = findTrainById(preselectedTrainId);
    }

    if (trainIdx == -1) {
        printf("\nRegistered Trains:\n");
        for (int i = 0; i < trainCount; i++) {
            printf("  %-6s | %-22s | %-10s | %3d seats | Rs. %.2f\n",
                   trains[i].trainId, trains[i].trainName,
                   trainTypeToStr(trains[i].type), trains[i].seatCapacity,
                   trains[i].ticketPrice);
        }
        char tId[20];
        if (!readValidatedString("\nEnter Train ID for schedule: ", tId,
                                 sizeof(tId), 0, 18)) {
            return;
        }
        trainIdx = findTrainById(tId);
        if (trainIdx == -1) {
            printf("  [Error] Train ID '%s' not found.\n", tId);
            return;
        }
    }
    safeCopyStr(s.trainId, sizeof(s.trainId), trains[trainIdx].trainId);

    char autoId[20];
    snprintf(autoId, sizeof(autoId), "SCH%03d", nextScheduleSeq);
    while (1) {
        char prompt[100];
        snprintf(prompt, sizeof(prompt),
                 "Enter Schedule ID (Press Enter for auto '%s'): ", autoId);
        if (!readValidatedString(prompt, s.scheduleId, sizeof(s.scheduleId), 1,
                                 18)) {
            return;
        }
        if (s.scheduleId[0] == '\0') {
            safeCopyStr(s.scheduleId, sizeof(s.scheduleId), autoId);
        }
        if (findScheduleById(s.scheduleId) != -1) {
            printf("  [Error] Schedule ID '%s' already exists.\n", s.scheduleId);
            continue;
        }
        break;
    }

    if (!readValidatedString("Enter Source Station (e.g., Colombo Fort): ",
                             s.source, sizeof(s.source), 0, 48)) {
        return;
    }
    while (1) {
        if (!readValidatedString("Enter Destination Station (e.g., Kandy): ",
                                 s.destination, sizeof(s.destination), 0, 48)) {
            return;
        }
        if (equalsIgnoreCase(s.source, s.destination)) {
            printf("  [Error] Destination must be different from Source station.\n");
            continue;
        }
        break;
    }

    char today[12];
    getCurrentDateStr(today, sizeof(today));
    char datePrompt[80];
    snprintf(datePrompt, sizeof(datePrompt),
             "Enter Travel Date YYYY-MM-DD (Press Enter for '%s'): ", today);
    if (!readValidDate(datePrompt, s.travelDate, sizeof(s.travelDate), today)) {
        return;
    }

    if (!readValidTimeSlot("Enter Departure Time (HH:MM, 24-hour): ",
                           s.departureTime, sizeof(s.departureTime))) {
        return;
    }
    while (1) {
        if (!readValidTimeSlot("Enter Arrival Time (HH:MM, 24-hour): ",
                               s.arrivalTime, sizeof(s.arrivalTime))) {
            return;
        }
        if (strcmp(s.departureTime, s.arrivalTime) == 0) {
            printf("  [Error] Arrival time cannot be identical to departure time.\n");
            continue;
        }
        break;
    }

    /* Prevent duplicate schedule for the same train on the same date & departure time */
    for (int i = 0; i < scheduleCount; i++) {
        if (equalsIgnoreCase(schedules[i].trainId, s.trainId) &&
            strcmp(schedules[i].travelDate, s.travelDate) == 0 &&
            strcmp(schedules[i].departureTime, s.departureTime) == 0) {
            printf("  [Error] Train %s already has schedule %s on %s at %s.\n",
                   s.trainId, schedules[i].scheduleId, s.travelDate,
                   s.departureTime);
            return;
        }
    }

    s.status = SCHED_ACTIVE;
    schedules[scheduleCount++] = s;
    int seq = extractSequenceNumber(s.scheduleId, "SCH");
    if (seq >= nextScheduleSeq) {
        nextScheduleSeq = seq + 1;
    }

    if (saveSchedules()) {
        printf("\n  [Success] Schedule '%s' added and saved to '%s'!\n",
               s.scheduleId, FILE_SCHEDULES);
        printf("  Train: %s (%s) | %s -> %s | %s (%s -> %s)\n",
               trains[trainIdx].trainId, trains[trainIdx].trainName, s.source,
               s.destination, s.travelDate, s.departureTime, s.arrivalTime);
    }
}

void listAllTrainsAndSchedules(void) {
    printf("\n--- REGISTERED TRAINS (%d) ---\n", trainCount);
    printf("+--------+----------------------+------------+----------+----------------+\n");
    printf("| ID     | Train Name           | Type       | Capacity | Ticket Price   |\n");
    printf("+--------+----------------------+------------+----------+----------------+\n");
    for (int i = 0; i < trainCount; i++) {
        printf("| %-6s | %-20.20s | %-10s | %8d | Rs. %10.2f |\n",
               trains[i].trainId, trains[i].trainName,
               trainTypeToStr(trains[i].type), trains[i].seatCapacity,
               trains[i].ticketPrice);
    }
    printf("+--------+----------------------+------------+----------+----------------+\n");

    printf("\n--- ALL JOURNEY SCHEDULES (%d) ---", scheduleCount);
    displayAllSchedulesBrief(0);
}

/* Option 2: Add Train / Manage Train Schedules */
void addTrainAndScheduleMenu(void) {
    printf("\n============================================================\n");
    printf("               2. ADD TRAIN & SCHEDULES\n");
    printf("============================================================\n");
    printf("  1. Register New Train\n");
    printf("  2. Add Journey Schedule to Existing Train\n");
    printf("  3. View All Registered Trains & Schedules\n");
    printf("  4. Back to Main Menu\n");

    int sub = readIntInRange("\nSelect option (1-4): ", 1, 4);
    switch (sub) {
        case 1:
            addNewTrain();
            break;
        case 2:
            addNewSchedule(NULL);
            break;
        case 3:
            listAllTrainsAndSchedules();
            break;
        default:
            break;
    }
}

/* Option 3: Search Trains by Source and Destination */
void searchTrains(void) {
    printf("\n============================================================\n");
    printf("                     3. SEARCH TRAINS\n");
    printf("============================================================\n");

    if (scheduleCount == 0) {
        printf("  No train schedules available yet. Add a train and schedule via Option 2.\n");
        return;
    }

    printf("  1. Search Schedules by Source & Destination\n");
    printf("  2. List All Active Schedules\n");
    printf("  3. Back to Main Menu\n");

    int sub = readIntInRange("\nSelect option (1-3): ", 1, 3);
    if (sub == 2) {
        displayAllSchedulesBrief(1);
        return;
    }
    if (sub != 1) {
        return;
    }

    char source[50];
    char dest[50];
    char dateFilter[16];

    if (!readValidatedString("Enter Source Station (partial or full): ", source,
                             sizeof(source), 0, 48)) {
        return;
    }
    if (!readValidatedString("Enter Destination Station (partial or full): ",
                             dest, sizeof(dest), 0, 48)) {
        return;
    }
    if (!readLine("Filter by Travel Date YYYY-MM-DD (Press Enter for any date): ",
                  dateFilter, sizeof(dateFilter))) {
        return;
    }
    if (dateFilter[0] != '\0' && !parseDate(dateFilter, NULL, NULL, NULL)) {
        printf("  [Error] Invalid date filter '%s'. Searching all dates instead.\n",
               dateFilter);
        dateFilter[0] = '\0';
    }

    int matches = 0;
    printf("\nSearch Results for '%s' -> '%s'%s%s:\n", source, dest,
           dateFilter[0] != '\0' ? " on " : "", dateFilter);
    printf("+---------+--------+----------------------+------------+------------+-------------+-----------+--------+-------+\n");
    printf("| SchedID | Train  | Train Name           | Type       | Date       | Dep -> Arr  | Price     | Avail  | WList |\n");
    printf("+---------+--------+----------------------+------------+------------+-------------+-----------+--------+-------+\n");

    for (int i = 0; i < scheduleCount; i++) {
        const Schedule *s = &schedules[i];
        if (s->status != SCHED_ACTIVE) {
            continue;
        }
        if (!containsIgnoreCase(s->source, source) ||
            !containsIgnoreCase(s->destination, dest)) {
            continue;
        }
        if (dateFilter[0] != '\0' && strcmp(s->travelDate, dateFilter) != 0) {
            continue;
        }
        int tIdx = findTrainById(s->trainId);
        if (tIdx == -1) {
            continue;
        }
        int occ = countConfirmedSeats(s->scheduleId);
        int avail = trains[tIdx].seatCapacity - occ;
        int wl = countWaitlistedPassengers(s->scheduleId);
        char times[20];
        snprintf(times, sizeof(times), "%s-%s", s->departureTime, s->arrivalTime);
        char availStr[16];
        snprintf(availStr, sizeof(availStr), "%d/%d", avail,
                 trains[tIdx].seatCapacity);

        printf("| %-7s | %-6s | %-20.20s | %-10s | %-10s | %-11s | %9.2f | %-6s | %5d |\n",
               s->scheduleId, trains[tIdx].trainId, trains[tIdx].trainName,
               trainTypeToStr(trains[tIdx].type), s->travelDate, times,
               trains[tIdx].ticketPrice, availStr, wl);
        matches++;
    }
    printf("+---------+--------+----------------------+------------+------------+-------------+-----------+--------+-------+\n");
    printf("  Found %d matching active train schedule(s).\n", matches);
}

/* Option 4: Check Seat Availability */
void checkSeatAvailability(void) {
    printf("\n============================================================\n");
    printf("                 4. CHECK SEAT AVAILABILITY\n");
    printf("============================================================\n");

    if (scheduleCount == 0) {
        printf("  No train schedules available yet.\n");
        return;
    }

    displayAllSchedulesBrief(1);

    char schedId[20];
    if (!readValidatedString("\nEnter Schedule ID to inspect: ", schedId,
                             sizeof(schedId), 0, 18)) {
        return;
    }
    int sIdx = findScheduleById(schedId);
    if (sIdx == -1) {
        printf("  [Error] Schedule ID '%s' not found.\n", schedId);
        return;
    }
    int tIdx = findTrainById(schedules[sIdx].trainId);
    if (tIdx == -1) {
        printf("  [Error] Linked train '%s' not found.\n", schedules[sIdx].trainId);
        return;
    }

    displaySeatMap(&schedules[sIdx], &trains[tIdx]);
}

/* Option 5: Reserve Ticket */
void reserveTicket(void) {
    printf("\n============================================================\n");
    printf("                    5. RESERVE TICKET\n");
    printf("============================================================\n");

    if (passengerCount == 0) {
        printf("  [Error] No passengers registered. Register a passenger first (Option 1).\n");
        return;
    }
    if (scheduleCount == 0) {
        printf("  [Error] No train schedules available. Add a train schedule first (Option 2).\n");
        return;
    }
    if (ticketCount >= MAX_TICKETS) {
        printf("  [Error] Active ticket capacity (%d) reached.\n", MAX_TICKETS);
        return;
    }

    char passengerId[20];
    if (!readValidatedString("Enter Passenger ID: ", passengerId,
                             sizeof(passengerId), 0, 18)) {
        return;
    }
    int pIdx = findPassengerById(passengerId);
    if (pIdx == -1) {
        printf("  [Error] Passenger ID '%s' not found.\n", passengerId);
        return;
    }
    const Passenger *p = &passengers[pIdx];
    printf("  Passenger: %s (%s) | Category: %s | Priority: #%d | Discount: %.0f%%\n",
           p->passengerId, p->name, passengerCategoryToStr(p->category),
           getPassengerPriorityRank(p->category) + 1,
           getPassengerDiscountRate(p->category));

    displayAllSchedulesBrief(1);

    char schedId[20];
    if (!readValidatedString("\nEnter Schedule ID to book: ", schedId,
                             sizeof(schedId), 0, 18)) {
        return;
    }
    int sIdx = findScheduleById(schedId);
    if (sIdx == -1) {
        printf("  [Error] Schedule ID '%s' not found.\n", schedId);
        return;
    }
    if (schedules[sIdx].status != SCHED_ACTIVE) {
        printf("  [Error] Schedule '%s' is already COMPLETED and closed for booking.\n",
               schedules[sIdx].scheduleId);
        return;
    }
    int tIdx = findTrainById(schedules[sIdx].trainId);
    if (tIdx == -1) {
        printf("  [Error] Linked train '%s' not found.\n", schedules[sIdx].trainId);
        return;
    }
    const Schedule *sched = &schedules[sIdx];
    const Train *train = &trains[tIdx];

    /* Business Rule: A passenger cannot reserve the same journey twice. */
    int dupIdx = findPassengerTicketOnSchedule(p->passengerId, sched->scheduleId);
    if (dupIdx != -1) {
        printf("\n  [Blocked - Duplicate Journey] Passenger %s already has active Ticket %s (%s) on schedule %s.\n",
               p->passengerId, tickets[dupIdx].ticketId,
               ticketStatusToStr(tickets[dupIdx].status), sched->scheduleId);
        return;
    }

    int occupied = countConfirmedSeats(sched->scheduleId);
    int prioCap = getPrioritySeatCount(train->seatCapacity);

    double basePrice = train->ticketPrice;
    double discountRate = getPassengerDiscountRate(p->category);
    double discountAmount = basePrice * (discountRate / 100.0);
    double finalAmount = basePrice - discountAmount;

    Ticket tkt;
    memset(&tkt, 0, sizeof(tkt));
    snprintf(tkt.ticketId, sizeof(tkt.ticketId), "TKT%04d", nextTicketSeq++);
    safeCopyStr(tkt.scheduleId, sizeof(tkt.scheduleId), sched->scheduleId);
    safeCopyStr(tkt.trainId, sizeof(tkt.trainId), train->trainId);
    safeCopyStr(tkt.passengerId, sizeof(tkt.passengerId), p->passengerId);
    tkt.passengerCategory = p->category;
    tkt.priorityRank = getPassengerPriorityRank(p->category);
    getCurrentDateStr(tkt.bookingDate, sizeof(tkt.bookingDate));
    tkt.basePrice = basePrice;
    tkt.discountRate = discountRate;
    tkt.discountAmount = discountAmount;
    tkt.finalAmount = finalAmount;

    if (occupied >= train->seatCapacity) {
        /* Business Rule: If all seats are occupied, maintain a waiting list. */
        printf("\n  [Train Full] All %d/%d seats on %s (%s) are currently occupied.\n",
               occupied, train->seatCapacity, sched->scheduleId, train->trainName);
        if (!readYesNo("Add passenger to the Priority Waiting List? (Y/N): ")) {
            nextTicketSeq--;
            printf("  Reservation cancelled by user.\n");
            return;
        }
        tkt.seatNumber = 0;
        tkt.seatZone = ZONE_NONE;
        tkt.status = TKT_WAITLISTED;
        tkt.waitlistOrder = nextWaitlistSeq++;

        tickets[ticketCount++] = tkt;
        if (saveTickets()) {
            printf("\n  [Waitlisted] Ticket %s added to Priority Waiting List (Priority #%d: %s).\n",
                   tkt.ticketId, tkt.priorityRank + 1,
                   passengerCategoryToStr(tkt.passengerCategory));
            printFormattedTicket(&tkt);
        }
        return;
    }

    /* Seats are available: allocate automatically or allow manual seat selection */
    printf("\n  Available Seats: %d / %d (Priority Zone 1-%d: %d free | General Zone %d-%d: %d free)\n",
           train->seatCapacity - occupied, train->seatCapacity, prioCap,
           countFreePrioritySeats(sched->scheduleId, train->seatCapacity),
           prioCap + 1, train->seatCapacity,
           countFreeGeneralSeats(sched->scheduleId, train->seatCapacity));
    if (p->category == PASS_DISABLED) {
        printf("  [Disabled Priority Seating] Auto-allocation (0) assigns Priority Zone Seats 1-%d first.\n",
               prioCap);
    }

    int allocatedSeat = 0;
    SeatZone allocatedZone = ZONE_GENERAL;
    char errMsg[180];

    while (1) {
        char seatPrompt[120];
        snprintf(seatPrompt, sizeof(seatPrompt),
                 "Enter Seat Number (1-%d) or 0 for Auto-Allocate (or -1 to Cancel): ",
                 train->seatCapacity);
        int reqSeat = readIntInRange(seatPrompt, -1, train->seatCapacity);
        if (reqSeat == -1) {
            nextTicketSeq--;
            printf("  Reservation cancelled.\n");
            return;
        }
        if (allocateSeatForPassenger(sched->scheduleId, train->seatCapacity,
                                     p->category, reqSeat, &allocatedSeat,
                                     &allocatedZone, errMsg, sizeof(errMsg))) {
            break;
        }
        printf("  [Error] %s\n", errMsg);
    }

    tkt.seatNumber = allocatedSeat;
    tkt.seatZone = allocatedZone;
    tkt.status = TKT_CONFIRMED;
    tkt.waitlistOrder = 0;

    tickets[ticketCount++] = tkt;
    if (saveTickets()) {
        printf("\n  [Success] Ticket %s CONFIRMED! Seat #%d (%s) allocated.\n",
               tkt.ticketId, tkt.seatNumber, seatZoneToStr(tkt.seatZone));
        printFormattedTicket(&tkt);
    }
}

/* Option 6: Cancel Ticket */
void cancelTicket(void) {
    printf("\n============================================================\n");
    printf("                     6. CANCEL TICKET\n");
    printf("============================================================\n");

    if (ticketCount == 0) {
        printf("  There are no active reservations to cancel.\n");
        return;
    }

    char ticketId[20];
    if (!readValidatedString("Enter Ticket ID to cancel (e.g., TKT0001): ",
                             ticketId, sizeof(ticketId), 0, 18)) {
        return;
    }

    int idx = findActiveTicketById(ticketId);
    if (idx == -1) {
        int histIdx = findHistoryTicketById(ticketId);
        if (histIdx != -1) {
            printf("  [Error] Ticket '%s' is already archived as %s.\n",
                   ticketHistory[histIdx].ticketId,
                   ticketStatusToStr(ticketHistory[histIdx].finalStatus));
        } else {
            printf("  [Error] Ticket ID '%s' not found.\n", ticketId);
        }
        return;
    }

    Ticket cancelled = tickets[idx];
    printFormattedTicket(&cancelled);

    if (!readYesNo("Confirm cancellation of this ticket? (Y/N): ")) {
        printf("  Cancellation aborted.\n");
        return;
    }

    char reason[120];
    if (!readValidatedString("Enter cancellation reason (optional, Press Enter to skip): ",
                             reason, sizeof(reason), 1, 118)) {
        return;
    }
    if (reason[0] == '\0') {
        safeCopyStr(reason, sizeof(reason), "Passenger requested cancellation");
    }

    /* Build append-only history record */
    TicketHistory hist;
    memset(&hist, 0, sizeof(hist));
    safeCopyStr(hist.ticketId, sizeof(hist.ticketId), cancelled.ticketId);
    safeCopyStr(hist.scheduleId, sizeof(hist.scheduleId), cancelled.scheduleId);
    safeCopyStr(hist.trainId, sizeof(hist.trainId), cancelled.trainId);
    safeCopyStr(hist.passengerId, sizeof(hist.passengerId), cancelled.passengerId);
    hist.passengerCategory = cancelled.passengerCategory;
    hist.priorityRank = cancelled.priorityRank;
    hist.seatNumber = cancelled.seatNumber;
    hist.seatZone = cancelled.seatZone;
    safeCopyStr(hist.bookingDate, sizeof(hist.bookingDate), cancelled.bookingDate);
    getCurrentDateStr(hist.archiveDate, sizeof(hist.archiveDate));
    hist.basePrice = cancelled.basePrice;
    hist.discountRate = cancelled.discountRate;
    hist.discountAmount = cancelled.discountAmount;
    hist.finalAmount = cancelled.finalAmount;
    hist.finalStatus = TKT_CANCELLED;
    safeCopyStr(hist.remarks, sizeof(hist.remarks), reason);

    /* Remove ticket from active tickets[] array */
    for (int i = idx; i < ticketCount - 1; i++) {
        tickets[i] = tickets[i + 1];
    }
    ticketCount--;

    /* Record in in-memory history and append to ticket_history.txt */
    if (historyCount < MAX_HISTORY) {
        ticketHistory[historyCount++] = hist;
    }
    appendTicketHistory(&hist);

    printf("\n  [Cancelled] Ticket %s moved to '%s'.\n", cancelled.ticketId,
           FILE_TICKET_HISTORY);

    /* Business Rule: Cancelled seats are made available again and promoted to waitlist */
    if (cancelled.status == TKT_CONFIRMED && cancelled.seatNumber > 0) {
        printf("  Seat #%d on schedule %s has been released.\n",
               cancelled.seatNumber, cancelled.scheduleId);

        int promotedIdx = promoteHighestPriorityWaitlist(cancelled.scheduleId,
                                                         cancelled.seatNumber);
        if (promotedIdx != -1) {
            const Ticket *prom = &tickets[promotedIdx];
            int pIdx = findPassengerById(prom->passengerId);
            const char *pName = (pIdx != -1) ? passengers[pIdx].name : "Unknown";
            printf("\n  [WAITLIST AUTO-PROMOTED]\n");
            printf("  Ticket %s | Passenger: %s (%s - %s, Priority #%d)\n",
                   prom->ticketId, prom->passengerId, pName,
                   passengerCategoryToStr(prom->passengerCategory),
                   prom->priorityRank + 1);
            printf("  Allocated Seat #%d (%s) | Payable: Rs. %.2f\n",
                   prom->seatNumber, seatZoneToStr(prom->seatZone),
                   prom->finalAmount);
        } else {
            printf("  No waitlisted passengers on %s. Seat #%d is now available for booking.\n",
                   cancelled.scheduleId, cancelled.seatNumber);
        }
    }

    saveTickets();
}

/* Option 7 Helper: Complete a Journey Schedule and Archive Tickets to History */
void completeScheduleJourney(void) {
    printf("\n--- COMPLETE JOURNEY SCHEDULE ---\n");
    displayAllSchedulesBrief(1);

    char schedId[20];
    if (!readValidatedString("\nEnter Active Schedule ID to mark COMPLETED: ",
                             schedId, sizeof(schedId), 0, 18)) {
        return;
    }
    int sIdx = findScheduleById(schedId);
    if (sIdx == -1) {
        printf("  [Error] Schedule ID '%s' not found.\n", schedId);
        return;
    }
    if (schedules[sIdx].status != SCHED_ACTIVE) {
        printf("  [Error] Schedule '%s' is already COMPLETED.\n",
               schedules[sIdx].scheduleId);
        return;
    }

    int confCount = countConfirmedSeats(schedules[sIdx].scheduleId);
    int wlCount = countWaitlistedPassengers(schedules[sIdx].scheduleId);
    printf("  Schedule %s has %d confirmed ticket(s) and %d waitlisted ticket(s).\n",
           schedules[sIdx].scheduleId, confCount, wlCount);
    if (!readYesNo("Archive confirmed tickets as COMPLETED and close schedule? (Y/N): ")) {
        return;
    }

    char today[12];
    getCurrentDateStr(today, sizeof(today));
    int archivedCompleted = 0;
    int archivedCancelled = 0;

    int writeIdx = 0;
    for (int i = 0; i < ticketCount; i++) {
        if (equalsIgnoreCase(tickets[i].scheduleId, schedules[sIdx].scheduleId)) {
            TicketHistory hist;
            memset(&hist, 0, sizeof(hist));
            safeCopyStr(hist.ticketId, sizeof(hist.ticketId), tickets[i].ticketId);
            safeCopyStr(hist.scheduleId, sizeof(hist.scheduleId),
                        tickets[i].scheduleId);
            safeCopyStr(hist.trainId, sizeof(hist.trainId), tickets[i].trainId);
            safeCopyStr(hist.passengerId, sizeof(hist.passengerId),
                        tickets[i].passengerId);
            hist.passengerCategory = tickets[i].passengerCategory;
            hist.priorityRank = tickets[i].priorityRank;
            hist.seatNumber = tickets[i].seatNumber;
            hist.seatZone = tickets[i].seatZone;
            safeCopyStr(hist.bookingDate, sizeof(hist.bookingDate),
                        tickets[i].bookingDate);
            safeCopyStr(hist.archiveDate, sizeof(hist.archiveDate), today);
            hist.basePrice = tickets[i].basePrice;
            hist.discountRate = tickets[i].discountRate;
            hist.discountAmount = tickets[i].discountAmount;
            hist.finalAmount = tickets[i].finalAmount;

            if (tickets[i].status == TKT_CONFIRMED) {
                hist.finalStatus = TKT_COMPLETED;
                safeCopyStr(hist.remarks, sizeof(hist.remarks),
                            "Journey completed");
                archivedCompleted++;
            } else {
                hist.finalStatus = TKT_CANCELLED;
                safeCopyStr(hist.remarks, sizeof(hist.remarks),
                            "Journey departed while waitlisted");
                archivedCancelled++;
            }

            if (historyCount < MAX_HISTORY) {
                ticketHistory[historyCount++] = hist;
            }
            appendTicketHistory(&hist);
        } else {
            tickets[writeIdx++] = tickets[i];
        }
    }
    ticketCount = writeIdx;
    schedules[sIdx].status = SCHED_COMPLETED;

    saveSchedules();
    saveTickets();

    printf("\n  [Success] Schedule %s marked COMPLETED.\n",
           schedules[sIdx].scheduleId);
    printf("  Archived to '%s': %d COMPLETED, %d WAITLIST-CANCELLED.\n",
           FILE_TICKET_HISTORY, archivedCompleted, archivedCancelled);
}

/* Option 7: View / Print / Search Tickets */
void viewTicketMenu(void) {
    printf("\n============================================================\n");
    printf("             7. VIEW, PRINT & SEARCH TICKETS\n");
    printf("============================================================\n");
    printf("  1. Print Ticket by Ticket ID (Active or Archived)\n");
    printf("  2. Search Reservations by Passenger ID\n");
    printf("  3. Search Reservations by Schedule ID\n");
    printf("  4. List All Active Reservations\n");
    printf("  5. View Ticket History (Cancelled & Completed)\n");
    printf("  6. Complete a Journey Schedule (Archive Active Tickets)\n");
    printf("  7. Back to Main Menu\n");

    int sub = readIntInRange("\nSelect option (1-7): ", 1, 7);
    if (sub == 1) {
        char ticketId[20];
        if (!readValidatedString("Enter Ticket ID: ", ticketId, sizeof(ticketId),
                                 0, 18)) {
            return;
        }
        int idx = findActiveTicketById(ticketId);
        if (idx != -1) {
            printFormattedTicket(&tickets[idx]);
            return;
        }
        int hIdx = findHistoryTicketById(ticketId);
        if (hIdx != -1) {
            printFormattedHistoryTicket(&ticketHistory[hIdx]);
            return;
        }
        printf("  [Not Found] Ticket ID '%s' does not exist.\n", ticketId);
    } else if (sub == 2) {
        char passId[20];
        if (!readValidatedString("Enter Passenger ID: ", passId, sizeof(passId),
                                 0, 18)) {
            return;
        }
        int pIdx = findPassengerById(passId);
        if (pIdx == -1) {
            printf("  [Error] Passenger ID '%s' not found.\n", passId);
            return;
        }
        printf("\nPassenger: %s - %s (%s, %.0f%% Discount)\n",
               passengers[pIdx].passengerId, passengers[pIdx].name,
               passengerCategoryToStr(passengers[pIdx].category),
               getPassengerDiscountRate(passengers[pIdx].category));

        int activeFound = 0;
        printf("\n--- Active Reservations ---\n");
        for (int i = 0; i < ticketCount; i++) {
            if (equalsIgnoreCase(tickets[i].passengerId, passId)) {
                printf("  %s | Sched: %-7s | Seat: %-4d (%-8s) | Status: %-10s | Payable: Rs. %.2f\n",
                       tickets[i].ticketId, tickets[i].scheduleId,
                       tickets[i].seatNumber, seatZoneToStr(tickets[i].seatZone),
                       ticketStatusToStr(tickets[i].status),
                       tickets[i].finalAmount);
                activeFound++;
            }
        }
        if (activeFound == 0) {
            printf("  (None)\n");
        }

        int histFound = 0;
        printf("\n--- Historical Tickets (Cancelled / Completed) ---\n");
        for (int i = 0; i < historyCount; i++) {
            if (equalsIgnoreCase(ticketHistory[i].passengerId, passId)) {
                printf("  %s | Sched: %-7s | Seat: %-4d | Final: %-9s | Rs. %.2f | %s\n",
                       ticketHistory[i].ticketId, ticketHistory[i].scheduleId,
                       ticketHistory[i].seatNumber,
                       ticketStatusToStr(ticketHistory[i].finalStatus),
                       ticketHistory[i].finalAmount, ticketHistory[i].remarks);
                histFound++;
            }
        }
        if (histFound == 0) {
            printf("  (None)\n");
        }
    } else if (sub == 3) {
        char schedId[20];
        if (!readValidatedString("Enter Schedule ID: ", schedId, sizeof(schedId),
                                 0, 18)) {
            return;
        }
        if (findScheduleById(schedId) == -1) {
            printf("  [Error] Schedule ID '%s' not found.\n", schedId);
            return;
        }
        int found = 0;
        printf("\nActive Reservations for Schedule %s:\n", schedId);
        printf("+---------+--------+----------------------+----------------+------+----------+------------+------------+\n");
        printf("| Ticket  | PassID | Passenger Name       | Category       | Seat | Zone     | Status     | Payable    |\n");
        printf("+---------+--------+----------------------+----------------+------+----------+------------+------------+\n");
        for (int i = 0; i < ticketCount; i++) {
            if (equalsIgnoreCase(tickets[i].scheduleId, schedId)) {
                int pIdx = findPassengerById(tickets[i].passengerId);
                const char *pName = (pIdx != -1) ? passengers[pIdx].name : "Unknown";
                printf("| %-7s | %-6s | %-20.20s | %-14s | %4d | %-8s | %-10s | %10.2f |\n",
                       tickets[i].ticketId, tickets[i].passengerId, pName,
                       passengerCategoryToStr(tickets[i].passengerCategory),
                       tickets[i].seatNumber, seatZoneToStr(tickets[i].seatZone),
                       ticketStatusToStr(tickets[i].status),
                       tickets[i].finalAmount);
                found++;
            }
        }
        printf("+---------+--------+----------------------+----------------+------+----------+------------+------------+\n");
        printf("  Total active reservations on %s: %d\n", schedId, found);
    } else if (sub == 4) {
        printf("\nAll Active Reservations (%d):\n", ticketCount);
        printf("+---------+---------+--------+----------------------+----------------+------+----------+------------+------------+\n");
        printf("| Ticket  | SchedID | PassID | Passenger Name       | Category       | Seat | Zone     | Status     | Payable    |\n");
        printf("+---------+---------+--------+----------------------+----------------+------+----------+------------+------------+\n");
        for (int i = 0; i < ticketCount; i++) {
            int pIdx = findPassengerById(tickets[i].passengerId);
            const char *pName = (pIdx != -1) ? passengers[pIdx].name : "Unknown";
            printf("| %-7s | %-7s | %-6s | %-20.20s | %-14s | %4d | %-8s | %-10s | %10.2f |\n",
                   tickets[i].ticketId, tickets[i].scheduleId,
                   tickets[i].passengerId, pName,
                   passengerCategoryToStr(tickets[i].passengerCategory),
                   tickets[i].seatNumber, seatZoneToStr(tickets[i].seatZone),
                   ticketStatusToStr(tickets[i].status), tickets[i].finalAmount);
        }
        printf("+---------+---------+--------+----------------------+----------------+------+----------+------------+------------+\n");
    } else if (sub == 5) {
        printf("\nTicket History - Cancelled & Completed (%d):\n", historyCount);
        printf("+---------+---------+--------+----------------+------+-----------+------------+------------+-----------------------+\n");
        printf("| Ticket  | SchedID | PassID | Category       | Seat | Status    | Archived   | Payable    | Remarks               |\n");
        printf("+---------+---------+--------+----------------+------+-----------+------------+------------+-----------------------+\n");
        for (int i = 0; i < historyCount; i++) {
            const TicketHistory *h = &ticketHistory[i];
            printf("| %-7s | %-7s | %-6s | %-14s | %4d | %-9s | %-10s | %10.2f | %-21.21s |\n",
                   h->ticketId, h->scheduleId, h->passengerId,
                   passengerCategoryToStr(h->passengerCategory), h->seatNumber,
                   ticketStatusToStr(h->finalStatus), h->archiveDate,
                   h->finalAmount, h->remarks);
        }
        printf("+---------+---------+--------+----------------+------+-----------+------------+------------+-----------------------+\n");
    } else if (sub == 6) {
        completeScheduleJourney();
    }
}

/* Option 8: View Waiting List (Priority Sorted) */
void viewWaitingList(void) {
    printf("\n============================================================\n");
    printf("                    8. VIEW WAITING LIST\n");
    printf("============================================================\n");

    char schedFilter[20];
    if (!readLine("Enter Schedule ID to filter (Press Enter for ALL schedules): ",
                  schedFilter, sizeof(schedFilter))) {
        return;
    }

    int indices[MAX_TICKETS];
    int wlCount = 0;
    for (int i = 0; i < ticketCount; i++) {
        if (tickets[i].status == TKT_WAITLISTED) {
            if (schedFilter[0] == '\0' ||
                equalsIgnoreCase(tickets[i].scheduleId, schedFilter)) {
                indices[wlCount++] = i;
            }
        }
    }

    if (wlCount == 0) {
        printf("\n  Waiting list is currently empty%s%s.\n",
               schedFilter[0] != '\0' ? " for schedule " : "", schedFilter);
        return;
    }

    /* Sort by Schedule ID, then Priority Rank (0..4), then Waitlist Order (FIFO) */
    for (int i = 0; i < wlCount - 1; i++) {
        for (int j = i + 1; j < wlCount; j++) {
            const Ticket *a = &tickets[indices[i]];
            const Ticket *b = &tickets[indices[j]];
            int cmpSched = strcmp(a->scheduleId, b->scheduleId);
            int swap = 0;
            if (cmpSched > 0) {
                swap = 1;
            } else if (cmpSched == 0) {
                if (a->priorityRank > b->priorityRank) {
                    swap = 1;
                } else if (a->priorityRank == b->priorityRank &&
                           a->waitlistOrder > b->waitlistOrder) {
                    swap = 1;
                }
            }
            if (swap) {
                int tmp = indices[i];
                indices[i] = indices[j];
                indices[j] = tmp;
            }
        }
    }

    printf("\nPriority Order: Disabled (1) > VIP (2) > Senior Citizen (3) > Regular (4) > Student (5)\n");
    printf("+-----+---------+---------+--------+----------------------+----------------+------+------------+------------+\n");
    printf("| Pos | Ticket  | SchedID | PassID | Passenger Name       | Category       | Prio | Booked On  | Payable    |\n");
    printf("+-----+---------+---------+--------+----------------------+----------------+------+------------+------------+\n");

    int pos = 0;
    char currentSched[20] = "";
    for (int i = 0; i < wlCount; i++) {
        const Ticket *t = &tickets[indices[i]];
        if (!equalsIgnoreCase(currentSched, t->scheduleId)) {
            safeCopyStr(currentSched, sizeof(currentSched), t->scheduleId);
            pos = 1;
        } else {
            pos++;
        }
        int pIdx = findPassengerById(t->passengerId);
        const char *pName = (pIdx != -1) ? passengers[pIdx].name : "Unknown";
        printf("| #%2d | %-7s | %-7s | %-6s | %-20.20s | %-14s |  #%d  | %-10s | %10.2f |\n",
               pos, t->ticketId, t->scheduleId, t->passengerId, pName,
               passengerCategoryToStr(t->passengerCategory),
               t->priorityRank + 1, t->bookingDate, t->finalAmount);
    }
    printf("+-----+---------+---------+--------+----------------------+----------------+------+------------+------------+\n");
    printf("  Total waitlisted passengers shown: %d\n", wlCount);
}

/* Option 9: View Revenue & Passenger Statistics */
void viewRevenueStatistics(void) {
    printf("\n============================================================\n");
    printf("              9. REVENUE & PASSENGER STATISTICS\n");
    printf("============================================================\n");

    char today[12];
    getCurrentDateStr(today, sizeof(today));
    char targetDate[12];
    char prompt[90];
    snprintf(prompt, sizeof(prompt),
             "Enter Date for Daily Revenue YYYY-MM-DD (Press Enter for '%s'): ",
             today);
    if (!readValidDate(prompt, targetDate, sizeof(targetDate), today)) {
        return;
    }

    /* Seat & schedule metrics across active schedules */
    int activeSchedules = 0;
    int completedSchedules = 0;
    int totalActiveCapacity = 0;
    int totalOccupiedSeats = 0;
    int totalWaitlist = 0;

    for (int i = 0; i < scheduleCount; i++) {
        if (schedules[i].status == SCHED_ACTIVE) {
            activeSchedules++;
            int tIdx = findTrainById(schedules[i].trainId);
            if (tIdx != -1) {
                totalActiveCapacity += trains[tIdx].seatCapacity;
            }
            totalOccupiedSeats += countConfirmedSeats(schedules[i].scheduleId);
            totalWaitlist += countWaitlistedPassengers(schedules[i].scheduleId);
        } else {
            completedSchedules++;
        }
    }
    int totalAvailableSeats = totalActiveCapacity - totalOccupiedSeats;

    /* Revenue metrics (Daily & All-Time, Confirmed + Completed) */
    double dailyGross = 0.0, dailyDiscount = 0.0, dailyNet = 0.0;
    int dailyTickets = 0;

    double allGross = 0.0, allDiscount = 0.0, allNet = 0.0;
    int confirmedCount = 0;
    int completedTickets = 0;
    int cancelledTickets = 0;

    int catReg[NUM_PASSENGER_CATEGORIES] = {0};
    int catConf[NUM_PASSENGER_CATEGORIES] = {0};
    int catWl[NUM_PASSENGER_CATEGORIES] = {0};
    int catComp[NUM_PASSENGER_CATEGORIES] = {0};
    double catDisc[NUM_PASSENGER_CATEGORIES] = {0.0};
    double catRev[NUM_PASSENGER_CATEGORIES] = {0.0};

    for (int i = 0; i < passengerCount; i++) {
        int c = (int)passengers[i].category;
        if (c >= 0 && c < NUM_PASSENGER_CATEGORIES) {
            catReg[c]++;
        }
    }

    for (int i = 0; i < ticketCount; i++) {
        const Ticket *t = &tickets[i];
        int c = (int)t->passengerCategory;
        if (t->status == TKT_CONFIRMED) {
            confirmedCount++;
            allGross += t->basePrice;
            allDiscount += t->discountAmount;
            allNet += t->finalAmount;
            if (c >= 0 && c < NUM_PASSENGER_CATEGORIES) {
                catConf[c]++;
                catDisc[c] += t->discountAmount;
                catRev[c] += t->finalAmount;
            }
            if (strcmp(t->bookingDate, targetDate) == 0) {
                dailyTickets++;
                dailyGross += t->basePrice;
                dailyDiscount += t->discountAmount;
                dailyNet += t->finalAmount;
            }
        } else if (t->status == TKT_WAITLISTED) {
            if (c >= 0 && c < NUM_PASSENGER_CATEGORIES) {
                catWl[c]++;
            }
        }
    }

    for (int i = 0; i < historyCount; i++) {
        const TicketHistory *h = &ticketHistory[i];
        int c = (int)h->passengerCategory;
        if (h->finalStatus == TKT_COMPLETED) {
            completedTickets++;
            allGross += h->basePrice;
            allDiscount += h->discountAmount;
            allNet += h->finalAmount;
            if (c >= 0 && c < NUM_PASSENGER_CATEGORIES) {
                catComp[c]++;
                catDisc[c] += h->discountAmount;
                catRev[c] += h->finalAmount;
            }
            if (strcmp(h->bookingDate, targetDate) == 0) {
                dailyTickets++;
                dailyGross += h->basePrice;
                dailyDiscount += h->discountAmount;
                dailyNet += h->finalAmount;
            }
        } else if (h->finalStatus == TKT_CANCELLED) {
            cancelledTickets++;
        }
    }

    printf("\n--- SYSTEM & SEAT SUMMARY ---\n");
    printf("  Registered Passengers   : %d\n", passengerCount);
    printf("  Registered Trains       : %d\n", trainCount);
    printf("  Schedules               : %d Active | %d Completed\n",
           activeSchedules, completedSchedules);
    printf("  Active Seat Capacity    : %d Total | %d Occupied | %d Available\n",
           totalActiveCapacity, totalOccupiedSeats, totalAvailableSeats);
    printf("  Waiting-List Passengers : %d\n", totalWaitlist);
    printf("  Ticket Counts           : %d Confirmed | %d Completed | %d Cancelled\n",
           confirmedCount, completedTickets, cancelledTickets);

    printf("\n--- REVENUE REPORT ---\n");
    printf("  Daily Revenue (%s)  : %d ticket(s) | Gross Rs. %.2f | Discount Rs. %.2f | Net Rs. %.2f\n",
           targetDate, dailyTickets, dailyGross, dailyDiscount, dailyNet);
    printf("  All-Time Net Revenue    : %d ticket(s) | Gross Rs. %.2f | Discount Rs. %.2f | Net Rs. %.2f\n",
           confirmedCount + completedTickets, allGross, allDiscount, allNet);

    /* Train-wise Passenger & Revenue Statistics */
    printf("\n--- TRAIN-WISE PASSENGER & REVENUE STATISTICS ---\n");
    printf("+--------+--------------------+------------+-----+------+-----+-------+----+------+------+-------------+\n");
    printf("| Train  | Train Name         | Type       | Cap | ActS | Occ | Avail | WL | Comp | Canc | Revenue(Rs) |\n");
    printf("+--------+--------------------+------------+-----+------+-----+-------+----+------+------+-------------+\n");
    for (int i = 0; i < trainCount; i++) {
        const Train *tr = &trains[i];
        int trActSched = 0;
        int trOcc = 0;
        int trWl = 0;
        int trComp = 0;
        int trCanc = 0;
        double trRev = 0.0;

        for (int s = 0; s < scheduleCount; s++) {
            if (equalsIgnoreCase(schedules[s].trainId, tr->trainId) &&
                schedules[s].status == SCHED_ACTIVE) {
                trActSched++;
            }
        }
        for (int t = 0; t < ticketCount; t++) {
            if (equalsIgnoreCase(tickets[t].trainId, tr->trainId)) {
                if (tickets[t].status == TKT_CONFIRMED) {
                    trOcc++;
                    trRev += tickets[t].finalAmount;
                } else if (tickets[t].status == TKT_WAITLISTED) {
                    trWl++;
                }
            }
        }
        for (int h = 0; h < historyCount; h++) {
            if (equalsIgnoreCase(ticketHistory[h].trainId, tr->trainId)) {
                if (ticketHistory[h].finalStatus == TKT_COMPLETED) {
                    trComp++;
                    trRev += ticketHistory[h].finalAmount;
                } else if (ticketHistory[h].finalStatus == TKT_CANCELLED) {
                    trCanc++;
                }
            }
        }
        int trAvail = (trActSched * tr->seatCapacity) - trOcc;
        printf("| %-6s | %-18.18s | %-10s | %3d | %4d | %3d | %5d | %2d | %4d | %4d | %11.2f |\n",
               tr->trainId, tr->trainName, trainTypeToStr(tr->type),
               tr->seatCapacity, trActSched, trOcc, trAvail, trWl, trComp,
               trCanc, trRev);
    }
    printf("+--------+--------------------+------------+-----+------+-----+-------+----+------+------+-------------+\n");

    /* Passenger Category Statistics */
    printf("\n--- PASSENGER CATEGORY STATISTICS ---\n");
    printf("+----------------+-----+------+----+------+---------------+---------------+\n");
    printf("| Category       | Reg | Conf | WL | Comp | Discounts(Rs) | Net Rev (Rs)  |\n");
    printf("+----------------+-----+------+----+------+---------------+---------------+\n");
    for (int c = 0; c < NUM_PASSENGER_CATEGORIES; c++) {
        printf("| %-14s | %3d | %4d | %2d | %4d | %13.2f | %13.2f |\n",
               passengerCategoryToStr((PassengerCategory)c), catReg[c],
               catConf[c], catWl[c], catComp[c], catDisc[c], catRev[c]);
    }
    printf("+----------------+-----+------+----+------+---------------+---------------+\n");
}

void displayMainMenu(void) {
    printf("\nRAILWAY RESERVATION SYSTEM\n");
    printf("==========================\n\n");
    printf("1. Register Passenger\n");
    printf("2. Add Train\n");
    printf("3. Search Trains\n");
    printf("4. Check Seat Availability\n");
    printf("5. Reserve Ticket\n");
    printf("6. Cancel Ticket\n");
    printf("7. View Ticket\n");
    printf("8. View Waiting List\n");
    printf("9. View Revenue Statistics\n");
    printf("10. Exit\n");
}

/* ============================================================================
 * 12. MAIN FUNCTION
 * ============================================================================ */

int main(void) {
    loadAllData();

    printf("======================================================================\n");
    printf("         RAILWAY TICKET RESERVATION SYSTEM (PAPER 07 - C)\n");
    printf("======================================================================\n");
    printf(" Restored Data -> Passengers: %d | Trains: %d | Schedules: %d | Active Tickets: %d | History: %d\n",
           passengerCount, trainCount, scheduleCount, ticketCount, historyCount);
    printf("======================================================================\n");

    int choice = 0;
    do {
        displayMainMenu();
        choice = readIntInRange("\nEnter your choice (1-10): ", 1, 10);
        if (choice == -1) {
            printf("\nInput stream ended. Saving state data...\n");
            saveAllStateData();
            break;
        }

        switch (choice) {
            case 1:
                registerPassenger();
                break;
            case 2:
                addTrainAndScheduleMenu();
                break;
            case 3:
                searchTrains();
                break;
            case 4:
                checkSeatAvailability();
                break;
            case 5:
                reserveTicket();
                break;
            case 6:
                cancelTicket();
                break;
            case 7:
                viewTicketMenu();
                break;
            case 8:
                viewWaitingList();
                break;
            case 9:
                viewRevenueStatistics();
                break;
            case 10:
                saveAllStateData();
                printf("\nAll state files saved (ticket_history.txt preserved). Goodbye!\n");
                break;
            default:
                break;
        }
    } while (choice != 10);

    return 0;
}
