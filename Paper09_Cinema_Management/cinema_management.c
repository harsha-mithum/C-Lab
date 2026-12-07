/*
 * ============================================================================
 * Paper 09 - Cinema Ticket Booking and Seat Management System
 * C Programming Final Practical Examination
 * ============================================================================
 * Features:
 *   - 4 Cinema Halls with Fixed Capacities & 2D Row/Column Seat Maps:
 *       Hall 1 : 100 seats (10 rows x 10 cols: Normal 30, Silver 30, Gold 20, Platinum 20)
 *       Hall 2 :  80 seats ( 8 rows x 10 cols: Normal 20, Silver 20, Gold 20, Platinum 20)
 *       Hall 3 :  60 seats ( 6 rows x 10 cols: Normal 20, Silver 20, Gold 10, Platinum 10)
 *       Hall 4 :  50 seats ( 5 rows x 10 cols: Normal 20, Silver 10, Gold 10, Platinum 10)
 *   - 4 Seat Categories & Ticket Prices:
 *       Platinum : Rs. 2,000
 *       Gold     : Rs. 1,500
 *       Silver   : Rs. 1,000
 *       Normal   : Rs.   700
 *   - 3 Customer Categories & Discounts:
 *       VIP     : 20% discount
 *       Student : 15% discount
 *       Regular :  0% discount
 *   - Business Rules:
 *       * A seat cannot be booked twice for the same show
 *       * Each show has a fixed hall capacity
 *       * A customer can book a maximum of 5 seats per transaction
 *       * A show cannot be booked after its starting time
 *       * Cancelled seats immediately become available again
 *       * Two shows in the same hall cannot overlap in time
 *   - Full Text File Persistence:
 *       movies.txt          (state file, atomic temp-file rewrite)
 *       halls.txt           (state file, atomic temp-file rewrite)
 *       shows.txt           (state file, atomic temp-file rewrite)
 *       customers.txt       (state file, atomic temp-file rewrite)
 *       bookings.txt        (active bookings state file, atomic temp-file rewrite)
 *       booking_history.txt (append-only historical log using "a" mode)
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

#define NUM_HALLS 4
#define NUM_SEAT_CATEGORIES 4
#define NUM_CUSTOMER_CATEGORIES 3

#define HALL_1_CAPACITY 100
#define HALL_2_CAPACITY 80
#define HALL_3_CAPACITY 60
#define HALL_4_CAPACITY 50

#define SEATS_PER_ROW 10
#define MAX_HALL_CAPACITY 100
#define MAX_SEATS_PER_BOOKING 5

#define PRICE_PLATINUM 2000.0
#define PRICE_GOLD 1500.0
#define PRICE_SILVER 1000.0
#define PRICE_NORMAL 700.0

#define DISCOUNT_VIP 20.0
#define DISCOUNT_STUDENT 15.0
#define DISCOUNT_REGULAR 0.0

#define SHOW_TURNOVER_BUFFER_MIN 15 /* Cleaning gap between shows in same hall */

#define MAX_MOVIES 200
#define MAX_CUSTOMERS 1000
#define MAX_SHOWS 500
#define MAX_BOOKINGS 3000
#define MAX_HISTORY 6000

#define FILE_MOVIES "movies.txt"
#define FILE_HALLS "halls.txt"
#define FILE_SHOWS "shows.txt"
#define FILE_CUSTOMERS "customers.txt"
#define FILE_BOOKINGS "bookings.txt"
#define FILE_BOOKING_HISTORY "booking_history.txt"

#define LINE_BUF_SIZE 1024

/* ============================================================================
 * 2. ENUMERATIONS & STRUCTURES
 * ============================================================================ */

typedef enum {
    SEAT_PLATINUM = 0, /* Rs. 2,000 */
    SEAT_GOLD = 1,     /* Rs. 1,500 */
    SEAT_SILVER = 2,   /* Rs. 1,000 */
    SEAT_NORMAL = 3    /* Rs.   700 */
} SeatCategory;

typedef enum {
    CUST_VIP = 0,     /* 20% discount */
    CUST_STUDENT = 1, /* 15% discount */
    CUST_REGULAR = 2  /*  0% discount */
} CustomerCategory;

typedef enum {
    BOOKING_ACTIVE = 0,
    BOOKING_CANCELLED = 1
} BookingStatus;

typedef struct {
    int hallId;       /* 1..4 */
    char name[30];    /* "Hall 1" .. "Hall 4" */
    int capacity;     /* 100, 80, 60, 50 */
    int rows;         /* capacity / SEATS_PER_ROW */
    int cols;         /* SEATS_PER_ROW (10) */
    int normalRows;   /* Front rows closest to screen */
    int silverRows;   /* Mid-front rows */
    int goldRows;     /* Mid-rear rows */
    int platinumRows; /* Rear premium rows */
} Hall;

typedef struct {
    char movieId[20];
    char title[80];
    char genre[40];
    char language[30];
    int durationMinutes;
    char rating[12];
} Movie;

typedef struct {
    char customerId[20];
    char name[60];
    char phone[25];
    char email[60];
    CustomerCategory category;
} Customer;

typedef struct {
    char showId[20];
    char movieId[20];
    int hallId;
    char showDate[12];  /* YYYY-MM-DD */
    char startTime[8];  /* HH:MM (24-hour) */
    int capacity;
    int bookedSeatsCount;
    unsigned char seatMap[MAX_HALL_CAPACITY]; /* 0 = Available, 1 = Booked */
} Show;

typedef struct {
    char bookingId[20];
    char showId[20];
    char customerId[20];
    CustomerCategory customerCategory;
    int seatCount;
    char seats[MAX_SEATS_PER_BOOKING][8]; /* Normalized codes, e.g. "I01" */
    double subtotal;
    double discountRate;
    double discountAmount;
    double finalAmount;
    char bookingTimestamp[24]; /* YYYY-MM-DD HH:MM */
    BookingStatus status;
} Booking;

typedef struct {
    char historyId[20];
    char bookingId[20];
    char eventType[16]; /* "BOOKED" or "CANCELLED" */
    char showId[20];
    char movieId[20];
    int hallId;
    char customerId[20];
    CustomerCategory customerCategory;
    int seatCount;
    char seatsList[48]; /* Comma-separated seat codes, e.g. "I01,I02" */
    double subtotal;
    double discountRate;
    double discountAmount;
    double finalAmount;
    char eventTimestamp[24]; /* YYYY-MM-DD HH:MM */
    char notes[100];
} BookingHistoryRecord;

/* ============================================================================
 * 3. GLOBAL STATE ARRAYS
 * ============================================================================ */

static Hall halls[NUM_HALLS];
static int hallCount = 0;

static Movie movies[MAX_MOVIES];
static int movieCount = 0;

static Customer customers[MAX_CUSTOMERS];
static int customerCount = 0;

static Show shows[MAX_SHOWS];
static int showCount = 0;

static Booking activeBookings[MAX_BOOKINGS];
static int activeBookingCount = 0;

static BookingHistoryRecord bookingHistory[MAX_HISTORY];
static int historyCount = 0;

static int nextMovieSeq = 1;
static int nextCustomerSeq = 1;
static int nextShowSeq = 1;
static int nextBookingSeq = 1;
static int nextHistorySeq = 1;

/* ============================================================================
 * 4. FUNCTION DECLARATIONS
 * ============================================================================ */

/* Conversion & Configuration Helpers */
const char *seatCategoryToStr(SeatCategory cat);
int strToSeatCategory(const char *str, SeatCategory *out);
double getSeatCategoryPrice(SeatCategory cat);

const char *customerCategoryToStr(CustomerCategory cat);
int strToCustomerCategory(const char *str, CustomerCategory *out);
double getCustomerDiscountRate(CustomerCategory cat);

const char *bookingStatusToStr(BookingStatus status);
int strToBookingStatus(const char *str, BookingStatus *out);

/* String, Seat Code, Date & Time Utilities */
void trimWhitespace(char *str);
int equalsIgnoreCase(const char *a, const char *b);
int containsIgnoreCase(const char *haystack, const char *needle);
int splitPipeFields(char *line, char *fields[], int maxFields);
int parseSeatListString(const char *csv, char seatsOut[][8], int maxSeats);
void formatSeatListString(const char seats[][8], int count, char *outBuf, size_t outSize);

int isLeapYear(int year);
int daysInMonth(int year, int month);
int parseDate(const char *dateStr, int *year, int *month, int *day);
int parseTimeSlot(const char *timeStr, int *hour, int *minute);
int timeSlotToMinutes(const char *timeStr);
void getCurrentDateStr(char *buf, size_t bufSize);
void getCurrentTimeStr(char *buf, size_t bufSize);
void getCurrentDateTimeStr(char *buf, size_t bufSize);
int isShowStarted(const Show *show);

int parseSeatCodeForHall(const Hall *hall, const char *input,
                         int *outRow, int *outCol, int *outIndex,
                         char *normalizedCode, size_t codeSize);
void seatIndexToCode(const Hall *hall, int seatIndex, char *codeOut, size_t codeSize);
SeatCategory getSeatCategoryForRow(const Hall *hall, int rowIndex);
SeatCategory getSeatCategoryForIndex(const Hall *hall, int seatIndex);

/* Safe Console Input Utilities */
int readLine(char *buf, size_t size);
int readIntInRange(const char *prompt, int minVal, int maxVal);
int readValidatedString(const char *prompt, char *out, size_t maxLen, int allowEmpty);
int readValidatedPhone(const char *prompt, char *out, size_t maxLen);
int readValidDate(const char *prompt, char *outDate, size_t size, const char *defaultDate);
int readValidTimeSlot(const char *prompt, char *outTime, size_t size);
int readYesNo(const char *prompt);

/* Lookup, Hall Init & Business Rule Helpers */
void initializeDefaultHalls(void);
int findHallIndexById(int hallId);
int findMovieIndexById(const char *movieId);
int findCustomerIndexById(const char *customerId);
int findShowIndexById(const char *showId);
int findActiveBookingIndexById(const char *bookingId);
int findHallShowOverlap(int hallId, const char *showDate, int newStartMin, int newDurationMin);
void rebuildAllShowSeatMaps(void);
int extractSequenceNumber(const char *id, const char *prefix);

/* File Loading & Saving Functions */
int fileIsMissingOrEmpty(const char *filename);
void loadHalls(void);
int saveHalls(void);
void loadMovies(void);
int saveMovies(void);
void loadCustomers(void);
int saveCustomers(void);
void loadShows(void);
int saveShows(void);
void loadActiveBookings(void);
int saveActiveBookings(void);
void loadBookingHistory(void);
int appendBookingHistoryRecord(const BookingHistoryRecord *rec);
void loadAllData(void);
void saveAllStateData(void);

/* Display & Visual Seat Map Helpers */
void displayHallConfigurationTable(void);
void displaySeatPricingTable(void);
void displayCustomerDiscountTable(void);
void displayMovieList(void);
void displayCustomerList(void);
void displayShowTableRow(const Show *show);
void displaySeatMapForShow(const Show *show);
void printFormattedTicket(const Booking *booking);
void displayHistoryRecordBrief(const BookingHistoryRecord *rec);

/* Core Menu Operations */
void addMovie(void);
void registerCustomer(void);
void createShow(void);
void viewAvailableShows(void);
void checkSeatAvailability(void);
void bookTickets(void);
void cancelBooking(void);
void printTicketAndSearchMenu(void);
void searchBookingsSubmenu(void);
void viewStatistics(void);
void displayMainMenu(void);

/* ============================================================================
 * 5. CONVERSION & CONFIGURATION HELPERS
 * ============================================================================ */

const char *seatCategoryToStr(SeatCategory cat) {
    switch (cat) {
        case SEAT_PLATINUM: return "Platinum";
        case SEAT_GOLD:     return "Gold";
        case SEAT_SILVER:   return "Silver";
        case SEAT_NORMAL:   return "Normal";
        default:            return "Unknown";
    }
}

int strToSeatCategory(const char *str, SeatCategory *out) {
    if (equalsIgnoreCase(str, "Platinum")) { *out = SEAT_PLATINUM; return 1; }
    if (equalsIgnoreCase(str, "Gold"))     { *out = SEAT_GOLD;     return 1; }
    if (equalsIgnoreCase(str, "Silver"))   { *out = SEAT_SILVER;   return 1; }
    if (equalsIgnoreCase(str, "Normal"))   { *out = SEAT_NORMAL;   return 1; }
    return 0;
}

double getSeatCategoryPrice(SeatCategory cat) {
    switch (cat) {
        case SEAT_PLATINUM: return PRICE_PLATINUM;
        case SEAT_GOLD:     return PRICE_GOLD;
        case SEAT_SILVER:   return PRICE_SILVER;
        case SEAT_NORMAL:   return PRICE_NORMAL;
        default:            return 0.0;
    }
}

const char *customerCategoryToStr(CustomerCategory cat) {
    switch (cat) {
        case CUST_VIP:     return "VIP";
        case CUST_STUDENT: return "Student";
        case CUST_REGULAR: return "Regular";
        default:           return "Unknown";
    }
}

int strToCustomerCategory(const char *str, CustomerCategory *out) {
    if (equalsIgnoreCase(str, "VIP"))     { *out = CUST_VIP;     return 1; }
    if (equalsIgnoreCase(str, "Student")) { *out = CUST_STUDENT; return 1; }
    if (equalsIgnoreCase(str, "Regular")) { *out = CUST_REGULAR; return 1; }
    return 0;
}

double getCustomerDiscountRate(CustomerCategory cat) {
    switch (cat) {
        case CUST_VIP:     return DISCOUNT_VIP;
        case CUST_STUDENT: return DISCOUNT_STUDENT;
        case CUST_REGULAR: return DISCOUNT_REGULAR;
        default:           return 0.0;
    }
}

const char *bookingStatusToStr(BookingStatus status) {
    switch (status) {
        case BOOKING_ACTIVE:    return "ACTIVE";
        case BOOKING_CANCELLED: return "CANCELLED";
        default:                return "UNKNOWN";
    }
}

int strToBookingStatus(const char *str, BookingStatus *out) {
    if (equalsIgnoreCase(str, "ACTIVE"))    { *out = BOOKING_ACTIVE;    return 1; }
    if (equalsIgnoreCase(str, "CANCELLED")) { *out = BOOKING_CANCELLED; return 1; }
    return 0;
}

/* ============================================================================
 * 6. STRING, SEAT CODE, DATE & TIME UTILITIES
 * ============================================================================ */

void trimWhitespace(char *str) {
    size_t len;
    char *start = str;

    if (str == NULL) return;

    while (*start != '\0' && isspace((unsigned char)*start)) {
        start++;
    }
    if (start != str) {
        memmove(str, start, strlen(start) + 1);
    }

    len = strlen(str);
    while (len > 0 && isspace((unsigned char)str[len - 1])) {
        str[len - 1] = '\0';
        len--;
    }
}

int equalsIgnoreCase(const char *a, const char *b) {
    if (a == NULL || b == NULL) return 0;
    while (*a != '\0' && *b != '\0') {
        if (tolower((unsigned char)*a) != tolower((unsigned char)*b)) {
            return 0;
        }
        a++;
        b++;
    }
    return (*a == '\0' && *b == '\0');
}

int containsIgnoreCase(const char *haystack, const char *needle) {
    size_t needleLen;
    size_t i;

    if (haystack == NULL || needle == NULL) return 0;
    needleLen = strlen(needle);
    if (needleLen == 0) return 1;

    for (; *haystack != '\0'; haystack++) {
        for (i = 0; i < needleLen; i++) {
            if (haystack[i] == '\0') return 0;
            if (tolower((unsigned char)haystack[i]) != tolower((unsigned char)needle[i])) {
                break;
            }
        }
        if (i == needleLen) return 1;
    }
    return 0;
}

int splitPipeFields(char *line, char *fields[], int maxFields) {
    int count = 0;
    char *p = line;

    if (line == NULL || maxFields <= 0) return 0;

    fields[count++] = p;
    while (*p != '\0') {
        if (*p == '|') {
            *p = '\0';
            if (count < maxFields) {
                fields[count++] = p + 1;
            } else {
                break;
            }
        }
        p++;
    }
    return count;
}

int parseSeatListString(const char *csv, char seatsOut[][8], int maxSeats) {
    char buf[128];
    char *p;
    int count = 0;

    if (csv == NULL || csv[0] == '\0' || maxSeats <= 0) return 0;
    strncpy(buf, csv, sizeof(buf) - 1);
    buf[sizeof(buf) - 1] = '\0';

    p = buf;
    while (*p != '\0' && count < maxSeats) {
        char *comma = strchr(p, ',');
        if (comma != NULL) {
            *comma = '\0';
        }
        trimWhitespace(p);
        if (p[0] != '\0') {
            snprintf(seatsOut[count], 8, "%.7s", p);
            count++;
        }
        if (comma == NULL) break;
        p = comma + 1;
    }
    return count;
}

void formatSeatListString(const char seats[][8], int count, char *outBuf, size_t outSize) {
    int i;
    size_t used = 0;

    if (outBuf == NULL || outSize == 0) return;
    outBuf[0] = '\0';

    for (i = 0; i < count; i++) {
        int written = snprintf(outBuf + used, outSize - used,
                               "%s%s", (i > 0) ? "," : "", seats[i]);
        if (written < 0 || (size_t)written >= outSize - used) {
            break;
        }
        used += (size_t)written;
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

int parseDate(const char *dateStr, int *year, int *month, int *day) {
    int y, m, d;
    int i;

    if (dateStr == NULL || strlen(dateStr) != 10) return 0;
    if (dateStr[4] != '-' || dateStr[7] != '-') return 0;

    for (i = 0; i < 10; i++) {
        if (i == 4 || i == 7) continue;
        if (!isdigit((unsigned char)dateStr[i])) return 0;
    }

    if (sscanf(dateStr, "%4d-%2d-%2d", &y, &m, &d) != 3) return 0;
    if (y < 2000 || y > 2100) return 0;
    if (m < 1 || m > 12) return 0;
    if (d < 1 || d > daysInMonth(y, m)) return 0;

    if (year != NULL) *year = y;
    if (month != NULL) *month = m;
    if (day != NULL) *day = d;
    return 1;
}

int parseTimeSlot(const char *timeStr, int *hour, int *minute) {
    int h, m;

    if (timeStr == NULL || strlen(timeStr) != 5) return 0;
    if (timeStr[2] != ':') return 0;
    if (!isdigit((unsigned char)timeStr[0]) || !isdigit((unsigned char)timeStr[1]) ||
        !isdigit((unsigned char)timeStr[3]) || !isdigit((unsigned char)timeStr[4])) {
        return 0;
    }

    if (sscanf(timeStr, "%2d:%2d", &h, &m) != 2) return 0;
    if (h < 0 || h > 23 || m < 0 || m > 59) return 0;

    if (hour != NULL) *hour = h;
    if (minute != NULL) *minute = m;
    return 1;
}

int timeSlotToMinutes(const char *timeStr) {
    int h, m;
    if (!parseTimeSlot(timeStr, &h, &m)) return -1;
    return h * 60 + m;
}

void getCurrentDateStr(char *buf, size_t bufSize) {
    time_t now = time(NULL);
    struct tm *lt = localtime(&now);
    if (lt != NULL) {
        snprintf(buf, bufSize, "%04d-%02d-%02d",
                 lt->tm_year + 1900, lt->tm_mon + 1, lt->tm_mday);
    } else {
        snprintf(buf, bufSize, "2026-01-01");
    }
}

void getCurrentTimeStr(char *buf, size_t bufSize) {
    time_t now = time(NULL);
    struct tm *lt = localtime(&now);
    if (lt != NULL) {
        snprintf(buf, bufSize, "%02d:%02d", lt->tm_hour, lt->tm_min);
    } else {
        snprintf(buf, bufSize, "00:00");
    }
}

void getCurrentDateTimeStr(char *buf, size_t bufSize) {
    time_t now = time(NULL);
    struct tm *lt = localtime(&now);
    if (lt != NULL) {
        snprintf(buf, bufSize, "%04d-%02d-%02d %02d:%02d",
                 lt->tm_year + 1900, lt->tm_mon + 1, lt->tm_mday,
                 lt->tm_hour, lt->tm_min);
    } else {
        snprintf(buf, bufSize, "2026-01-01 00:00");
    }
}

/*
 * Returns 1 if the show's starting date & time is at or before the current
 * system date & time (meaning booking is no longer permitted).
 */
int isShowStarted(const Show *show) {
    int sy, sm, sd, sh, smin;
    time_t now = time(NULL);
    struct tm *lt = localtime(&now);
    int cy, cm, cd, ch, cmin;

    if (show == NULL || lt == NULL) return 1;
    if (!parseDate(show->showDate, &sy, &sm, &sd)) return 1;
    if (!parseTimeSlot(show->startTime, &sh, &smin)) return 1;

    cy = lt->tm_year + 1900;
    cm = lt->tm_mon + 1;
    cd = lt->tm_mday;
    ch = lt->tm_hour;
    cmin = lt->tm_min;

    if (sy != cy) return (sy < cy);
    if (sm != cm) return (sm < cm);
    if (sd != cd) return (sd < cd);
    if (sh != ch) return (sh < ch);
    return (smin <= cmin);
}

/*
 * Parses seat codes such as "A1", "a01", "J10" for a specific hall.
 * Outputs 0-based row, 1-based col, 0-based flat seat index, and normalized
 * code (e.g. "A01"). Returns 1 if valid, 0 otherwise.
 */
int parseSeatCodeForHall(const Hall *hall, const char *input,
                         int *outRow, int *outCol, int *outIndex,
                         char *normalizedCode, size_t codeSize) {
    char temp[32];
    char rowChar;
    int rowIdx;
    long colVal;
    char *endPtr;
    int idx;

    if (hall == NULL || input == NULL) return 0;

    strncpy(temp, input, sizeof(temp) - 1);
    temp[sizeof(temp) - 1] = '\0';
    trimWhitespace(temp);

    if (strlen(temp) < 2 || strlen(temp) > 3) return 0;
    if (!isalpha((unsigned char)temp[0])) return 0;

    rowChar = (char)toupper((unsigned char)temp[0]);
    rowIdx = rowChar - 'A';
    if (rowIdx < 0 || rowIdx >= hall->rows) return 0;

    if (!isdigit((unsigned char)temp[1])) return 0;
    colVal = strtol(temp + 1, &endPtr, 10);
    if (*endPtr != '\0') return 0;
    if (colVal < 1 || colVal > hall->cols) return 0;

    idx = rowIdx * hall->cols + (int)(colVal - 1);
    if (idx < 0 || idx >= hall->capacity) return 0;

    if (outRow != NULL) *outRow = rowIdx;
    if (outCol != NULL) *outCol = (int)colVal;
    if (outIndex != NULL) *outIndex = idx;
    if (normalizedCode != NULL && codeSize > 0) {
        snprintf(normalizedCode, codeSize, "%c%02d", rowChar, (int)colVal);
    }
    return 1;
}

void seatIndexToCode(const Hall *hall, int seatIndex, char *codeOut, size_t codeSize) {
    int row, col;
    if (hall == NULL || seatIndex < 0 || seatIndex >= hall->capacity) {
        snprintf(codeOut, codeSize, "???");
        return;
    }
    row = seatIndex / hall->cols;
    col = (seatIndex % hall->cols) + 1;
    snprintf(codeOut, codeSize, "%c%02d", 'A' + row, col);
}

SeatCategory getSeatCategoryForRow(const Hall *hall, int rowIndex) {
    if (hall == NULL || rowIndex < 0) return SEAT_NORMAL;
    if (rowIndex < hall->normalRows) {
        return SEAT_NORMAL;
    }
    if (rowIndex < hall->normalRows + hall->silverRows) {
        return SEAT_SILVER;
    }
    if (rowIndex < hall->normalRows + hall->silverRows + hall->goldRows) {
        return SEAT_GOLD;
    }
    return SEAT_PLATINUM;
}

SeatCategory getSeatCategoryForIndex(const Hall *hall, int seatIndex) {
    if (hall == NULL || hall->cols <= 0 || seatIndex < 0) return SEAT_NORMAL;
    return getSeatCategoryForRow(hall, seatIndex / hall->cols);
}

/* ============================================================================
 * 7. SAFE CONSOLE INPUT UTILITIES
 * ============================================================================ */

int readLine(char *buf, size_t size) {
    size_t len;
    int ch;

    if (fgets(buf, (int)size, stdin) == NULL) {
        return 0;
    }

    len = strlen(buf);
    if (len > 0 && buf[len - 1] == '\n') {
        buf[len - 1] = '\0';
    } else {
        /* Flush remainder of overly long input line */
        while ((ch = getchar()) != '\n' && ch != EOF) {
            /* discard */
        }
    }
    trimWhitespace(buf);
    return 1;
}

int readIntInRange(const char *prompt, int minVal, int maxVal) {
    char buf[128];
    char *endPtr;
    long val;

    while (1) {
        printf("%s", prompt);
        if (!readLine(buf, sizeof(buf))) {
            return -1; /* EOF */
        }
        if (buf[0] == '\0') {
            printf("[Error] Input cannot be empty. Enter a number between %d and %d.\n",
                   minVal, maxVal);
            continue;
        }
        val = strtol(buf, &endPtr, 10);
        if (*endPtr != '\0') {
            printf("[Error] Invalid integer input. Please enter digits only.\n");
            continue;
        }
        if (val < minVal || val > maxVal) {
            printf("[Error] Value must be between %d and %d.\n", minVal, maxVal);
            continue;
        }
        return (int)val;
    }
}

int readValidatedString(const char *prompt, char *out, size_t maxLen, int allowEmpty) {
    char buf[LINE_BUF_SIZE];

    while (1) {
        printf("%s", prompt);
        if (!readLine(buf, sizeof(buf))) {
            return 0; /* EOF */
        }
        if (!allowEmpty && buf[0] == '\0') {
            printf("[Error] This field cannot be empty.\n");
            continue;
        }
        if (strchr(buf, '|') != NULL) {
            printf("[Error] The '|' character is reserved for file storage and is not allowed.\n");
            continue;
        }
        if (strlen(buf) >= maxLen) {
            printf("[Error] Input is too long (maximum %lu characters).\n",
                   (unsigned long)(maxLen - 1));
            continue;
        }
        strcpy(out, buf);
        return 1;
    }
}

int readValidatedPhone(const char *prompt, char *out, size_t maxLen) {
    char buf[64];
    int i, digitCount, valid;

    while (1) {
        printf("%s", prompt);
        if (!readLine(buf, sizeof(buf))) {
            return 0;
        }
        if (buf[0] == '\0') {
            printf("[Error] Phone number cannot be empty.\n");
            continue;
        }
        if (strlen(buf) >= maxLen) {
            printf("[Error] Phone number is too long.\n");
            continue;
        }
        digitCount = 0;
        valid = 1;
        for (i = 0; buf[i] != '\0'; i++) {
            unsigned char ch = (unsigned char)buf[i];
            if (isdigit(ch)) {
                digitCount++;
            } else if (ch != '+' && ch != '-' && ch != ' ') {
                valid = 0;
                break;
            }
        }
        if (!valid || digitCount < 7 || digitCount > 15) {
            printf("[Error] Enter a valid phone number (7-15 digits, optional +, -, spaces).\n");
            continue;
        }
        strcpy(out, buf);
        return 1;
    }
}

int readValidDate(const char *prompt, char *outDate, size_t size, const char *defaultDate) {
    char buf[64];

    while (1) {
        printf("%s", prompt);
        if (!readLine(buf, sizeof(buf))) {
            return 0;
        }
        if (buf[0] == '\0' && defaultDate != NULL && defaultDate[0] != '\0') {
            strncpy(outDate, defaultDate, size - 1);
            outDate[size - 1] = '\0';
            return 1;
        }
        if (!parseDate(buf, NULL, NULL, NULL)) {
            printf("[Error] Invalid date. Use strict YYYY-MM-DD format (e.g., 2026-12-15).\n");
            continue;
        }
        strncpy(outDate, buf, size - 1);
        outDate[size - 1] = '\0';
        return 1;
    }
}

int readValidTimeSlot(const char *prompt, char *outTime, size_t size) {
    char buf[64];

    while (1) {
        printf("%s", prompt);
        if (!readLine(buf, sizeof(buf))) {
            return 0;
        }
        if (!parseTimeSlot(buf, NULL, NULL)) {
            printf("[Error] Invalid time. Use 24-hour HH:MM format (00:00 to 23:59, e.g., 18:30).\n");
            continue;
        }
        strncpy(outTime, buf, size - 1);
        outTime[size - 1] = '\0';
        return 1;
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
        printf("[Error] Please enter Y (yes) or N (no).\n");
    }
}

/* ============================================================================
 * 8. LOOKUP, HALL INITIALIZATION & BUSINESS RULE HELPERS
 * ============================================================================ */

void initializeDefaultHalls(void) {
    /* Hall 1: 100 seats (10 x 10) -> A-C Normal (30), D-F Silver (30), G-H Gold (20), I-J Platinum (20) */
    halls[0].hallId = 1;
    strcpy(halls[0].name, "Hall 1");
    halls[0].capacity = HALL_1_CAPACITY;
    halls[0].rows = HALL_1_CAPACITY / SEATS_PER_ROW;
    halls[0].cols = SEATS_PER_ROW;
    halls[0].normalRows = 3;
    halls[0].silverRows = 3;
    halls[0].goldRows = 2;
    halls[0].platinumRows = 2;

    /* Hall 2: 80 seats (8 x 10) -> A-B Normal (20), C-D Silver (20), E-F Gold (20), G-H Platinum (20) */
    halls[1].hallId = 2;
    strcpy(halls[1].name, "Hall 2");
    halls[1].capacity = HALL_2_CAPACITY;
    halls[1].rows = HALL_2_CAPACITY / SEATS_PER_ROW;
    halls[1].cols = SEATS_PER_ROW;
    halls[1].normalRows = 2;
    halls[1].silverRows = 2;
    halls[1].goldRows = 2;
    halls[1].platinumRows = 2;

    /* Hall 3: 60 seats (6 x 10) -> A-B Normal (20), C-D Silver (20), E Gold (10), F Platinum (10) */
    halls[2].hallId = 3;
    strcpy(halls[2].name, "Hall 3");
    halls[2].capacity = HALL_3_CAPACITY;
    halls[2].rows = HALL_3_CAPACITY / SEATS_PER_ROW;
    halls[2].cols = SEATS_PER_ROW;
    halls[2].normalRows = 2;
    halls[2].silverRows = 2;
    halls[2].goldRows = 1;
    halls[2].platinumRows = 1;

    /* Hall 4: 50 seats (5 x 10) -> A-B Normal (20), C Silver (10), D Gold (10), E Platinum (10) */
    halls[3].hallId = 4;
    strcpy(halls[3].name, "Hall 4");
    halls[3].capacity = HALL_4_CAPACITY;
    halls[3].rows = HALL_4_CAPACITY / SEATS_PER_ROW;
    halls[3].cols = SEATS_PER_ROW;
    halls[3].normalRows = 2;
    halls[3].silverRows = 1;
    halls[3].goldRows = 1;
    halls[3].platinumRows = 1;

    hallCount = NUM_HALLS;
}

int findHallIndexById(int hallId) {
    int i;
    for (i = 0; i < hallCount; i++) {
        if (halls[i].hallId == hallId) return i;
    }
    return -1;
}

int findMovieIndexById(const char *movieId) {
    int i;
    for (i = 0; i < movieCount; i++) {
        if (equalsIgnoreCase(movies[i].movieId, movieId)) return i;
    }
    return -1;
}

int findCustomerIndexById(const char *customerId) {
    int i;
    for (i = 0; i < customerCount; i++) {
        if (equalsIgnoreCase(customers[i].customerId, customerId)) return i;
    }
    return -1;
}

int findShowIndexById(const char *showId) {
    int i;
    for (i = 0; i < showCount; i++) {
        if (equalsIgnoreCase(shows[i].showId, showId)) return i;
    }
    return -1;
}

int findActiveBookingIndexById(const char *bookingId) {
    int i;
    for (i = 0; i < activeBookingCount; i++) {
        if (equalsIgnoreCase(activeBookings[i].bookingId, bookingId)) return i;
    }
    return -1;
}

/*
 * Checks whether a proposed show in `hallId` on `showDate` starting at
 * `newStartMin` with duration `newDurationMin` overlaps an existing show
 * (including a 15-minute hall turnover buffer).
 * Returns the conflicting show index, or -1 if no overlap.
 */
int findHallShowOverlap(int hallId, const char *showDate, int newStartMin, int newDurationMin) {
    int i;
    int newEndMin = newStartMin + newDurationMin + SHOW_TURNOVER_BUFFER_MIN;

    for (i = 0; i < showCount; i++) {
        int existingStart, existingDuration, existingEnd, mIdx;
        if (shows[i].hallId != hallId) continue;
        if (strcmp(shows[i].showDate, showDate) != 0) continue;

        existingStart = timeSlotToMinutes(shows[i].startTime);
        if (existingStart < 0) continue;

        mIdx = findMovieIndexById(shows[i].movieId);
        existingDuration = (mIdx >= 0) ? movies[mIdx].durationMinutes : 120;
        existingEnd = existingStart + existingDuration + SHOW_TURNOVER_BUFFER_MIN;

        if (newStartMin < existingEnd && existingStart < newEndMin) {
            return i;
        }
    }
    return -1;
}

/*
 * Reconstructs every show's in-memory 2D/indexed seatMap[] and bookedSeatsCount
 * directly from activeBookings[]. Guarantees zero drift after file reloads.
 */
void rebuildAllShowSeatMaps(void) {
    int i, j;

    for (i = 0; i < showCount; i++) {
        int hIdx = findHallIndexById(shows[i].hallId);
        if (hIdx >= 0) {
            shows[i].capacity = halls[hIdx].capacity;
        }
        memset(shows[i].seatMap, 0, sizeof(shows[i].seatMap));
        shows[i].bookedSeatsCount = 0;
    }

    for (i = 0; i < activeBookingCount; i++) {
        int sIdx, hIdx;
        if (activeBookings[i].status != BOOKING_ACTIVE) continue;

        sIdx = findShowIndexById(activeBookings[i].showId);
        if (sIdx < 0) continue;

        hIdx = findHallIndexById(shows[sIdx].hallId);
        if (hIdx < 0) continue;

        for (j = 0; j < activeBookings[i].seatCount; j++) {
            int seatIdx = -1;
            if (parseSeatCodeForHall(&halls[hIdx], activeBookings[i].seats[j],
                                     NULL, NULL, &seatIdx, NULL, 0)) {
                if (seatIdx >= 0 && seatIdx < shows[sIdx].capacity &&
                    shows[sIdx].seatMap[seatIdx] == 0) {
                    shows[sIdx].seatMap[seatIdx] = 1;
                    shows[sIdx].bookedSeatsCount++;
                }
            }
        }
    }
}

int extractSequenceNumber(const char *id, const char *prefix) {
    size_t prefLen;
    int i;
    long val;
    char *endPtr;

    if (id == NULL || prefix == NULL) return 0;
    prefLen = strlen(prefix);
    if (strlen(id) <= prefLen) return 0;

    for (i = 0; i < (int)prefLen; i++) {
        if (toupper((unsigned char)id[i]) != toupper((unsigned char)prefix[i])) {
            return 0;
        }
    }
    if (!isdigit((unsigned char)id[prefLen])) return 0;

    val = strtol(id + prefLen, &endPtr, 10);
    if (*endPtr != '\0' || val <= 0) return 0;
    return (int)val;
}

/* ============================================================================
 * 9. FILE LOADING & SAVING FUNCTIONS
 * ============================================================================ */

int fileIsMissingOrEmpty(const char *filename) {
    FILE *fp = fopen(filename, "r");
    long sz;
    if (fp == NULL) return 1;
    fseek(fp, 0, SEEK_END);
    sz = ftell(fp);
    fclose(fp);
    return (sz <= 0);
}

void loadHalls(void) {
    FILE *fp = fopen(FILE_HALLS, "r");
    char line[LINE_BUF_SIZE];
    int loaded = 0;

    if (fp == NULL) {
        initializeDefaultHalls();
        saveHalls();
        return;
    }

    hallCount = 0;
    while (fgets(line, sizeof(line), fp) != NULL && hallCount < NUM_HALLS) {
        char *fields[10];
        int n;
        Hall h;

        trimWhitespace(line);
        if (line[0] == '\0' || line[0] == '#') continue;

        n = splitPipeFields(line, fields, 10);
        if (n < 9) continue;

        memset(&h, 0, sizeof(h));
        h.hallId = atoi(fields[0]);
        strncpy(h.name, fields[1], sizeof(h.name) - 1);
        h.capacity = atoi(fields[2]);
        h.rows = atoi(fields[3]);
        h.cols = atoi(fields[4]);
        h.normalRows = atoi(fields[5]);
        h.silverRows = atoi(fields[6]);
        h.goldRows = atoi(fields[7]);
        h.platinumRows = atoi(fields[8]);

        if (h.hallId >= 1 && h.hallId <= NUM_HALLS &&
            h.capacity > 0 && h.capacity <= MAX_HALL_CAPACITY &&
            h.rows > 0 && h.cols > 0 &&
            h.rows * h.cols == h.capacity &&
            h.normalRows + h.silverRows + h.goldRows + h.platinumRows == h.rows) {
            halls[hallCount++] = h;
            loaded++;
        }
    }
    fclose(fp);

    if (loaded < NUM_HALLS) {
        initializeDefaultHalls();
        saveHalls();
    }
}

int saveHalls(void) {
    const char *tmpFile = "halls.tmp";
    FILE *fp = fopen(tmpFile, "w");
    int i;

    if (fp == NULL) {
        printf("[Error] Unable to open temporary file '%s' for writing.\n", tmpFile);
        return 0;
    }

    fprintf(fp, "# HallID|Name|Capacity|Rows|Cols|NormalRows|SilverRows|GoldRows|PlatinumRows\n");
    for (i = 0; i < hallCount; i++) {
        fprintf(fp, "%d|%s|%d|%d|%d|%d|%d|%d|%d\n",
                halls[i].hallId,
                halls[i].name,
                halls[i].capacity,
                halls[i].rows,
                halls[i].cols,
                halls[i].normalRows,
                halls[i].silverRows,
                halls[i].goldRows,
                halls[i].platinumRows);
    }

    if (ferror(fp)) {
        fclose(fp);
        remove(tmpFile);
        printf("[Error] Write error while saving '%s'.\n", FILE_HALLS);
        return 0;
    }
    fclose(fp);

    remove(FILE_HALLS);
    if (rename(tmpFile, FILE_HALLS) != 0) {
        printf("[Error] Could not finalize '%s'.\n", FILE_HALLS);
        return 0;
    }
    return 1;
}

void loadMovies(void) {
    FILE *fp = fopen(FILE_MOVIES, "r");
    char line[LINE_BUF_SIZE];

    movieCount = 0;
    if (fp == NULL) return;

    while (fgets(line, sizeof(line), fp) != NULL && movieCount < MAX_MOVIES) {
        char *fields[8];
        int n, seq;
        Movie m;

        trimWhitespace(line);
        if (line[0] == '\0' || line[0] == '#') continue;

        n = splitPipeFields(line, fields, 8);
        if (n < 6) continue;

        memset(&m, 0, sizeof(m));
        strncpy(m.movieId, fields[0], sizeof(m.movieId) - 1);
        strncpy(m.title, fields[1], sizeof(m.title) - 1);
        strncpy(m.genre, fields[2], sizeof(m.genre) - 1);
        strncpy(m.language, fields[3], sizeof(m.language) - 1);
        m.durationMinutes = atoi(fields[4]);
        strncpy(m.rating, fields[5], sizeof(m.rating) - 1);

        if (m.movieId[0] == '\0' || m.title[0] == '\0' || m.durationMinutes <= 0) {
            continue;
        }

        movies[movieCount++] = m;
        seq = extractSequenceNumber(m.movieId, "M");
        if (seq >= nextMovieSeq) nextMovieSeq = seq + 1;
    }
    fclose(fp);
}

int saveMovies(void) {
    const char *tmpFile = "movies.tmp";
    FILE *fp = fopen(tmpFile, "w");
    int i;

    if (fp == NULL) {
        printf("[Error] Unable to open temporary file '%s' for writing.\n", tmpFile);
        return 0;
    }

    fprintf(fp, "# MovieID|Title|Genre|Language|DurationMin|Rating\n");
    for (i = 0; i < movieCount; i++) {
        fprintf(fp, "%s|%s|%s|%s|%d|%s\n",
                movies[i].movieId,
                movies[i].title,
                movies[i].genre,
                movies[i].language,
                movies[i].durationMinutes,
                movies[i].rating);
    }

    if (ferror(fp)) {
        fclose(fp);
        remove(tmpFile);
        printf("[Error] Write error while saving '%s'.\n", FILE_MOVIES);
        return 0;
    }
    fclose(fp);

    remove(FILE_MOVIES);
    if (rename(tmpFile, FILE_MOVIES) != 0) {
        printf("[Error] Could not finalize '%s'.\n", FILE_MOVIES);
        return 0;
    }
    return 1;
}

void loadCustomers(void) {
    FILE *fp = fopen(FILE_CUSTOMERS, "r");
    char line[LINE_BUF_SIZE];

    customerCount = 0;
    if (fp == NULL) return;

    while (fgets(line, sizeof(line), fp) != NULL && customerCount < MAX_CUSTOMERS) {
        char *fields[8];
        int n, seq;
        Customer c;
        CustomerCategory cat;

        trimWhitespace(line);
        if (line[0] == '\0' || line[0] == '#') continue;

        n = splitPipeFields(line, fields, 8);
        if (n < 5) continue;

        if (!strToCustomerCategory(fields[4], &cat)) continue;

        memset(&c, 0, sizeof(c));
        strncpy(c.customerId, fields[0], sizeof(c.customerId) - 1);
        strncpy(c.name, fields[1], sizeof(c.name) - 1);
        strncpy(c.phone, fields[2], sizeof(c.phone) - 1);
        strncpy(c.email, fields[3], sizeof(c.email) - 1);
        c.category = cat;

        if (c.customerId[0] == '\0' || c.name[0] == '\0') continue;

        customers[customerCount++] = c;
        seq = extractSequenceNumber(c.customerId, "C");
        if (seq >= nextCustomerSeq) nextCustomerSeq = seq + 1;
    }
    fclose(fp);
}

int saveCustomers(void) {
    const char *tmpFile = "customers.tmp";
    FILE *fp = fopen(tmpFile, "w");
    int i;

    if (fp == NULL) {
        printf("[Error] Unable to open temporary file '%s' for writing.\n", tmpFile);
        return 0;
    }

    fprintf(fp, "# CustomerID|Name|Phone|Email|Category\n");
    for (i = 0; i < customerCount; i++) {
        fprintf(fp, "%s|%s|%s|%s|%s\n",
                customers[i].customerId,
                customers[i].name,
                customers[i].phone,
                customers[i].email,
                customerCategoryToStr(customers[i].category));
    }

    if (ferror(fp)) {
        fclose(fp);
        remove(tmpFile);
        printf("[Error] Write error while saving '%s'.\n", FILE_CUSTOMERS);
        return 0;
    }
    fclose(fp);

    remove(FILE_CUSTOMERS);
    if (rename(tmpFile, FILE_CUSTOMERS) != 0) {
        printf("[Error] Could not finalize '%s'.\n", FILE_CUSTOMERS);
        return 0;
    }
    return 1;
}

void loadShows(void) {
    FILE *fp = fopen(FILE_SHOWS, "r");
    char line[LINE_BUF_SIZE];

    showCount = 0;
    if (fp == NULL) return;

    while (fgets(line, sizeof(line), fp) != NULL && showCount < MAX_SHOWS) {
        char *fields[10];
        int n, seq, hIdx;
        Show s;

        trimWhitespace(line);
        if (line[0] == '\0' || line[0] == '#') continue;

        n = splitPipeFields(line, fields, 10);
        if (n < 7) continue;

        memset(&s, 0, sizeof(s));
        strncpy(s.showId, fields[0], sizeof(s.showId) - 1);
        strncpy(s.movieId, fields[1], sizeof(s.movieId) - 1);
        s.hallId = atoi(fields[2]);
        strncpy(s.showDate, fields[3], sizeof(s.showDate) - 1);
        strncpy(s.startTime, fields[4], sizeof(s.startTime) - 1);
        s.capacity = atoi(fields[5]);
        s.bookedSeatsCount = atoi(fields[6]);

        hIdx = findHallIndexById(s.hallId);
        if (s.showId[0] == '\0' || hIdx < 0) continue;
        if (!parseDate(s.showDate, NULL, NULL, NULL)) continue;
        if (!parseTimeSlot(s.startTime, NULL, NULL)) continue;

        s.capacity = halls[hIdx].capacity;
        shows[showCount++] = s;

        seq = extractSequenceNumber(s.showId, "S");
        if (seq >= nextShowSeq) nextShowSeq = seq + 1;
    }
    fclose(fp);
}

int saveShows(void) {
    const char *tmpFile = "shows.tmp";
    FILE *fp = fopen(tmpFile, "w");
    int i;

    if (fp == NULL) {
        printf("[Error] Unable to open temporary file '%s' for writing.\n", tmpFile);
        return 0;
    }

    fprintf(fp, "# ShowID|MovieID|HallID|ShowDate|StartTime|Capacity|BookedSeats\n");
    for (i = 0; i < showCount; i++) {
        fprintf(fp, "%s|%s|%d|%s|%s|%d|%d\n",
                shows[i].showId,
                shows[i].movieId,
                shows[i].hallId,
                shows[i].showDate,
                shows[i].startTime,
                shows[i].capacity,
                shows[i].bookedSeatsCount);
    }

    if (ferror(fp)) {
        fclose(fp);
        remove(tmpFile);
        printf("[Error] Write error while saving '%s'.\n", FILE_SHOWS);
        return 0;
    }
    fclose(fp);

    remove(FILE_SHOWS);
    if (rename(tmpFile, FILE_SHOWS) != 0) {
        printf("[Error] Could not finalize '%s'.\n", FILE_SHOWS);
        return 0;
    }
    return 1;
}

void loadActiveBookings(void) {
    FILE *fp = fopen(FILE_BOOKINGS, "r");
    char line[LINE_BUF_SIZE];

    activeBookingCount = 0;
    if (fp == NULL) return;

    while (fgets(line, sizeof(line), fp) != NULL && activeBookingCount < MAX_BOOKINGS) {
        char *fields[14];
        int n, seq, parsedSeats;
        Booking b;
        CustomerCategory cat;
        BookingStatus status;

        trimWhitespace(line);
        if (line[0] == '\0' || line[0] == '#') continue;

        n = splitPipeFields(line, fields, 14);
        if (n < 12) continue;

        if (!strToCustomerCategory(fields[3], &cat)) continue;
        if (!strToBookingStatus(fields[11], &status)) continue;
        if (status != BOOKING_ACTIVE) continue;

        memset(&b, 0, sizeof(b));
        strncpy(b.bookingId, fields[0], sizeof(b.bookingId) - 1);
        strncpy(b.showId, fields[1], sizeof(b.showId) - 1);
        strncpy(b.customerId, fields[2], sizeof(b.customerId) - 1);
        b.customerCategory = cat;
        b.seatCount = atoi(fields[4]);
        parsedSeats = parseSeatListString(fields[5], b.seats, MAX_SEATS_PER_BOOKING);
        b.subtotal = strtod(fields[6], NULL);
        b.discountRate = strtod(fields[7], NULL);
        b.discountAmount = strtod(fields[8], NULL);
        b.finalAmount = strtod(fields[9], NULL);
        strncpy(b.bookingTimestamp, fields[10], sizeof(b.bookingTimestamp) - 1);
        b.status = status;

        if (b.bookingId[0] == '\0' || parsedSeats <= 0) continue;
        b.seatCount = parsedSeats;

        activeBookings[activeBookingCount++] = b;
        seq = extractSequenceNumber(b.bookingId, "B");
        if (seq >= nextBookingSeq) nextBookingSeq = seq + 1;
    }
    fclose(fp);
}

int saveActiveBookings(void) {
    const char *tmpFile = "bookings.tmp";
    FILE *fp = fopen(tmpFile, "w");
    int i;

    if (fp == NULL) {
        printf("[Error] Unable to open temporary file '%s' for writing.\n", tmpFile);
        return 0;
    }

    fprintf(fp, "# BookingID|ShowID|CustomerID|CustomerCategory|SeatCount|Seats|Subtotal|DiscountRate|DiscountAmount|FinalAmount|Timestamp|Status\n");
    for (i = 0; i < activeBookingCount; i++) {
        char seatsCsv[48];
        if (activeBookings[i].status != BOOKING_ACTIVE) continue;
        formatSeatListString(activeBookings[i].seats, activeBookings[i].seatCount,
                             seatsCsv, sizeof(seatsCsv));
        fprintf(fp, "%s|%s|%s|%s|%d|%s|%.2f|%.2f|%.2f|%.2f|%s|%s\n",
                activeBookings[i].bookingId,
                activeBookings[i].showId,
                activeBookings[i].customerId,
                customerCategoryToStr(activeBookings[i].customerCategory),
                activeBookings[i].seatCount,
                seatsCsv,
                activeBookings[i].subtotal,
                activeBookings[i].discountRate,
                activeBookings[i].discountAmount,
                activeBookings[i].finalAmount,
                activeBookings[i].bookingTimestamp,
                bookingStatusToStr(activeBookings[i].status));
    }

    if (ferror(fp)) {
        fclose(fp);
        remove(tmpFile);
        printf("[Error] Write error while saving '%s'.\n", FILE_BOOKINGS);
        return 0;
    }
    fclose(fp);

    remove(FILE_BOOKINGS);
    if (rename(tmpFile, FILE_BOOKINGS) != 0) {
        printf("[Error] Could not finalize '%s'.\n", FILE_BOOKINGS);
        return 0;
    }
    return 1;
}

void loadBookingHistory(void) {
    FILE *fp = fopen(FILE_BOOKING_HISTORY, "r");
    char line[LINE_BUF_SIZE];

    historyCount = 0;
    if (fp == NULL) return;

    while (fgets(line, sizeof(line), fp) != NULL && historyCount < MAX_HISTORY) {
        char *fields[18];
        int n, seq, bSeq;
        BookingHistoryRecord rec;
        CustomerCategory cat;

        trimWhitespace(line);
        if (line[0] == '\0' || line[0] == '#') continue;

        n = splitPipeFields(line, fields, 18);
        if (n < 16) continue;

        if (!strToCustomerCategory(fields[7], &cat)) continue;

        memset(&rec, 0, sizeof(rec));
        strncpy(rec.historyId, fields[0], sizeof(rec.historyId) - 1);
        strncpy(rec.bookingId, fields[1], sizeof(rec.bookingId) - 1);
        strncpy(rec.eventType, fields[2], sizeof(rec.eventType) - 1);
        strncpy(rec.showId, fields[3], sizeof(rec.showId) - 1);
        strncpy(rec.movieId, fields[4], sizeof(rec.movieId) - 1);
        rec.hallId = atoi(fields[5]);
        strncpy(rec.customerId, fields[6], sizeof(rec.customerId) - 1);
        rec.customerCategory = cat;
        rec.seatCount = atoi(fields[8]);
        strncpy(rec.seatsList, fields[9], sizeof(rec.seatsList) - 1);
        rec.subtotal = strtod(fields[10], NULL);
        rec.discountRate = strtod(fields[11], NULL);
        rec.discountAmount = strtod(fields[12], NULL);
        rec.finalAmount = strtod(fields[13], NULL);
        strncpy(rec.eventTimestamp, fields[14], sizeof(rec.eventTimestamp) - 1);
        strncpy(rec.notes, fields[15], sizeof(rec.notes) - 1);

        if (rec.historyId[0] == '\0' || rec.bookingId[0] == '\0') continue;

        bookingHistory[historyCount++] = rec;

        seq = extractSequenceNumber(rec.historyId, "H");
        if (seq >= nextHistorySeq) nextHistorySeq = seq + 1;

        /* Ensure cancelled booking IDs are never reused after restart */
        bSeq = extractSequenceNumber(rec.bookingId, "B");
        if (bSeq >= nextBookingSeq) nextBookingSeq = bSeq + 1;
    }
    fclose(fp);
}

/*
 * Appends a single historical event (BOOKED or CANCELLED) to booking_history.txt
 * using "a" mode so past records are NEVER overwritten.
 */
int appendBookingHistoryRecord(const BookingHistoryRecord *rec) {
    int needHeader = fileIsMissingOrEmpty(FILE_BOOKING_HISTORY);
    FILE *fp = fopen(FILE_BOOKING_HISTORY, "a");

    if (fp == NULL) {
        printf("[Error] Unable to append to '%s'.\n", FILE_BOOKING_HISTORY);
        return 0;
    }

    if (needHeader) {
        fprintf(fp, "# HistoryID|BookingID|EventType|ShowID|MovieID|HallID|CustomerID|CustomerCategory|SeatCount|Seats|Subtotal|DiscountRate|DiscountAmount|FinalAmount|Timestamp|Notes\n");
    }

    fprintf(fp, "%s|%s|%s|%s|%s|%d|%s|%s|%d|%s|%.2f|%.2f|%.2f|%.2f|%s|%s\n",
            rec->historyId,
            rec->bookingId,
            rec->eventType,
            rec->showId,
            rec->movieId,
            rec->hallId,
            rec->customerId,
            customerCategoryToStr(rec->customerCategory),
            rec->seatCount,
            rec->seatsList,
            rec->subtotal,
            rec->discountRate,
            rec->discountAmount,
            rec->finalAmount,
            rec->eventTimestamp,
            rec->notes);

    if (ferror(fp)) {
        fclose(fp);
        printf("[Error] Write error while appending to '%s'.\n", FILE_BOOKING_HISTORY);
        return 0;
    }
    fclose(fp);
    return 1;
}

void loadAllData(void) {
    loadHalls();
    loadMovies();
    loadCustomers();
    loadShows();
    loadActiveBookings();
    loadBookingHistory();
    rebuildAllShowSeatMaps();
}

void saveAllStateData(void) {
    saveHalls();
    saveMovies();
    saveCustomers();
    saveShows();
    saveActiveBookings();
    /* booking_history.txt is append-only and is deliberately NOT overwritten */
}

/* ============================================================================
 * 10. DISPLAY & VISUAL SEAT MAP HELPERS
 * ============================================================================ */

void displayHallConfigurationTable(void) {
    int i;
    printf("\n+------+---------+----------+--------+--------+--------+----------+----------+\n");
    printf("| Hall | Name    | Capacity | Layout | Normal | Silver | Gold     | Platinum |\n");
    printf("+------+---------+----------+--------+--------+--------+----------+----------+\n");
    for (i = 0; i < hallCount; i++) {
        printf("| %4d | %-7s | %8d | %2dx%-3d | %6d | %6d | %8d | %8d |\n",
               halls[i].hallId,
               halls[i].name,
               halls[i].capacity,
               halls[i].rows,
               halls[i].cols,
               halls[i].normalRows * halls[i].cols,
               halls[i].silverRows * halls[i].cols,
               halls[i].goldRows * halls[i].cols,
               halls[i].platinumRows * halls[i].cols);
    }
    printf("+------+---------+----------+--------+--------+--------+----------+----------+\n");
}

void displaySeatPricingTable(void) {
    printf("\nSeat Categories & Ticket Prices:\n");
    printf("  1. Platinum : Rs. %8.2f\n", PRICE_PLATINUM);
    printf("  2. Gold     : Rs. %8.2f\n", PRICE_GOLD);
    printf("  3. Silver   : Rs. %8.2f\n", PRICE_SILVER);
    printf("  4. Normal   : Rs. %8.2f\n", PRICE_NORMAL);
}

void displayCustomerDiscountTable(void) {
    printf("\nCustomer Categories & Discounts:\n");
    printf("  1. VIP     (%.0f%% discount)\n", DISCOUNT_VIP);
    printf("  2. Student (%.0f%% discount)\n", DISCOUNT_STUDENT);
    printf("  3. Regular (%.0f%% discount)\n", DISCOUNT_REGULAR);
}

void displayMovieList(void) {
    int i;
    if (movieCount == 0) {
        printf("\n[Info] No movies registered yet.\n");
        return;
    }
    printf("\n+----------+------------------------------+------------------+------------+------+--------+\n");
    printf("| Movie ID | Title                        | Genre            | Language   | Mins | Rating |\n");
    printf("+----------+------------------------------+------------------+------------+------+--------+\n");
    for (i = 0; i < movieCount; i++) {
        printf("| %-8s | %-28.28s | %-16.16s | %-10.10s | %4d | %-6s |\n",
               movies[i].movieId,
               movies[i].title,
               movies[i].genre,
               movies[i].language,
               movies[i].durationMinutes,
               movies[i].rating);
    }
    printf("+----------+------------------------------+------------------+------------+------+--------+\n");
}

void displayCustomerList(void) {
    int i;
    if (customerCount == 0) {
        printf("\n[Info] No customers registered yet.\n");
        return;
    }
    printf("\n+-------------+------------------------+-----------------+----------------------+----------+----------+\n");
    printf("| Customer ID | Name                   | Phone           | Email                | Category | Discount |\n");
    printf("+-------------+------------------------+-----------------+----------------------+----------+----------+\n");
    for (i = 0; i < customerCount; i++) {
        printf("| %-11s | %-22.22s | %-15.15s | %-20.20s | %-8s | %6.0f%%  |\n",
               customers[i].customerId,
               customers[i].name,
               customers[i].phone,
               customers[i].email,
               customerCategoryToStr(customers[i].category),
               getCustomerDiscountRate(customers[i].category));
    }
    printf("+-------------+------------------------+-----------------+----------------------+----------+----------+\n");
}

void displayShowTableRow(const Show *show) {
    int mIdx = findMovieIndexById(show->movieId);
    const char *movieTitle = (mIdx >= 0) ? movies[mIdx].title : "Unknown Movie";
    int avail = show->capacity - show->bookedSeatsCount;
    const char *statusStr;

    if (isShowStarted(show)) {
        statusStr = "STARTED";
    } else if (avail <= 0) {
        statusStr = "SOLD OUT";
    } else {
        statusStr = "OPEN";
    }

    printf("| %-7s | %-24.24s | Hall %d | %-10s | %-5s | %3d/%-3d | %5d | %-8s |\n",
           show->showId,
           movieTitle,
           show->hallId,
           show->showDate,
           show->startTime,
           show->bookedSeatsCount,
           show->capacity,
           avail,
           statusStr);
}

void displaySeatMapForShow(const Show *show) {
    int hIdx, mIdx, r, c;
    int availByCat[NUM_SEAT_CATEGORIES] = {0, 0, 0, 0};
    int totalByCat[NUM_SEAT_CATEGORIES] = {0, 0, 0, 0};
    const Hall *hall;
    const char *movieTitle;

    if (show == NULL) return;
    hIdx = findHallIndexById(show->hallId);
    if (hIdx < 0) return;
    hall = &halls[hIdx];

    mIdx = findMovieIndexById(show->movieId);
    movieTitle = (mIdx >= 0) ? movies[mIdx].title : show->movieId;

    printf("\n=========================================================================================\n");
    printf("  SEAT MAP | Show: %s | Movie: %s | %s (%d seats)\n",
           show->showId, movieTitle, hall->name, hall->capacity);
    printf("  Schedule : %s at %s | Booked: %d | Available: %d | Status: %s\n",
           show->showDate, show->startTime, show->bookedSeatsCount,
           show->capacity - show->bookedSeatsCount,
           isShowStarted(show) ? "STARTED (Booking Closed)" :
           ((show->capacity - show->bookedSeatsCount == 0) ? "SOLD OUT" : "OPEN"));
    printf("=========================================================================================\n");
    printf("                                  [  S C R E E N  ]\n\n");

    for (r = 0; r < hall->rows; r++) {
        SeatCategory cat = getSeatCategoryForRow(hall, r);
        printf("  Row %c [%-8s Rs.%4.0f]: ",
               'A' + r, seatCategoryToStr(cat), getSeatCategoryPrice(cat));
        for (c = 0; c < hall->cols; c++) {
            int idx = r * hall->cols + c;
            totalByCat[cat]++;
            if (show->seatMap[idx]) {
                printf(" [XX] ");
            } else {
                availByCat[cat]++;
                printf("[%c%02d] ", 'A' + r, c + 1);
            }
        }
        printf("\n");
    }

    printf("\n  Legend: [A01] = Available Seat   |   [XX] = Already Booked\n");
    printf("  Category Availability:\n");
    printf("    Normal   (Rs. %7.2f): %2d / %2d available\n",
           PRICE_NORMAL, availByCat[SEAT_NORMAL], totalByCat[SEAT_NORMAL]);
    printf("    Silver   (Rs. %7.2f): %2d / %2d available\n",
           PRICE_SILVER, availByCat[SEAT_SILVER], totalByCat[SEAT_SILVER]);
    printf("    Gold     (Rs. %7.2f): %2d / %2d available\n",
           PRICE_GOLD, availByCat[SEAT_GOLD], totalByCat[SEAT_GOLD]);
    printf("    Platinum (Rs. %7.2f): %2d / %2d available\n",
           PRICE_PLATINUM, availByCat[SEAT_PLATINUM], totalByCat[SEAT_PLATINUM]);
    printf("=========================================================================================\n");
}

void printFormattedTicket(const Booking *booking) {
    int sIdx, mIdx, cIdx, hIdx, i;
    const char *movieTitle = "Unknown Movie";
    const char *movieRating = "-";
    const char *custName = "Unknown Customer";
    const char *showDate = "-";
    const char *startTime = "-";
    int hallId = 0;
    const Hall *hall = NULL;

    if (booking == NULL) return;

    sIdx = findShowIndexById(booking->showId);
    if (sIdx >= 0) {
        showDate = shows[sIdx].showDate;
        startTime = shows[sIdx].startTime;
        hallId = shows[sIdx].hallId;
        hIdx = findHallIndexById(hallId);
        if (hIdx >= 0) hall = &halls[hIdx];

        mIdx = findMovieIndexById(shows[sIdx].movieId);
        if (mIdx >= 0) {
            movieTitle = movies[mIdx].title;
            movieRating = movies[mIdx].rating;
        }
    }

    cIdx = findCustomerIndexById(booking->customerId);
    if (cIdx >= 0) {
        custName = customers[cIdx].name;
    }

    printf("\n==============================================================\n");
    printf("                    CINEMA ADMISSION TICKET                   \n");
    printf("==============================================================\n");
    printf("  Booking ID     : %s   [%s]\n",
           booking->bookingId, bookingStatusToStr(booking->status));
    printf("  Booked At      : %s\n", booking->bookingTimestamp);
    printf("--------------------------------------------------------------\n");
    printf("  Customer       : %s (%s) - %s\n",
           custName, booking->customerId,
           customerCategoryToStr(booking->customerCategory));
    printf("  Movie          : %s [%s]\n", movieTitle, movieRating);
    printf("  Show ID        : %s\n", booking->showId);
    printf("  Hall           : Hall %d\n", hallId);
    printf("  Date & Time    : %s at %s\n", showDate, startTime);
    printf("--------------------------------------------------------------\n");
    printf("  Allocated Seats (%d):\n", booking->seatCount);
    for (i = 0; i < booking->seatCount; i++) {
        int seatIdx = -1;
        if (hall != NULL &&
            parseSeatCodeForHall(hall, booking->seats[i], NULL, NULL, &seatIdx, NULL, 0)) {
            SeatCategory cat = getSeatCategoryForIndex(hall, seatIdx);
            printf("    - Seat %-4s (%-8s) : Rs. %8.2f\n",
                   booking->seats[i], seatCategoryToStr(cat), getSeatCategoryPrice(cat));
        } else {
            printf("    - Seat %-4s\n", booking->seats[i]);
        }
    }
    printf("--------------------------------------------------------------\n");
    printf("  Subtotal                     : Rs. %10.2f\n", booking->subtotal);
    printf("  Discount (%-7s %5.1f%%)     : Rs. %10.2f\n",
           customerCategoryToStr(booking->customerCategory),
           booking->discountRate,
           booking->discountAmount);
    printf("  FINAL PAYABLE AMOUNT         : Rs. %10.2f\n", booking->finalAmount);
    printf("==============================================================\n");
    printf("         Please arrive 15 minutes before showtime.            \n");
    printf("==============================================================\n");
}

void displayHistoryRecordBrief(const BookingHistoryRecord *rec) {
    printf("| %-7s | %-7s | %-9s | %-6s | %-6s | %-8s | %2d | %-18.18s | %9.2f | %-16s |\n",
           rec->historyId,
           rec->bookingId,
           rec->eventType,
           rec->showId,
           rec->customerId,
           customerCategoryToStr(rec->customerCategory),
           rec->seatCount,
           rec->seatsList,
           rec->finalAmount,
           rec->eventTimestamp);
}

/* ============================================================================
 * 11. CORE MENU OPERATIONS
 * ============================================================================ */

/* Option 1: Add Movie */
void addMovie(void) {
    Movie m;
    char idInput[20];
    int seq;

    printf("\n--- ADD NEW MOVIE ---\n");
    if (movieCount >= MAX_MOVIES) {
        printf("[Error] Maximum movie capacity (%d) reached.\n", MAX_MOVIES);
        return;
    }

    memset(&m, 0, sizeof(m));

    while (1) {
        printf("Enter Movie ID (press Enter to auto-generate M%03d): ", nextMovieSeq);
        if (!readLine(idInput, sizeof(idInput))) return;

        if (idInput[0] == '\0') {
            snprintf(m.movieId, sizeof(m.movieId), "M%03d", nextMovieSeq);
            if (findMovieIndexById(m.movieId) >= 0) {
                nextMovieSeq++;
                continue;
            }
            break;
        }
        if (strchr(idInput, '|') != NULL || strchr(idInput, ' ') != NULL) {
            printf("[Error] Movie ID cannot contain spaces or '|'.\n");
            continue;
        }
        if (findMovieIndexById(idInput) >= 0) {
            printf("[Error] Movie ID '%s' already exists. IDs must be unique.\n", idInput);
            continue;
        }
        snprintf(m.movieId, sizeof(m.movieId), "%s", idInput);
        break;
    }

    if (!readValidatedString("Enter Movie Title: ", m.title, sizeof(m.title), 0)) return;
    if (!readValidatedString("Enter Genre (e.g., Action, Sci-Fi, Drama): ", m.genre, sizeof(m.genre), 0)) return;
    if (!readValidatedString("Enter Language (e.g., English, Sinhala, Tamil): ", m.language, sizeof(m.language), 0)) return;
    m.durationMinutes = readIntInRange("Enter Duration in minutes (30-360): ", 30, 360);
    if (m.durationMinutes == -1) return;
    if (!readValidatedString("Enter Age Rating (e.g., G, PG, PG-13, R): ", m.rating, sizeof(m.rating), 0)) return;

    movies[movieCount++] = m;
    seq = extractSequenceNumber(m.movieId, "M");
    if (seq >= nextMovieSeq) nextMovieSeq = seq + 1;

    saveMovies();
    printf("\n[Success] Movie '%s' (%s) registered and saved to %s.\n",
           m.title, m.movieId, FILE_MOVIES);
}

/* Option 2: Register Customer */
void registerCustomer(void) {
    Customer c;
    char idInput[20];
    int catChoice, seq;

    printf("\n--- REGISTER CUSTOMER ---\n");
    if (customerCount >= MAX_CUSTOMERS) {
        printf("[Error] Maximum customer capacity (%d) reached.\n", MAX_CUSTOMERS);
        return;
    }

    memset(&c, 0, sizeof(c));

    while (1) {
        printf("Enter Customer ID (press Enter to auto-generate C%03d): ", nextCustomerSeq);
        if (!readLine(idInput, sizeof(idInput))) return;

        if (idInput[0] == '\0') {
            snprintf(c.customerId, sizeof(c.customerId), "C%03d", nextCustomerSeq);
            if (findCustomerIndexById(c.customerId) >= 0) {
                nextCustomerSeq++;
                continue;
            }
            break;
        }
        if (strchr(idInput, '|') != NULL || strchr(idInput, ' ') != NULL) {
            printf("[Error] Customer ID cannot contain spaces or '|'.\n");
            continue;
        }
        if (findCustomerIndexById(idInput) >= 0) {
            printf("[Error] Customer ID '%s' already exists. IDs must be unique.\n", idInput);
            continue;
        }
        snprintf(c.customerId, sizeof(c.customerId), "%s", idInput);
        break;
    }

    if (!readValidatedString("Enter Customer Full Name: ", c.name, sizeof(c.name), 0)) return;
    if (!readValidatedPhone("Enter Phone Number: ", c.phone, sizeof(c.phone))) return;
    if (!readValidatedString("Enter Email (optional, press Enter to skip): ", c.email, sizeof(c.email), 1)) return;
    if (c.email[0] == '\0') {
        strcpy(c.email, "N/A");
    }

    displayCustomerDiscountTable();
    catChoice = readIntInRange("Select Customer Category (1-3): ", 1, 3);
    if (catChoice == -1) return;
    c.category = (CustomerCategory)(catChoice - 1);

    customers[customerCount++] = c;
    seq = extractSequenceNumber(c.customerId, "C");
    if (seq >= nextCustomerSeq) nextCustomerSeq = seq + 1;

    saveCustomers();
    printf("\n[Success] Customer '%s' (%s | %s, %.0f%% discount) registered and saved to %s.\n",
           c.name, c.customerId, customerCategoryToStr(c.category),
           getCustomerDiscountRate(c.category), FILE_CUSTOMERS);
}

/* Option 3: Create Show */
void createShow(void) {
    Show s;
    char idInput[20], movieId[20], today[16];
    int mIdx, hallChoice, hIdx, startMin, overlapIdx, seq;

    printf("\n--- CREATE NEW SHOWTIME ---\n");
    if (showCount >= MAX_SHOWS) {
        printf("[Error] Maximum show capacity (%d) reached.\n", MAX_SHOWS);
        return;
    }
    if (movieCount == 0) {
        printf("[Error] No movies registered. Please add a movie first (Option 1).\n");
        return;
    }

    displayMovieList();
    if (!readValidatedString("\nEnter Movie ID for this show: ", movieId, sizeof(movieId), 0)) return;
    mIdx = findMovieIndexById(movieId);
    if (mIdx < 0) {
        printf("[Error] Movie ID '%s' not found.\n", movieId);
        return;
    }

    displayHallConfigurationTable();
    hallChoice = readIntInRange("Select Cinema Hall (1-4): ", 1, NUM_HALLS);
    if (hallChoice == -1) return;
    hIdx = findHallIndexById(hallChoice);
    if (hIdx < 0) {
        printf("[Error] Hall %d configuration not found.\n", hallChoice);
        return;
    }

    memset(&s, 0, sizeof(s));
    while (1) {
        printf("Enter Show ID (press Enter to auto-generate S%03d): ", nextShowSeq);
        if (!readLine(idInput, sizeof(idInput))) return;

        if (idInput[0] == '\0') {
            snprintf(s.showId, sizeof(s.showId), "S%03d", nextShowSeq);
            if (findShowIndexById(s.showId) >= 0) {
                nextShowSeq++;
                continue;
            }
            break;
        }
        if (strchr(idInput, '|') != NULL || strchr(idInput, ' ') != NULL) {
            printf("[Error] Show ID cannot contain spaces or '|'.\n");
            continue;
        }
        if (findShowIndexById(idInput) >= 0) {
            printf("[Error] Show ID '%s' already exists. IDs must be unique.\n", idInput);
            continue;
        }
        snprintf(s.showId, sizeof(s.showId), "%s", idInput);
        break;
    }

    strcpy(s.movieId, movies[mIdx].movieId);
    s.hallId = halls[hIdx].hallId;
    s.capacity = halls[hIdx].capacity;
    s.bookedSeatsCount = 0;

    getCurrentDateStr(today, sizeof(today));
    {
        char datePrompt[80];
        snprintf(datePrompt, sizeof(datePrompt),
                 "Enter Show Date YYYY-MM-DD (press Enter for today %s): ", today);
        if (!readValidDate(datePrompt, s.showDate, sizeof(s.showDate), today)) return;
    }

    if (!readValidTimeSlot("Enter Start Time (24-hour HH:MM, e.g., 19:30): ",
                           s.startTime, sizeof(s.startTime))) {
        return;
    }

    startMin = timeSlotToMinutes(s.startTime);
    overlapIdx = findHallShowOverlap(s.hallId, s.showDate, startMin, movies[mIdx].durationMinutes);
    if (overlapIdx >= 0) {
        int omIdx = findMovieIndexById(shows[overlapIdx].movieId);
        printf("[Error] Schedule Conflict: Hall %d already has Show %s ('%s') on %s at %s "
               "(including %d-min turnover buffer).\n",
               s.hallId, shows[overlapIdx].showId,
               (omIdx >= 0) ? movies[omIdx].title : shows[overlapIdx].movieId,
               shows[overlapIdx].showDate, shows[overlapIdx].startTime,
               SHOW_TURNOVER_BUFFER_MIN);
        return;
    }

    if (isShowStarted(&s)) {
        char nowStr[24];
        getCurrentDateTimeStr(nowStr, sizeof(nowStr));
        printf("[Warning] Showtime (%s %s) is at or before current system time (%s).\n",
               s.showDate, s.startTime, nowStr);
        printf("          Bookings will be blocked for this show due to the start-time rule.\n");
        if (!readYesNo("Do you still want to create this past show record? (Y/N): ")) {
            printf("[Info] Show creation cancelled.\n");
            return;
        }
    }

    shows[showCount++] = s;
    seq = extractSequenceNumber(s.showId, "S");
    if (seq >= nextShowSeq) nextShowSeq = seq + 1;

    saveShows();
    printf("\n[Success] Show %s created: '%s' in %s (%d seats) on %s at %s.\n",
           s.showId, movies[mIdx].title, halls[hIdx].name,
           s.capacity, s.showDate, s.startTime);
}

/* Option 4: View Available Shows */
void viewAvailableShows(void) {
    int i, filterChoice, printed = 0;
    char nowStr[24];

    printf("\n--- VIEW AVAILABLE SHOWS ---\n");
    if (showCount == 0) {
        printf("[Info] No shows scheduled yet. Create a show using Option 3.\n");
        return;
    }

    getCurrentDateTimeStr(nowStr, sizeof(nowStr));
    printf("Current System Time: %s\n", nowStr);
    printf("  1. Show Open & Bookable Shows Only\n");
    printf("  2. Show All Scheduled Shows (Including Sold Out & Started)\n");
    filterChoice = readIntInRange("Select view option (1-2): ", 1, 2);
    if (filterChoice == -1) return;

    printf("\n+---------+--------------------------+--------+------------+-------+---------+-------+----------+\n");
    printf("| Show ID | Movie Title              | Hall   | Date       | Start | Booked  | Avail | Status   |\n");
    printf("+---------+--------------------------+--------+------------+-------+---------+-------+----------+\n");

    for (i = 0; i < showCount; i++) {
        int started = isShowStarted(&shows[i]);
        int avail = shows[i].capacity - shows[i].bookedSeatsCount;

        if (filterChoice == 1 && (started || avail <= 0)) {
            continue;
        }
        displayShowTableRow(&shows[i]);
        printed++;
    }

    printf("+---------+--------------------------+--------+------------+-------+---------+-------+----------+\n");
    if (printed == 0) {
        printf("[Info] No matching shows found for the selected filter.\n");
    } else {
        printf("Total shows listed: %d\n", printed);
    }
}

/* Option 5: Check Seat Availability */
void checkSeatAvailability(void) {
    char showId[20];
    int sIdx, i;

    printf("\n--- CHECK SEAT AVAILABILITY ---\n");
    if (showCount == 0) {
        printf("[Info] No shows scheduled yet.\n");
        return;
    }

    printf("\nScheduled Shows:\n");
    printf("+---------+--------------------------+--------+------------+-------+---------+-------+----------+\n");
    printf("| Show ID | Movie Title              | Hall   | Date       | Start | Booked  | Avail | Status   |\n");
    printf("+---------+--------------------------+--------+------------+-------+---------+-------+----------+\n");
    for (i = 0; i < showCount; i++) {
        displayShowTableRow(&shows[i]);
    }
    printf("+---------+--------------------------+--------+------------+-------+---------+-------+----------+\n");

    if (!readValidatedString("\nEnter Show ID to inspect seat layout: ", showId, sizeof(showId), 0)) {
        return;
    }

    sIdx = findShowIndexById(showId);
    if (sIdx < 0) {
        printf("[Error] Show ID '%s' not found.\n", showId);
        return;
    }

    displaySeatMapForShow(&shows[sIdx]);
}

/* Option 6: Book Tickets */
void bookTickets(void) {
    char custId[20], showId[20], seatInput[24], seatsCsv[48];
    int cIdx, sIdx, hIdx, availSeats, maxAllowed, numSeats;
    int selectedIndices[MAX_SEATS_PER_BOOKING];
    char selectedCodes[MAX_SEATS_PER_BOOKING][8];
    double subtotal = 0.0, discountRate, discountAmount, finalAmount;
    int i, j;
    Booking b;
    BookingHistoryRecord hist;

    printf("\n--- BOOK TICKETS ---\n");
    if (activeBookingCount >= MAX_BOOKINGS) {
        printf("[Error] Maximum active booking storage (%d) reached.\n", MAX_BOOKINGS);
        return;
    }
    if (customerCount == 0) {
        printf("[Error] No customers registered. Please register a customer first (Option 2).\n");
        return;
    }
    if (showCount == 0) {
        printf("[Error] No shows scheduled. Please create a show first (Option 3).\n");
        return;
    }

    displayCustomerList();
    if (!readValidatedString("\nEnter Customer ID: ", custId, sizeof(custId), 0)) return;
    cIdx = findCustomerIndexById(custId);
    if (cIdx < 0) {
        printf("[Error] Customer ID '%s' not found.\n", custId);
        return;
    }

    printf("\nScheduled Shows:\n");
    printf("+---------+--------------------------+--------+------------+-------+---------+-------+----------+\n");
    printf("| Show ID | Movie Title              | Hall   | Date       | Start | Booked  | Avail | Status   |\n");
    printf("+---------+--------------------------+--------+------------+-------+---------+-------+----------+\n");
    for (i = 0; i < showCount; i++) {
        displayShowTableRow(&shows[i]);
    }
    printf("+---------+--------------------------+--------+------------+-------+---------+-------+----------+\n");

    if (!readValidatedString("\nEnter Show ID to book: ", showId, sizeof(showId), 0)) return;
    sIdx = findShowIndexById(showId);
    if (sIdx < 0) {
        printf("[Error] Show ID '%s' not found.\n", showId);
        return;
    }

    /* Business Rule 4: A show cannot be booked after its starting time */
    if (isShowStarted(&shows[sIdx])) {
        char nowStr[24];
        getCurrentDateTimeStr(nowStr, sizeof(nowStr));
        printf("[Rule Violation] Show %s (%s at %s) has already started (current time: %s).\n",
               shows[sIdx].showId, shows[sIdx].showDate, shows[sIdx].startTime, nowStr);
        printf("                 Bookings are not allowed after a show's starting time.\n");
        return;
    }

    /* Business Rule 2: Each show has a fixed capacity */
    availSeats = shows[sIdx].capacity - shows[sIdx].bookedSeatsCount;
    if (availSeats <= 0) {
        printf("[Rule Violation] Show %s is SOLD OUT (capacity %d/%d reached).\n",
               shows[sIdx].showId, shows[sIdx].bookedSeatsCount, shows[sIdx].capacity);
        return;
    }

    hIdx = findHallIndexById(shows[sIdx].hallId);
    if (hIdx < 0) {
        printf("[Error] Hall configuration missing for Hall %d.\n", shows[sIdx].hallId);
        return;
    }

    displaySeatMapForShow(&shows[sIdx]);

    /* Business Rule 3: Maximum 5 seats per transaction */
    maxAllowed = (availSeats < MAX_SEATS_PER_BOOKING) ? availSeats : MAX_SEATS_PER_BOOKING;
    while (1) {
        char prompt[100];
        snprintf(prompt, sizeof(prompt),
                 "\nEnter number of seats to book (1-%d; max %d per transaction): ",
                 maxAllowed, MAX_SEATS_PER_BOOKING);
        numSeats = readIntInRange(prompt, 1, 100);
        if (numSeats == -1) return;

        if (numSeats > MAX_SEATS_PER_BOOKING) {
            printf("[Rule Violation] A customer can book a maximum of %d seats per transaction.\n",
                   MAX_SEATS_PER_BOOKING);
            continue;
        }
        if (numSeats > availSeats) {
            printf("[Rule Violation] Only %d seat(s) remain available for this show (capacity %d).\n",
                   availSeats, shows[sIdx].capacity);
            continue;
        }
        break;
    }

    /* Select individual seats with duplicate & occupancy validation */
    for (i = 0; i < numSeats; i++) {
        while (1) {
            int seatIdx = -1;
            int dupInTx = 0;
            char normCode[8];
            char seatPrompt[80];
            SeatCategory cat;

            snprintf(seatPrompt, sizeof(seatPrompt),
                     "Enter Seat %d of %d (e.g., A01 to %c%02d, or 0 to abort): ",
                     i + 1, numSeats, 'A' + halls[hIdx].rows - 1, halls[hIdx].cols);
            printf("%s", seatPrompt);
            if (!readLine(seatInput, sizeof(seatInput))) return;

            if (strcmp(seatInput, "0") == 0) {
                printf("[Info] Booking aborted by user.\n");
                return;
            }

            if (!parseSeatCodeForHall(&halls[hIdx], seatInput, NULL, NULL,
                                      &seatIdx, normCode, sizeof(normCode))) {
                printf("[Error] Invalid seat code '%s' for %s (valid rows A-%c, cols 01-%02d).\n",
                       seatInput, halls[hIdx].name,
                       'A' + halls[hIdx].rows - 1, halls[hIdx].cols);
                continue;
            }

            /* Business Rule 1: Seat cannot be booked twice for the same show */
            if (shows[sIdx].seatMap[seatIdx] != 0) {
                printf("[Rule Violation] Seat %s is already booked for Show %s. Choose another seat.\n",
                       normCode, shows[sIdx].showId);
                continue;
            }

            for (j = 0; j < i; j++) {
                if (selectedIndices[j] == seatIdx) {
                    dupInTx = 1;
                    break;
                }
            }
            if (dupInTx) {
                printf("[Rule Violation] Seat %s was already selected in this transaction. Choose another seat.\n",
                       normCode);
                continue;
            }

            cat = getSeatCategoryForIndex(&halls[hIdx], seatIdx);
            selectedIndices[i] = seatIdx;
            strcpy(selectedCodes[i], normCode);
            subtotal += getSeatCategoryPrice(cat);
            printf("  -> Selected Seat %s (%s - Rs. %.2f)\n",
                   normCode, seatCategoryToStr(cat), getSeatCategoryPrice(cat));
            break;
        }
    }

    /* Calculate pricing and discount */
    discountRate = getCustomerDiscountRate(customers[cIdx].category);
    discountAmount = subtotal * (discountRate / 100.0);
    finalAmount = subtotal - discountAmount;

    formatSeatListString(selectedCodes, numSeats, seatsCsv, sizeof(seatsCsv));

    printf("\n--- BOOKING SUMMARY ---\n");
    printf("  Customer      : %s (%s - %s)\n",
           customers[cIdx].name, customers[cIdx].customerId,
           customerCategoryToStr(customers[cIdx].category));
    printf("  Show          : %s (%s at %s, Hall %d)\n",
           shows[sIdx].showId, shows[sIdx].showDate, shows[sIdx].startTime, shows[sIdx].hallId);
    printf("  Seats (%d)     : %s\n", numSeats, seatsCsv);
    printf("  Subtotal      : Rs. %.2f\n", subtotal);
    printf("  Discount      : Rs. %.2f (%.0f%%)\n", discountAmount, discountRate);
    printf("  Final Payable : Rs. %.2f\n", finalAmount);

    if (!readYesNo("\nConfirm booking and issue ticket? (Y/N): ")) {
        printf("[Info] Booking cancelled before confirmation.\n");
        return;
    }

    /* Commit seat allocations */
    for (i = 0; i < numSeats; i++) {
        shows[sIdx].seatMap[selectedIndices[i]] = 1;
        shows[sIdx].bookedSeatsCount++;
    }

    /* Create Active Booking record */
    memset(&b, 0, sizeof(b));
    snprintf(b.bookingId, sizeof(b.bookingId), "B%04d", nextBookingSeq++);
    strcpy(b.showId, shows[sIdx].showId);
    strcpy(b.customerId, customers[cIdx].customerId);
    b.customerCategory = customers[cIdx].category;
    b.seatCount = numSeats;
    for (i = 0; i < numSeats; i++) {
        strcpy(b.seats[i], selectedCodes[i]);
    }
    b.subtotal = subtotal;
    b.discountRate = discountRate;
    b.discountAmount = discountAmount;
    b.finalAmount = finalAmount;
    getCurrentDateTimeStr(b.bookingTimestamp, sizeof(b.bookingTimestamp));
    b.status = BOOKING_ACTIVE;

    activeBookings[activeBookingCount++] = b;

    /* Append BOOKED record to booking_history.txt */
    memset(&hist, 0, sizeof(hist));
    snprintf(hist.historyId, sizeof(hist.historyId), "H%04d", nextHistorySeq++);
    strcpy(hist.bookingId, b.bookingId);
    strcpy(hist.eventType, "BOOKED");
    strcpy(hist.showId, b.showId);
    strcpy(hist.movieId, shows[sIdx].movieId);
    hist.hallId = shows[sIdx].hallId;
    strcpy(hist.customerId, b.customerId);
    hist.customerCategory = b.customerCategory;
    hist.seatCount = b.seatCount;
    strcpy(hist.seatsList, seatsCsv);
    hist.subtotal = b.subtotal;
    hist.discountRate = b.discountRate;
    hist.discountAmount = b.discountAmount;
    hist.finalAmount = b.finalAmount;
    strcpy(hist.eventTimestamp, b.bookingTimestamp);
    strcpy(hist.notes, "Tickets booked");

    if (historyCount < MAX_HISTORY) {
        bookingHistory[historyCount++] = hist;
    }

    saveShows();
    saveActiveBookings();
    appendBookingHistoryRecord(&hist);

    printf("\n[Success] Booking %s confirmed! Saved to %s and logged in %s.\n",
           b.bookingId, FILE_BOOKINGS, FILE_BOOKING_HISTORY);
    printFormattedTicket(&b);
}

/* Option 7: Cancel Booking */
void cancelBooking(void) {
    char bookingId[20], reason[100], seatsCsv[48];
    int bIdx, sIdx, hIdx, i;
    Booking cancelled;
    BookingHistoryRecord hist;

    printf("\n--- CANCEL BOOKING ---\n");
    if (activeBookingCount == 0) {
        printf("[Info] No active bookings to cancel.\n");
        return;
    }

    printf("\nActive Bookings:\n");
    printf("+----------+---------+-------------+----------+-------+--------------------+-------------+\n");
    printf("| Booking  | Show ID | Customer ID | Category | Seats | Seat Codes         | Final (Rs.) |\n");
    printf("+----------+---------+-------------+----------+-------+--------------------+-------------+\n");
    for (i = 0; i < activeBookingCount; i++) {
        formatSeatListString(activeBookings[i].seats, activeBookings[i].seatCount,
                             seatsCsv, sizeof(seatsCsv));
        printf("| %-8s | %-7s | %-11s | %-8s | %5d | %-18.18s | %11.2f |\n",
               activeBookings[i].bookingId,
               activeBookings[i].showId,
               activeBookings[i].customerId,
               customerCategoryToStr(activeBookings[i].customerCategory),
               activeBookings[i].seatCount,
               seatsCsv,
               activeBookings[i].finalAmount);
    }
    printf("+----------+---------+-------------+----------+-------+--------------------+-------------+\n");

    if (!readValidatedString("\nEnter Booking ID to cancel: ", bookingId, sizeof(bookingId), 0)) {
        return;
    }

    bIdx = findActiveBookingIndexById(bookingId);
    if (bIdx < 0) {
        printf("[Error] Active Booking ID '%s' not found (it may already be cancelled).\n", bookingId);
        return;
    }

    cancelled = activeBookings[bIdx];
    formatSeatListString(cancelled.seats, cancelled.seatCount, seatsCsv, sizeof(seatsCsv));

    printf("\nBooking Found: %s | Show: %s | Customer: %s | Seats (%d): %s | Amount: Rs. %.2f\n",
           cancelled.bookingId, cancelled.showId, cancelled.customerId,
           cancelled.seatCount, seatsCsv, cancelled.finalAmount);

    if (!readYesNo("Confirm cancellation of this booking? (Y/N): ")) {
        printf("[Info] Cancellation aborted.\n");
        return;
    }

    if (!readValidatedString("Enter cancellation reason (optional, Enter for default): ",
                             reason, sizeof(reason), 1)) {
        return;
    }
    if (reason[0] == '\0') {
        strcpy(reason, "Customer requested cancellation");
    }

    /* Business Rule 5: Cancelled seats must immediately become available again */
    sIdx = findShowIndexById(cancelled.showId);
    if (sIdx >= 0) {
        hIdx = findHallIndexById(shows[sIdx].hallId);
        if (hIdx >= 0) {
            for (i = 0; i < cancelled.seatCount; i++) {
                int seatIdx = -1;
                if (parseSeatCodeForHall(&halls[hIdx], cancelled.seats[i],
                                         NULL, NULL, &seatIdx, NULL, 0)) {
                    if (seatIdx >= 0 && seatIdx < shows[sIdx].capacity &&
                        shows[sIdx].seatMap[seatIdx] == 1) {
                        shows[sIdx].seatMap[seatIdx] = 0;
                        if (shows[sIdx].bookedSeatsCount > 0) {
                            shows[sIdx].bookedSeatsCount--;
                        }
                    }
                }
            }
        }
    }

    /* Remove from activeBookings[] */
    for (i = bIdx; i < activeBookingCount - 1; i++) {
        activeBookings[i] = activeBookings[i + 1];
    }
    activeBookingCount--;

    /* Append CANCELLED record to booking_history.txt */
    memset(&hist, 0, sizeof(hist));
    snprintf(hist.historyId, sizeof(hist.historyId), "H%04d", nextHistorySeq++);
    strcpy(hist.bookingId, cancelled.bookingId);
    strcpy(hist.eventType, "CANCELLED");
    strcpy(hist.showId, cancelled.showId);
    strcpy(hist.movieId, (sIdx >= 0) ? shows[sIdx].movieId : "UNKNOWN");
    hist.hallId = (sIdx >= 0) ? shows[sIdx].hallId : 0;
    strcpy(hist.customerId, cancelled.customerId);
    hist.customerCategory = cancelled.customerCategory;
    hist.seatCount = cancelled.seatCount;
    strcpy(hist.seatsList, seatsCsv);
    hist.subtotal = cancelled.subtotal;
    hist.discountRate = cancelled.discountRate;
    hist.discountAmount = cancelled.discountAmount;
    hist.finalAmount = cancelled.finalAmount;
    getCurrentDateTimeStr(hist.eventTimestamp, sizeof(hist.eventTimestamp));
    snprintf(hist.notes, sizeof(hist.notes), "%s", reason);

    if (historyCount < MAX_HISTORY) {
        bookingHistory[historyCount++] = hist;
    }

    saveShows();
    saveActiveBookings();
    appendBookingHistoryRecord(&hist);

    printf("\n[Success] Booking %s cancelled. %d seat(s) [%s] are now available again.\n",
           cancelled.bookingId, cancelled.seatCount, seatsCsv);
    printf("          Updated %s & %s; appended cancellation record to %s.\n",
           FILE_BOOKINGS, FILE_SHOWS, FILE_BOOKING_HISTORY);
}

/* Submenu for Searching Booking Records (Functional Requirement #9) */
void searchBookingsSubmenu(void) {
    int choice, i, found;
    char query[64];

    printf("\n--- SEARCH BOOKING RECORDS ---\n");
    printf("  1. Search by Booking ID (Active & History)\n");
    printf("  2. Search by Customer ID or Customer Name\n");
    printf("  3. Search by Show ID\n");
    printf("  4. Back\n");

    choice = readIntInRange("Select search option (1-4): ", 1, 4);
    if (choice == -1 || choice == 4) return;

    if (choice == 1) {
        int bIdx;
        if (!readValidatedString("Enter Booking ID: ", query, sizeof(query), 0)) return;

        bIdx = findActiveBookingIndexById(query);
        if (bIdx >= 0) {
            printf("\n[Active Booking Match]");
            printFormattedTicket(&activeBookings[bIdx]);
        } else {
            printf("\n[Info] '%s' is not in active bookings.\n", query);
        }

        found = 0;
        printf("\nMatching History Log Entries:\n");
        printf("+---------+---------+-----------+--------+--------+----------+----+--------------------+-----------+------------------+\n");
        printf("| Hist ID | Book ID | Event     | Show   | Cust   | Category | Qt | Seats              | Final Rs. | Timestamp        |\n");
        printf("+---------+---------+-----------+--------+--------+----------+----+--------------------+-----------+------------------+\n");
        for (i = 0; i < historyCount; i++) {
            if (equalsIgnoreCase(bookingHistory[i].bookingId, query)) {
                displayHistoryRecordBrief(&bookingHistory[i]);
                found++;
            }
        }
        printf("+---------+---------+-----------+--------+--------+----------+----+--------------------+-----------+------------------+\n");
        if (found == 0) {
            printf("[Info] No history records found for Booking ID '%s'.\n", query);
        }
    } else if (choice == 2) {
        if (!readValidatedString("Enter Customer ID or Name keyword: ", query, sizeof(query), 0)) return;

        found = 0;
        printf("\nMatching Active Bookings:\n");
        printf("+----------+---------+-------------+----------------------+----------+-------+--------------------+-------------+\n");
        printf("| Booking  | Show ID | Customer ID | Customer Name        | Category | Seats | Seat Codes         | Final (Rs.) |\n");
        printf("+----------+---------+-------------+----------------------+----------+-------+--------------------+-------------+\n");
        for (i = 0; i < activeBookingCount; i++) {
            int cIdx = findCustomerIndexById(activeBookings[i].customerId);
            const char *cName = (cIdx >= 0) ? customers[cIdx].name : "Unknown";
            if (equalsIgnoreCase(activeBookings[i].customerId, query) ||
                containsIgnoreCase(cName, query)) {
                char seatsCsv[48];
                formatSeatListString(activeBookings[i].seats, activeBookings[i].seatCount,
                                     seatsCsv, sizeof(seatsCsv));
                printf("| %-8s | %-7s | %-11s | %-20.20s | %-8s | %5d | %-18.18s | %11.2f |\n",
                       activeBookings[i].bookingId,
                       activeBookings[i].showId,
                       activeBookings[i].customerId,
                       cName,
                       customerCategoryToStr(activeBookings[i].customerCategory),
                       activeBookings[i].seatCount,
                       seatsCsv,
                       activeBookings[i].finalAmount);
                found++;
            }
        }
        printf("+----------+---------+-------------+----------------------+----------+-------+--------------------+-------------+\n");
        if (found == 0) {
            printf("[Info] No active bookings matched '%s'.\n", query);
        }

        found = 0;
        printf("\nMatching History Log Entries:\n");
        printf("+---------+---------+-----------+--------+--------+----------+----+--------------------+-----------+------------------+\n");
        printf("| Hist ID | Book ID | Event     | Show   | Cust   | Category | Qt | Seats              | Final Rs. | Timestamp        |\n");
        printf("+---------+---------+-----------+--------+--------+----------+----+--------------------+-----------+------------------+\n");
        for (i = 0; i < historyCount; i++) {
            int cIdx = findCustomerIndexById(bookingHistory[i].customerId);
            const char *cName = (cIdx >= 0) ? customers[cIdx].name : "Unknown";
            if (equalsIgnoreCase(bookingHistory[i].customerId, query) ||
                containsIgnoreCase(cName, query)) {
                displayHistoryRecordBrief(&bookingHistory[i]);
                found++;
            }
        }
        printf("+---------+---------+-----------+--------+--------+----------+----+--------------------+-----------+------------------+\n");
        if (found == 0) {
            printf("[Info] No history records matched '%s'.\n", query);
        }
    } else if (choice == 3) {
        if (!readValidatedString("Enter Show ID: ", query, sizeof(query), 0)) return;

        found = 0;
        printf("\nActive Bookings for Show %s:\n", query);
        printf("+----------+---------+-------------+----------+-------+--------------------+-------------+\n");
        printf("| Booking  | Show ID | Customer ID | Category | Seats | Seat Codes         | Final (Rs.) |\n");
        printf("+----------+---------+-------------+----------+-------+--------------------+-------------+\n");
        for (i = 0; i < activeBookingCount; i++) {
            if (equalsIgnoreCase(activeBookings[i].showId, query)) {
                char seatsCsv[48];
                formatSeatListString(activeBookings[i].seats, activeBookings[i].seatCount,
                                     seatsCsv, sizeof(seatsCsv));
                printf("| %-8s | %-7s | %-11s | %-8s | %5d | %-18.18s | %11.2f |\n",
                       activeBookings[i].bookingId,
                       activeBookings[i].showId,
                       activeBookings[i].customerId,
                       customerCategoryToStr(activeBookings[i].customerCategory),
                       activeBookings[i].seatCount,
                       seatsCsv,
                       activeBookings[i].finalAmount);
                found++;
            }
        }
        printf("+----------+---------+-------------+----------+-------+--------------------+-------------+\n");
        if (found == 0) {
            printf("[Info] No active bookings found for Show '%s'.\n", query);
        }
    }
}

/* Option 8: Print Ticket (and Search Booking Records) */
void printTicketAndSearchMenu(void) {
    int choice, i;
    char bookingId[20];

    printf("\n--- PRINT TICKET & SEARCH BOOKINGS ---\n");
    printf("  1. Print Ticket by Booking ID\n");
    printf("  2. Search Booking Records (by Booking ID / Customer / Show)\n");
    printf("  3. View All Active Bookings\n");
    printf("  4. View Complete Booking History Log\n");
    printf("  5. Back to Main Menu\n");

    choice = readIntInRange("Select option (1-5): ", 1, 5);
    if (choice == -1 || choice == 5) return;

    if (choice == 1) {
        int bIdx;
        if (activeBookingCount == 0) {
            printf("[Info] No active bookings available to print.\n");
            return;
        }
        if (!readValidatedString("Enter Booking ID to print ticket: ", bookingId, sizeof(bookingId), 0)) {
            return;
        }
        bIdx = findActiveBookingIndexById(bookingId);
        if (bIdx < 0) {
            printf("[Error] Active Booking ID '%s' not found.\n", bookingId);
            return;
        }
        printFormattedTicket(&activeBookings[bIdx]);
    } else if (choice == 2) {
        searchBookingsSubmenu();
    } else if (choice == 3) {
        if (activeBookingCount == 0) {
            printf("[Info] No active bookings found.\n");
            return;
        }
        printf("\n+----------+---------+-------------+----------+-------+--------------------+-------------+------------------+\n");
        printf("| Booking  | Show ID | Customer ID | Category | Seats | Seat Codes         | Final (Rs.) | Booked At        |\n");
        printf("+----------+---------+-------------+----------+-------+--------------------+-------------+------------------+\n");
        for (i = 0; i < activeBookingCount; i++) {
            char seatsCsv[48];
            formatSeatListString(activeBookings[i].seats, activeBookings[i].seatCount,
                                 seatsCsv, sizeof(seatsCsv));
            printf("| %-8s | %-7s | %-11s | %-8s | %5d | %-18.18s | %11.2f | %-16s |\n",
                   activeBookings[i].bookingId,
                   activeBookings[i].showId,
                   activeBookings[i].customerId,
                   customerCategoryToStr(activeBookings[i].customerCategory),
                   activeBookings[i].seatCount,
                   seatsCsv,
                   activeBookings[i].finalAmount,
                   activeBookings[i].bookingTimestamp);
        }
        printf("+----------+---------+-------------+----------+-------+--------------------+-------------+------------------+\n");
    } else if (choice == 4) {
        if (historyCount == 0) {
            printf("[Info] Booking history log is currently empty.\n");
            return;
        }
        printf("\n+---------+---------+-----------+--------+--------+----------+----+--------------------+-----------+------------------+\n");
        printf("| Hist ID | Book ID | Event     | Show   | Cust   | Category | Qt | Seats              | Final Rs. | Timestamp        |\n");
        printf("+---------+---------+-----------+--------+--------+----------+----+--------------------+-----------+------------------+\n");
        for (i = 0; i < historyCount; i++) {
            displayHistoryRecordBrief(&bookingHistory[i]);
        }
        printf("+---------+---------+-----------+--------+--------+----------+----+--------------------+-----------+------------------+\n");
    }
}

/* Option 9: View Statistics (Part C) */
void viewStatistics(void) {
    int i, j;
    int totalTicketsSold = 0;
    int totalCapacityAcrossShows = 0;
    int totalAvailableSeats = 0;
    int cancelledBookingsCount = 0;
    int cancelledTicketsCount = 0;
    double totalGrossRevenue = 0.0;
    double totalDiscountsGiven = 0.0;
    double totalNetRevenue = 0.0;
    double cancelledRefundValue = 0.0;

    int custCatBookings[NUM_CUSTOMER_CATEGORIES] = {0, 0, 0};
    int custCatTickets[NUM_CUSTOMER_CATEGORIES] = {0, 0, 0};
    double custCatRevenue[NUM_CUSTOMER_CATEGORIES] = {0.0, 0.0, 0.0};

    int seatCatSold[NUM_SEAT_CATEGORIES] = {0, 0, 0, 0};
    double seatCatGross[NUM_SEAT_CATEGORIES] = {0.0, 0.0, 0.0, 0.0};

    int mostPopularMovieIdx = -1;
    int mostPopularTickets = 0;
    double mostPopularRevenue = -1.0;

    /* Aggregate show capacities & available seats */
    for (i = 0; i < showCount; i++) {
        totalCapacityAcrossShows += shows[i].capacity;
        totalAvailableSeats += (shows[i].capacity - shows[i].bookedSeatsCount);
    }

    /* Aggregate active bookings */
    for (i = 0; i < activeBookingCount; i++) {
        const Booking *b = &activeBookings[i];
        int sIdx = findShowIndexById(b->showId);
        int hIdx = (sIdx >= 0) ? findHallIndexById(shows[sIdx].hallId) : -1;

        totalTicketsSold += b->seatCount;
        totalGrossRevenue += b->subtotal;
        totalDiscountsGiven += b->discountAmount;
        totalNetRevenue += b->finalAmount;

        if (b->customerCategory >= 0 && b->customerCategory < NUM_CUSTOMER_CATEGORIES) {
            custCatBookings[b->customerCategory]++;
            custCatTickets[b->customerCategory] += b->seatCount;
            custCatRevenue[b->customerCategory] += b->finalAmount;
        }

        if (hIdx >= 0) {
            for (j = 0; j < b->seatCount; j++) {
                int seatIdx = -1;
                if (parseSeatCodeForHall(&halls[hIdx], b->seats[j], NULL, NULL, &seatIdx, NULL, 0)) {
                    SeatCategory sc = getSeatCategoryForIndex(&halls[hIdx], seatIdx);
                    seatCatSold[sc]++;
                    seatCatGross[sc] += getSeatCategoryPrice(sc);
                }
            }
        }
    }

    /* Aggregate cancellation counts from append-only history */
    for (i = 0; i < historyCount; i++) {
        if (equalsIgnoreCase(bookingHistory[i].eventType, "CANCELLED")) {
            cancelledBookingsCount++;
            cancelledTicketsCount += bookingHistory[i].seatCount;
            cancelledRefundValue += bookingHistory[i].finalAmount;
        }
    }

    printf("\n================================================================================\n");
    printf("                      CINEMA MANAGEMENT SYSTEM - STATISTICS                     \n");
    printf("================================================================================\n");
    printf("  Registered Movies         : %d\n", movieCount);
    printf("  Registered Customers      : %d\n", customerCount);
    printf("  Scheduled Shows           : %d\n", showCount);
    printf("--------------------------------------------------------------------------------\n");
    printf("  Total Bookings (All-Time) : %d  (Active: %d | Cancelled: %d)\n",
           activeBookingCount + cancelledBookingsCount,
           activeBookingCount, cancelledBookingsCount);
    printf("  Total Tickets Sold        : %d\n", totalTicketsSold);
    printf("  Cancelled Tickets         : %d  (Cancelled Value: Rs. %.2f)\n",
           cancelledTicketsCount, cancelledRefundValue);
    printf("  Total Available Seats     : %d  (out of %d scheduled seats)\n",
           totalAvailableSeats, totalCapacityAcrossShows);
    printf("--------------------------------------------------------------------------------\n");
    printf("  Gross Ticket Sales        : Rs. %12.2f\n", totalGrossRevenue);
    printf("  Total Customer Discounts  : Rs. %12.2f\n", totalDiscountsGiven);
    printf("  NET REVENUE (Active)      : Rs. %12.2f\n", totalNetRevenue);

    /* Revenue per Movie + Most Popular Movie */
    printf("\n--- REVENUE PER MOVIE ---\n");
    if (movieCount == 0) {
        printf("  [Info] No movies registered.\n");
    } else {
        printf("+----------+--------------------------+-------+--------+--------+-------------+-------------+\n");
        printf("| Movie ID | Title                    | Shows | Sold   | Cancel | Gross (Rs.) | Net (Rs.)   |\n");
        printf("+----------+--------------------------+-------+--------+--------+-------------+-------------+\n");
        for (i = 0; i < movieCount; i++) {
            int mShows = 0, mSold = 0, mCancelled = 0;
            double mGross = 0.0, mNet = 0.0;

            for (j = 0; j < showCount; j++) {
                if (equalsIgnoreCase(shows[j].movieId, movies[i].movieId)) {
                    mShows++;
                }
            }
            for (j = 0; j < activeBookingCount; j++) {
                int sIdx = findShowIndexById(activeBookings[j].showId);
                if (sIdx >= 0 && equalsIgnoreCase(shows[sIdx].movieId, movies[i].movieId)) {
                    mSold += activeBookings[j].seatCount;
                    mGross += activeBookings[j].subtotal;
                    mNet += activeBookings[j].finalAmount;
                }
            }
            for (j = 0; j < historyCount; j++) {
                if (equalsIgnoreCase(bookingHistory[j].eventType, "CANCELLED") &&
                    equalsIgnoreCase(bookingHistory[j].movieId, movies[i].movieId)) {
                    mCancelled += bookingHistory[j].seatCount;
                }
            }

            printf("| %-8s | %-24.24s | %5d | %6d | %6d | %11.2f | %11.2f |\n",
                   movies[i].movieId, movies[i].title,
                   mShows, mSold, mCancelled, mGross, mNet);

            if (mSold > mostPopularTickets ||
                (mSold > 0 && mSold == mostPopularTickets && mNet > mostPopularRevenue)) {
                mostPopularTickets = mSold;
                mostPopularRevenue = mNet;
                mostPopularMovieIdx = i;
            }
        }
        printf("+----------+--------------------------+-------+--------+--------+-------------+-------------+\n");

        if (mostPopularMovieIdx >= 0 && mostPopularTickets > 0) {
            printf("  Most Popular Movie: %s (%s) - %d ticket(s) sold | Net Revenue: Rs. %.2f\n",
                   movies[mostPopularMovieIdx].title,
                   movies[mostPopularMovieIdx].movieId,
                   mostPopularTickets,
                   mostPopularRevenue);
        } else {
            printf("  Most Popular Movie: N/A (no active ticket sales yet)\n");
        }
    }

    /* Hall-Wise Occupancy Percentage */
    printf("\n--- HALL-WISE OCCUPANCY PERCENTAGE ---\n");
    printf("+---------+----------+-------+---------------+------------+------------+-----------+-------------+\n");
    printf("| Hall    | Capacity | Shows | Offered Seats | Seats Sold | Avail Seat | Occupancy | Revenue Rs. |\n");
    printf("+---------+----------+-------+---------------+------------+------------+-----------+-------------+\n");
    for (i = 0; i < hallCount; i++) {
        int hShows = 0, hOffered = 0, hSold = 0;
        double hRev = 0.0, occPct = 0.0;

        for (j = 0; j < showCount; j++) {
            if (shows[j].hallId == halls[i].hallId) {
                hShows++;
                hOffered += shows[j].capacity;
                hSold += shows[j].bookedSeatsCount;
            }
        }
        for (j = 0; j < activeBookingCount; j++) {
            int sIdx = findShowIndexById(activeBookings[j].showId);
            if (sIdx >= 0 && shows[sIdx].hallId == halls[i].hallId) {
                hRev += activeBookings[j].finalAmount;
            }
        }
        if (hOffered > 0) {
            occPct = ((double)hSold / (double)hOffered) * 100.0;
        }
        printf("| %-7s | %8d | %5d | %13d | %10d | %10d | %8.2f%% | %11.2f |\n",
               halls[i].name, halls[i].capacity, hShows, hOffered,
               hSold, hOffered - hSold, occPct, hRev);
    }
    printf("+---------+----------+-------+---------------+------------+------------+-----------+-------------+\n");

    /* Breakdown by Customer Category & Seat Category */
    printf("\n--- BREAKDOWN BY CUSTOMER CATEGORY ---\n");
    for (i = 0; i < NUM_CUSTOMER_CATEGORIES; i++) {
        printf("  %-8s (%2.0f%% disc) : %3d booking(s) | %4d ticket(s) | Net Revenue: Rs. %10.2f\n",
               customerCategoryToStr((CustomerCategory)i),
               getCustomerDiscountRate((CustomerCategory)i),
               custCatBookings[i], custCatTickets[i], custCatRevenue[i]);
    }

    printf("\n--- BREAKDOWN BY SEAT CATEGORY ---\n");
    for (i = 0; i < NUM_SEAT_CATEGORIES; i++) {
        printf("  %-8s (Rs. %7.2f): %4d ticket(s) sold | Gross Value: Rs. %10.2f\n",
               seatCategoryToStr((SeatCategory)i),
               getSeatCategoryPrice((SeatCategory)i),
               seatCatSold[i], seatCatGross[i]);
    }
    printf("================================================================================\n");
}

void displayMainMenu(void) {
    printf("\nCINEMA MANAGEMENT SYSTEM\n");
    printf("========================\n\n");
    printf("1. Add Movie\n");
    printf("2. Register Customer\n");
    printf("3. Create Show\n");
    printf("4. View Available Shows\n");
    printf("5. Check Seat Availability\n");
    printf("6. Book Tickets\n");
    printf("7. Cancel Booking\n");
    printf("8. Print Ticket\n");
    printf("9. View Statistics\n");
    printf("10. Exit\n");
}

/* ============================================================================
 * 12. MAIN FUNCTION
 * ============================================================================ */

int main(void) {
    int choice;

    loadAllData();

    printf("======================================================================\n");
    printf("        CINEMA TICKET BOOKING & SEAT MANAGEMENT SYSTEM (Paper 09)     \n");
    printf("======================================================================\n");
    printf("  Restored Data -> Halls: %d | Movies: %d | Customers: %d\n",
           hallCount, movieCount, customerCount);
    printf("                   Shows: %d | Active Bookings: %d | History Events: %d\n",
           showCount, activeBookingCount, historyCount);
    printf("======================================================================\n");

    do {
        displayMainMenu();
        choice = readIntInRange("\nEnter your choice (1-10): ", 1, 10);
        if (choice == -1) {
            saveAllStateData();
            printf("\n[Info] End of input reached. All state records saved.\n");
            break;
        }

        switch (choice) {
            case 1:  addMovie();                 break;
            case 2:  registerCustomer();         break;
            case 3:  createShow();               break;
            case 4:  viewAvailableShows();       break;
            case 5:  checkSeatAvailability();    break;
            case 6:  bookTickets();              break;
            case 7:  cancelBooking();            break;
            case 8:  printTicketAndSearchMenu(); break;
            case 9:  viewStatistics();           break;
            case 10:
                saveAllStateData();
                printf("\n[Success] All cinema state files saved successfully.\n");
                printf("          Historical records preserved in %s.\n", FILE_BOOKING_HISTORY);
                printf("Thank you for using the Cinema Management System. Goodbye!\n");
                break;
            default:
                printf("[Error] Invalid choice.\n");
                break;
        }
    } while (choice != 10);

    return 0;
}
