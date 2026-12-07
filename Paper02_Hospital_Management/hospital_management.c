/*
 * ============================================================================
 * Paper 02 - Hospital Patient and Appointment Management System
 * C Programming Final Practical Examination
 * ============================================================================
 * Features:
 *   - 5 Hospital Departments with Daily Capacities & Consultation Fees:
 *       General Medicine (20/day, Rs. 1,500)
 *       Pediatrics       (15/day, Rs. 2,000)
 *       Cardiology       (10/day, Rs. 3,500)
 *       Dental           (12/day, Rs. 2,500)
 *       Orthopedics      (10/day, Rs. 3,000)
 *   - 4 Patient Categories with Priority Order & Discounts:
 *       Emergency (Priority 1,  0% discount)
 *       VIP       (Priority 2, 20% discount)
 *       Staff     (Priority 3, 30% discount)
 *       Regular   (Priority 4,  5% discount)
 *     Priority Order: Emergency > VIP > Staff > Regular
 *   - Business Rules:
 *       * One doctor cannot have two scheduled appointments at the same time
 *       * A patient cannot book two scheduled appointments at the same time
 *       * A doctor cannot exceed the daily appointment capacity
 *       * Emergency appointments receive priority (slot/capacity preemption +
 *         priority waitlist auto-promotion on cancellation/reschedule)
 *   - Full Text File Persistence:
 *       patients.txt       (state file, atomic temp-file rewrite)
 *       doctors.txt        (state file, atomic temp-file rewrite)
 *       appointments.txt   (state file, atomic temp-file rewrite; preserves history)
 *       treatments.txt     (append-only treatment history using "a" mode)
 *       hospital_bills.txt (append-only billing history using "a" mode)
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

#define MAX_PATIENTS 1000
#define MAX_DOCTORS 200
#define MAX_APPOINTMENTS 3000
#define MAX_TREATMENTS 3000
#define MAX_BILLS 3000

#define NUM_DEPARTMENTS 5
#define NUM_PATIENT_CATEGORIES 4

#define CAP_GENERAL_MEDICINE 20
#define CAP_PEDIATRICS 15
#define CAP_CARDIOLOGY 10
#define CAP_DENTAL 12
#define CAP_ORTHOPEDICS 10

#define FEE_GENERAL_MEDICINE 1500.0
#define FEE_PEDIATRICS 2000.0
#define FEE_CARDIOLOGY 3500.0
#define FEE_DENTAL 2500.0
#define FEE_ORTHOPEDICS 3000.0

#define DISCOUNT_EMERGENCY 0.0
#define DISCOUNT_VIP 20.0
#define DISCOUNT_STAFF 30.0
#define DISCOUNT_REGULAR 5.0

#define SLOT_STEP_MINUTES 30
#define CLINIC_END_MINUTES (23 * 60 + 30) /* Latest auto-shift slot: 23:30 */

#define FILE_PATIENTS "patients.txt"
#define FILE_DOCTORS "doctors.txt"
#define FILE_APPOINTMENTS "appointments.txt"
#define FILE_TREATMENTS "treatments.txt"
#define FILE_BILLS "hospital_bills.txt"

#define LINE_BUF_SIZE 1024

/* ============================================================================
 * 2. ENUMERATIONS & STRUCTURES
 * ============================================================================ */

typedef enum {
    DEPT_GENERAL_MEDICINE = 0,
    DEPT_PEDIATRICS = 1,
    DEPT_CARDIOLOGY = 2,
    DEPT_DENTAL = 3,
    DEPT_ORTHOPEDICS = 4
} Department;

typedef enum {
    PAT_EMERGENCY = 0, /* Priority 0 (Highest),  0% discount */
    PAT_VIP = 1,       /* Priority 1,           20% discount */
    PAT_STAFF = 2,     /* Priority 2,           30% discount */
    PAT_REGULAR = 3    /* Priority 3 (Lowest),   5% discount */
} PatientCategory;

typedef enum {
    APT_SCHEDULED = 0,
    APT_COMPLETED = 1,
    APT_CANCELLED = 2,
    APT_WAITLISTED = 3
} AppointmentStatus;

typedef struct {
    char patientId[20];
    char name[60];
    int age;
    char gender[12];
    char phone[25];
    PatientCategory category;
} Patient;

typedef struct {
    char doctorId[20];
    char name[60];
    Department department;
    char qualification[50];
    char phone[25];
    int dailyCapacity;
    double consultationFee;
    int available; /* 1 = Available, 0 = Unavailable */
} Doctor;

typedef struct {
    char appointmentId[20];
    char patientId[20];
    char doctorId[20];
    Department department;
    char date[12];     /* YYYY-MM-DD */
    char timeSlot[8];  /* HH:MM (24-hour) */
    int priorityRank;  /* 0=Emergency, 1=VIP, 2=Staff, 3=Regular */
    double consultationFee;
    AppointmentStatus status;
    char notes[120];
} Appointment;

typedef struct {
    char treatmentId[20];
    char appointmentId[20];
    char patientId[20];
    char doctorId[20];
    Department department;
    char completionDate[12]; /* YYYY-MM-DD */
    char diagnosis[120];
    char prescription[160];
    double treatmentCharge;
} Treatment;

typedef struct {
    char billId[20];
    char appointmentId[20];
    char treatmentId[20];
    char patientId[20];
    PatientCategory patientCategory;
    char doctorId[20];
    Department department;
    char billDate[12]; /* YYYY-MM-DD */
    double consultationFee;
    double treatmentCharge;
    double grossAmount;
    double discountRate;
    double discountAmount;
    double finalAmount;
} HospitalBill;

/* ============================================================================
 * 3. GLOBAL STATE ARRAYS
 * ============================================================================ */

static Patient patients[MAX_PATIENTS];
static int patientCount = 0;

static Doctor doctors[MAX_DOCTORS];
static int doctorCount = 0;

static Appointment appointments[MAX_APPOINTMENTS];
static int appointmentCount = 0;

static Treatment treatments[MAX_TREATMENTS];
static int treatmentCount = 0;

static HospitalBill bills[MAX_BILLS];
static int billCount = 0;

static int nextPatientSeq = 1;
static int nextDoctorSeq = 1;
static int nextAppointmentSeq = 1;
static int nextTreatmentSeq = 1;
static int nextBillSeq = 1;

/* ============================================================================
 * 4. FUNCTION DECLARATIONS
 * ============================================================================ */

/* Conversion & Configuration Helpers */
const char *departmentToStr(Department dept);
int strToDepartment(const char *str, Department *out);
int getDepartmentDailyCapacity(Department dept);
double getDepartmentConsultationFee(Department dept);

const char *patientCategoryToStr(PatientCategory cat);
int strToPatientCategory(const char *str, PatientCategory *out);
double getPatientDiscountRate(PatientCategory cat);
int getPatientPriorityRank(PatientCategory cat);

const char *appointmentStatusToStr(AppointmentStatus st);
int strToAppointmentStatus(const char *str, AppointmentStatus *out);

/* String, Date & Time Utilities */
int equalsIgnoreCase(const char *a, const char *b);
int containsIgnoreCase(const char *haystack, const char *needle);
void trimString(char *str);
int splitPipeFields(char *line, char *fields[], int maxFields);
int isLeapYear(int year);
int daysInMonth(int year, int month);
int parseDate(const char *str, int *y, int *m, int *d);
int parseTimeSlot(const char *str, int *hh, int *mm);
int timeSlotToMinutes(const char *timeSlot);
void minutesToTimeSlot(int totalMinutes, char *out, size_t size);
void getCurrentDateStr(char *buf, size_t size);

/* Safe Console Input Utilities */
int readLine(char *buf, size_t size);
int readIntInRange(const char *prompt, int minVal, int maxVal);
double readDoubleInRange(const char *prompt, double minVal, double maxVal);
void readValidatedString(const char *prompt, char *out, size_t size, int allowSpaces, int allowEmpty);
void readValidatedPhone(const char *prompt, char *out, size_t size);
void readValidDate(const char *prompt, char *dateOut, size_t size, int allowDefault, const char *defaultDate);
void readValidTimeSlot(const char *prompt, char *timeOut, size_t size);

/* Lookup & Business Rule Helpers */
int findPatientIndexById(const char *patientId);
int findDoctorIndexById(const char *doctorId);
int findAppointmentIndexById(const char *appointmentId);
int findTreatmentIndexByAppointmentId(const char *appointmentId);
int findBillIndexByAppointmentId(const char *appointmentId);

int countDoctorDailyLoad(const char *doctorId, const char *date, int ignoreAptIndex);
int findDoctorSlotConflict(const char *doctorId, const char *date, const char *timeSlot, int ignoreAptIndex);
int findPatientSlotConflict(const char *patientId, const char *date, const char *timeSlot, int ignoreAptIndex);
int findNextAvailableSlotForShift(const char *doctorId, const char *patientId,
                                  const char *date, const char *fromTimeSlot,
                                  int ignoreAptIndex, char *outSlot, size_t outSize);
int findLowestPriorityPreemptableAppointment(const char *doctorId, const char *date,
                                             int requesterPriority, int ignoreAptIndex);
void promoteWaitlistedAppointments(const char *doctorId, const char *date);

void generateNextPatientId(char *out, size_t size);
void generateNextDoctorId(char *out, size_t size);
void generateNextAppointmentId(char *out, size_t size);
void generateNextTreatmentId(char *out, size_t size);
void generateNextBillId(char *out, size_t size);

/* File Loading & Saving Functions */
void loadPatients(void);
void loadDoctors(void);
void loadAppointments(void);
void loadTreatments(void);
void loadBills(void);
void loadAllData(void);

int savePatients(void);
int saveDoctors(void);
int saveAppointments(void);
int appendTreatmentRecord(const Treatment *t);
int appendBillRecord(const HospitalBill *b);
void saveAllStateData(void);

/* Display Helpers */
void printDepartmentConfiguration(void);
void printDoctorScheduleForDate(const char *doctorId, const char *date);
void printBillReceipt(const HospitalBill *bill, const Patient *pat,
                      const Doctor *doc, const Treatment *trt);

/* Core Menu Operations */
void registerPatient(void);
void registerDoctor(void);
void viewDoctors(void);
void bookAppointment(void);
void cancelAppointment(void);
void rescheduleAppointment(void);
void completeTreatment(void);
void searchPatientMenu(void);
void displayPatientFullHistory(int patIdx);
void listAllPatients(void);
void viewStatistics(void);
void displayMainMenu(void);

/* ============================================================================
 * 5. CONVERSION & CONFIGURATION HELPERS
 * ============================================================================ */

const char *departmentToStr(Department dept) {
    switch (dept) {
        case DEPT_GENERAL_MEDICINE: return "General Medicine";
        case DEPT_PEDIATRICS:       return "Pediatrics";
        case DEPT_CARDIOLOGY:       return "Cardiology";
        case DEPT_DENTAL:           return "Dental";
        case DEPT_ORTHOPEDICS:      return "Orthopedics";
        default:                    return "Unknown";
    }
}

int strToDepartment(const char *str, Department *out) {
    if (equalsIgnoreCase(str, "General Medicine")) { *out = DEPT_GENERAL_MEDICINE; return 1; }
    if (equalsIgnoreCase(str, "Pediatrics"))       { *out = DEPT_PEDIATRICS;       return 1; }
    if (equalsIgnoreCase(str, "Cardiology"))       { *out = DEPT_CARDIOLOGY;       return 1; }
    if (equalsIgnoreCase(str, "Dental"))           { *out = DEPT_DENTAL;           return 1; }
    if (equalsIgnoreCase(str, "Orthopedics"))      { *out = DEPT_ORTHOPEDICS;      return 1; }
    return 0;
}

int getDepartmentDailyCapacity(Department dept) {
    switch (dept) {
        case DEPT_GENERAL_MEDICINE: return CAP_GENERAL_MEDICINE;
        case DEPT_PEDIATRICS:       return CAP_PEDIATRICS;
        case DEPT_CARDIOLOGY:       return CAP_CARDIOLOGY;
        case DEPT_DENTAL:           return CAP_DENTAL;
        case DEPT_ORTHOPEDICS:      return CAP_ORTHOPEDICS;
        default:                    return CAP_GENERAL_MEDICINE;
    }
}

double getDepartmentConsultationFee(Department dept) {
    switch (dept) {
        case DEPT_GENERAL_MEDICINE: return FEE_GENERAL_MEDICINE;
        case DEPT_PEDIATRICS:       return FEE_PEDIATRICS;
        case DEPT_CARDIOLOGY:       return FEE_CARDIOLOGY;
        case DEPT_DENTAL:           return FEE_DENTAL;
        case DEPT_ORTHOPEDICS:      return FEE_ORTHOPEDICS;
        default:                    return FEE_GENERAL_MEDICINE;
    }
}

const char *patientCategoryToStr(PatientCategory cat) {
    switch (cat) {
        case PAT_EMERGENCY: return "Emergency";
        case PAT_VIP:       return "VIP";
        case PAT_STAFF:     return "Staff";
        case PAT_REGULAR:   return "Regular";
        default:            return "Unknown";
    }
}

int strToPatientCategory(const char *str, PatientCategory *out) {
    if (equalsIgnoreCase(str, "Emergency")) { *out = PAT_EMERGENCY; return 1; }
    if (equalsIgnoreCase(str, "VIP"))       { *out = PAT_VIP;       return 1; }
    if (equalsIgnoreCase(str, "Staff"))     { *out = PAT_STAFF;     return 1; }
    if (equalsIgnoreCase(str, "Regular"))   { *out = PAT_REGULAR;   return 1; }
    return 0;
}

double getPatientDiscountRate(PatientCategory cat) {
    switch (cat) {
        case PAT_EMERGENCY: return DISCOUNT_EMERGENCY;
        case PAT_VIP:       return DISCOUNT_VIP;
        case PAT_STAFF:     return DISCOUNT_STAFF;
        case PAT_REGULAR:   return DISCOUNT_REGULAR;
        default:            return 0.0;
    }
}

int getPatientPriorityRank(PatientCategory cat) {
    return (int)cat; /* Emergency(0) < VIP(1) < Staff(2) < Regular(3) */
}

const char *appointmentStatusToStr(AppointmentStatus st) {
    switch (st) {
        case APT_SCHEDULED:  return "SCHEDULED";
        case APT_COMPLETED:  return "COMPLETED";
        case APT_CANCELLED:  return "CANCELLED";
        case APT_WAITLISTED: return "WAITLISTED";
        default:             return "UNKNOWN";
    }
}

int strToAppointmentStatus(const char *str, AppointmentStatus *out) {
    if (equalsIgnoreCase(str, "SCHEDULED"))  { *out = APT_SCHEDULED;  return 1; }
    if (equalsIgnoreCase(str, "COMPLETED"))  { *out = APT_COMPLETED;  return 1; }
    if (equalsIgnoreCase(str, "CANCELLED"))  { *out = APT_CANCELLED;  return 1; }
    if (equalsIgnoreCase(str, "WAITLISTED")) { *out = APT_WAITLISTED; return 1; }
    return 0;
}

/* ============================================================================
 * 6. STRING, DATE & TIME UTILITIES
 * ============================================================================ */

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
    if (*needle == '\0') return 1;
    size_t nLen = strlen(needle);
    for (const char *p = haystack; *p != '\0'; p++) {
        size_t i = 0;
        while (i < nLen && p[i] != '\0' &&
               tolower((unsigned char)p[i]) == tolower((unsigned char)needle[i])) {
            i++;
        }
        if (i == nLen) return 1;
    }
    return 0;
}

void trimString(char *str) {
    if (str == NULL) return;
    char *start = str;
    while (*start && isspace((unsigned char)*start)) {
        start++;
    }
    if (start != str) {
        memmove(str, start, strlen(start) + 1);
    }
    size_t len = strlen(str);
    while (len > 0 && isspace((unsigned char)str[len - 1])) {
        str[--len] = '\0';
    }
}

/* Splits a pipe-delimited line in place, supporting empty fields safely */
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
    int year = 0, month = 0, day = 0;
    if (sscanf(str, "%4d-%2d-%2d", &year, &month, &day) != 3) return 0;
    if (year < 2000 || year > 2100) return 0;
    if (month < 1 || month > 12) return 0;
    if (day < 1 || day > daysInMonth(year, month)) return 0;
    if (y) *y = year;
    if (m) *m = month;
    if (d) *d = day;
    return 1;
}

int parseTimeSlot(const char *str, int *hh, int *mm) {
    if (str == NULL || strlen(str) != 5 || str[2] != ':') return 0;
    if (!isdigit((unsigned char)str[0]) || !isdigit((unsigned char)str[1]) ||
        !isdigit((unsigned char)str[3]) || !isdigit((unsigned char)str[4])) {
        return 0;
    }
    int h = 0, m = 0;
    if (sscanf(str, "%2d:%2d", &h, &m) != 2) return 0;
    if (h < 0 || h > 23 || m < 0 || m > 59) return 0;
    if (hh) *hh = h;
    if (mm) *mm = m;
    return 1;
}

int timeSlotToMinutes(const char *timeSlot) {
    int h = 0, m = 0;
    if (!parseTimeSlot(timeSlot, &h, &m)) return -1;
    return h * 60 + m;
}

void minutesToTimeSlot(int totalMinutes, char *out, size_t size) {
    int h = totalMinutes / 60;
    int m = totalMinutes % 60;
    snprintf(out, size, "%02d:%02d", h, m);
}

void getCurrentDateStr(char *buf, size_t size) {
    time_t now = time(NULL);
    struct tm *lt = localtime(&now);
    if (lt != NULL) {
        snprintf(buf, size, "%04d-%02d-%02d",
                 lt->tm_year + 1900, lt->tm_mon + 1, lt->tm_mday);
    } else {
        snprintf(buf, size, "2026-01-01");
    }
}

/* ============================================================================
 * 7. SAFE CONSOLE INPUT UTILITIES
 * ============================================================================ */

int readLine(char *buf, size_t size) {
    if (fgets(buf, (int)size, stdin) == NULL) {
        return 0;
    }
    size_t len = strlen(buf);
    if (len > 0 && buf[len - 1] == '\n') {
        buf[len - 1] = '\0';
    } else {
        /* Flush remaining characters on the input line */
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

double readDoubleInRange(const char *prompt, double minVal, double maxVal) {
    char buf[128];
    while (1) {
        printf("%s", prompt);
        if (!readLine(buf, sizeof(buf))) {
            return minVal;
        }
        trimString(buf);
        if (buf[0] == '\0') {
            printf("[Error] Input cannot be empty. Enter a numeric amount.\n");
            continue;
        }
        char *endPtr = NULL;
        double val = strtod(buf, &endPtr);
        if (endPtr == buf || *endPtr != '\0') {
            printf("[Error] Invalid number. Please enter a valid amount (e.g., 1500.00).\n");
            continue;
        }
        if (val < minVal || val > maxVal) {
            printf("[Error] Value out of range (%.2f to %.2f).\n", minVal, maxVal);
            continue;
        }
        return val;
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
        if (buf[0] == '\0') {
            if (allowEmpty) {
                out[0] = '\0';
                return;
            }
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

void readValidatedPhone(const char *prompt, char *out, size_t size) {
    char buf[64];
    while (1) {
        printf("%s", prompt);
        if (!readLine(buf, sizeof(buf))) {
            out[0] = '\0';
            return;
        }
        trimString(buf);
        if (buf[0] == '\0') {
            printf("[Error] Phone number cannot be empty.\n");
            continue;
        }
        if (strlen(buf) >= size) {
            printf("[Error] Phone number is too long (max %lu chars).\n",
                   (unsigned long)(size - 1));
            continue;
        }
        int valid = 1;
        int digitCount = 0;
        for (size_t i = 0; buf[i] != '\0'; i++) {
            char c = buf[i];
            if (isdigit((unsigned char)c)) {
                digitCount++;
            } else if (c != '+' && c != '-' && c != ' ') {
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
            printf("[Error] Invalid date. Use YYYY-MM-DD format (e.g., 2026-12-10).\n");
            continue;
        }
        snprintf(dateOut, size, "%s", buf);
        return;
    }
}

void readValidTimeSlot(const char *prompt, char *timeOut, size_t size) {
    char buf[64];
    while (1) {
        printf("%s", prompt);
        if (!readLine(buf, sizeof(buf))) {
            snprintf(timeOut, size, "09:00");
            return;
        }
        trimString(buf);
        int h = 0, m = 0;
        if (!parseTimeSlot(buf, &h, &m)) {
            printf("[Error] Invalid time. Use 24-hour HH:MM format (e.g., 09:30 or 14:00).\n");
            continue;
        }
        snprintf(timeOut, size, "%02d:%02d", h, m);
        return;
    }
}

/* ============================================================================
 * 8. LOOKUP & BUSINESS RULE HELPERS
 * ============================================================================ */

int findPatientIndexById(const char *patientId) {
    for (int i = 0; i < patientCount; i++) {
        if (equalsIgnoreCase(patients[i].patientId, patientId)) {
            return i;
        }
    }
    return -1;
}

int findDoctorIndexById(const char *doctorId) {
    for (int i = 0; i < doctorCount; i++) {
        if (equalsIgnoreCase(doctors[i].doctorId, doctorId)) {
            return i;
        }
    }
    return -1;
}

int findAppointmentIndexById(const char *appointmentId) {
    for (int i = 0; i < appointmentCount; i++) {
        if (equalsIgnoreCase(appointments[i].appointmentId, appointmentId)) {
            return i;
        }
    }
    return -1;
}

int findTreatmentIndexByAppointmentId(const char *appointmentId) {
    for (int i = 0; i < treatmentCount; i++) {
        if (equalsIgnoreCase(treatments[i].appointmentId, appointmentId)) {
            return i;
        }
    }
    return -1;
}

int findBillIndexByAppointmentId(const char *appointmentId) {
    for (int i = 0; i < billCount; i++) {
        if (equalsIgnoreCase(bills[i].appointmentId, appointmentId)) {
            return i;
        }
    }
    return -1;
}

/*
 * Counts how many daily appointment slots a doctor has consumed on a date.
 * Both SCHEDULED and COMPLETED appointments consume the doctor's daily capacity;
 * CANCELLED and WAITLISTED appointments do not.
 */
int countDoctorDailyLoad(const char *doctorId, const char *date, int ignoreAptIndex) {
    int count = 0;
    for (int i = 0; i < appointmentCount; i++) {
        if (i == ignoreAptIndex) continue;
        if (!equalsIgnoreCase(appointments[i].doctorId, doctorId)) continue;
        if (strcmp(appointments[i].date, date) != 0) continue;
        if (appointments[i].status == APT_SCHEDULED ||
            appointments[i].status == APT_COMPLETED) {
            count++;
        }
    }
    return count;
}

/* Checks if the doctor already has a SCHEDULED appointment at the exact date & time */
int findDoctorSlotConflict(const char *doctorId, const char *date,
                           const char *timeSlot, int ignoreAptIndex) {
    for (int i = 0; i < appointmentCount; i++) {
        if (i == ignoreAptIndex) continue;
        if (appointments[i].status != APT_SCHEDULED) continue;
        if (equalsIgnoreCase(appointments[i].doctorId, doctorId) &&
            strcmp(appointments[i].date, date) == 0 &&
            strcmp(appointments[i].timeSlot, timeSlot) == 0) {
            return i;
        }
    }
    return -1;
}

/* Checks if the patient already has a SCHEDULED appointment at the exact date & time */
int findPatientSlotConflict(const char *patientId, const char *date,
                            const char *timeSlot, int ignoreAptIndex) {
    for (int i = 0; i < appointmentCount; i++) {
        if (i == ignoreAptIndex) continue;
        if (appointments[i].status != APT_SCHEDULED) continue;
        if (equalsIgnoreCase(appointments[i].patientId, patientId) &&
            strcmp(appointments[i].date, date) == 0 &&
            strcmp(appointments[i].timeSlot, timeSlot) == 0) {
            return i;
        }
    }
    return -1;
}

/*
 * Finds the next available 30-minute time slot on the same date for a displaced
 * lower-priority appointment (checking both doctor and patient availability).
 */
int findNextAvailableSlotForShift(const char *doctorId, const char *patientId,
                                  const char *date, const char *fromTimeSlot,
                                  int ignoreAptIndex, char *outSlot, size_t outSize) {
    int startMin = timeSlotToMinutes(fromTimeSlot);
    if (startMin < 0) return 0;

    for (int m = startMin + SLOT_STEP_MINUTES; m <= CLINIC_END_MINUTES; m += SLOT_STEP_MINUTES) {
        char candidate[8];
        minutesToTimeSlot(m, candidate, sizeof(candidate));
        if (findDoctorSlotConflict(doctorId, date, candidate, ignoreAptIndex) == -1 &&
            findPatientSlotConflict(patientId, date, candidate, ignoreAptIndex) == -1) {
            snprintf(outSlot, outSize, "%s", candidate);
            return 1;
        }
    }
    return 0;
}

/*
 * Finds the lowest-priority SCHEDULED appointment for a doctor on a given date
 * that can be preempted by a higher-priority (Emergency) booking.
 * Prefers Regular (3) > Staff (2) > VIP (1), breaking ties by latest time slot.
 * Never preempts same or higher priority (another Emergency) or COMPLETED appointments.
 */
int findLowestPriorityPreemptableAppointment(const char *doctorId, const char *date,
                                             int requesterPriority, int ignoreAptIndex) {
    int bestIdx = -1;
    int worstRank = -1;
    int latestMinutes = -1;

    for (int i = 0; i < appointmentCount; i++) {
        if (i == ignoreAptIndex) continue;
        if (appointments[i].status != APT_SCHEDULED) continue;
        if (!equalsIgnoreCase(appointments[i].doctorId, doctorId)) continue;
        if (strcmp(appointments[i].date, date) != 0) continue;

        if (appointments[i].priorityRank <= requesterPriority) {
            continue;
        }

        int mins = timeSlotToMinutes(appointments[i].timeSlot);
        if (appointments[i].priorityRank > worstRank ||
            (appointments[i].priorityRank == worstRank && mins > latestMinutes)) {
            worstRank = appointments[i].priorityRank;
            latestMinutes = mins;
            bestIdx = i;
        }
    }
    return bestIdx;
}

/*
 * Promotes WAITLISTED appointments for a doctor on a date in strict priority order:
 * Emergency (0) > VIP (1) > Staff (2) > Regular (3), FIFO within the same priority tier.
 */
void promoteWaitlistedAppointments(const char *doctorId, const char *date) {
    int docIdx = findDoctorIndexById(doctorId);
    if (docIdx < 0 || !doctors[docIdx].available) return;

    for (int prio = 0; prio < NUM_PATIENT_CATEGORIES; prio++) {
        for (int i = 0; i < appointmentCount; i++) {
            if (appointments[i].status != APT_WAITLISTED) continue;
            if (!equalsIgnoreCase(appointments[i].doctorId, doctorId)) continue;
            if (strcmp(appointments[i].date, date) != 0) continue;
            if (appointments[i].priorityRank != prio) continue;

            if (countDoctorDailyLoad(doctorId, date, i) >= doctors[docIdx].dailyCapacity) {
                return; /* Doctor is back at daily capacity */
            }

            /* Check if originally requested time slot is free for both doctor and patient */
            char assignedSlot[8];
            snprintf(assignedSlot, sizeof(assignedSlot), "%s", appointments[i].timeSlot);
            int slotFree = (findDoctorSlotConflict(doctorId, date, assignedSlot, i) == -1 &&
                            findPatientSlotConflict(appointments[i].patientId, date, assignedSlot, i) == -1);

            if (!slotFree) {
                /* Try shifting to next available 30-min slot on that day */
                if (!findNextAvailableSlotForShift(doctorId, appointments[i].patientId,
                                                   date, appointments[i].timeSlot, i,
                                                   assignedSlot, sizeof(assignedSlot))) {
                    continue;
                }
            }

            snprintf(appointments[i].timeSlot, sizeof(appointments[i].timeSlot), "%s", assignedSlot);
            appointments[i].status = APT_SCHEDULED;
            snprintf(appointments[i].notes, sizeof(appointments[i].notes),
                     "Promoted from priority waitlist");

            int patIdx = findPatientIndexById(appointments[i].patientId);
            printf("[Priority Promotion] Waitlisted appointment %s (%s - %s) promoted to %s at %s!\n",
                   appointments[i].appointmentId,
                   patIdx >= 0 ? patients[patIdx].name : appointments[i].patientId,
                   patIdx >= 0 ? patientCategoryToStr(patients[patIdx].category) : "Unknown",
                   appointments[i].date,
                   appointments[i].timeSlot);
        }
    }
}

void generateNextPatientId(char *out, size_t size) {
    do {
        snprintf(out, size, "P%03d", nextPatientSeq++);
    } while (findPatientIndexById(out) != -1);
}

void generateNextDoctorId(char *out, size_t size) {
    do {
        snprintf(out, size, "D%03d", nextDoctorSeq++);
    } while (findDoctorIndexById(out) != -1);
}

void generateNextAppointmentId(char *out, size_t size) {
    do {
        snprintf(out, size, "APT%04d", nextAppointmentSeq++);
    } while (findAppointmentIndexById(out) != -1);
}

void generateNextTreatmentId(char *out, size_t size) {
    snprintf(out, size, "TRT%04d", nextTreatmentSeq++);
}

void generateNextBillId(char *out, size_t size) {
    snprintf(out, size, "BILL%04d", nextBillSeq++);
}

/* ============================================================================
 * 9. FILE LOADING & SAVING FUNCTIONS
 * ============================================================================ */

void loadPatients(void) {
    FILE *fp = fopen(FILE_PATIENTS, "r");
    patientCount = 0;
    nextPatientSeq = 1;
    if (fp == NULL) {
        return; /* First run: file does not exist yet */
    }

    char line[LINE_BUF_SIZE];
    while (fgets(line, sizeof(line), fp) != NULL && patientCount < MAX_PATIENTS) {
        trimString(line);
        if (line[0] == '\0' || line[0] == '#') continue;

        char *fields[8];
        if (splitPipeFields(line, fields, 8) >= 6) {
            Patient p;
            memset(&p, 0, sizeof(p));
            snprintf(p.patientId, sizeof(p.patientId), "%s", fields[0]);
            snprintf(p.name, sizeof(p.name), "%s", fields[1]);
            p.age = atoi(fields[2]);
            snprintf(p.gender, sizeof(p.gender), "%s", fields[3]);
            snprintf(p.phone, sizeof(p.phone), "%s", fields[4]);

            if (strToPatientCategory(fields[5], &p.category) &&
                findPatientIndexById(p.patientId) == -1) {
                patients[patientCount++] = p;

                int seq = 0;
                if (sscanf(p.patientId, "P%d", &seq) == 1 ||
                    sscanf(p.patientId, "p%d", &seq) == 1) {
                    if (seq >= nextPatientSeq) {
                        nextPatientSeq = seq + 1;
                    }
                }
            }
        }
    }
    fclose(fp);
}

void loadDoctors(void) {
    FILE *fp = fopen(FILE_DOCTORS, "r");
    doctorCount = 0;
    nextDoctorSeq = 1;
    if (fp == NULL) {
        return;
    }

    char line[LINE_BUF_SIZE];
    while (fgets(line, sizeof(line), fp) != NULL && doctorCount < MAX_DOCTORS) {
        trimString(line);
        if (line[0] == '\0' || line[0] == '#') continue;

        char *fields[10];
        if (splitPipeFields(line, fields, 10) >= 8) {
            Doctor d;
            memset(&d, 0, sizeof(d));
            snprintf(d.doctorId, sizeof(d.doctorId), "%s", fields[0]);
            snprintf(d.name, sizeof(d.name), "%s", fields[1]);
            if (!strToDepartment(fields[2], &d.department)) continue;
            snprintf(d.qualification, sizeof(d.qualification), "%s", fields[3]);
            snprintf(d.phone, sizeof(d.phone), "%s", fields[4]);
            d.dailyCapacity = atoi(fields[5]);
            if (d.dailyCapacity <= 0) {
                d.dailyCapacity = getDepartmentDailyCapacity(d.department);
            }
            d.consultationFee = strtod(fields[6], NULL);
            if (d.consultationFee <= 0.0) {
                d.consultationFee = getDepartmentConsultationFee(d.department);
            }
            d.available = (atoi(fields[7]) != 0 || equalsIgnoreCase(fields[7], "Available")) ? 1 : 0;

            if (findDoctorIndexById(d.doctorId) == -1) {
                doctors[doctorCount++] = d;

                int seq = 0;
                if (sscanf(d.doctorId, "D%d", &seq) == 1 ||
                    sscanf(d.doctorId, "d%d", &seq) == 1) {
                    if (seq >= nextDoctorSeq) {
                        nextDoctorSeq = seq + 1;
                    }
                }
            }
        }
    }
    fclose(fp);
}

void loadAppointments(void) {
    FILE *fp = fopen(FILE_APPOINTMENTS, "r");
    appointmentCount = 0;
    nextAppointmentSeq = 1;
    if (fp == NULL) {
        return;
    }

    char line[LINE_BUF_SIZE];
    while (fgets(line, sizeof(line), fp) != NULL && appointmentCount < MAX_APPOINTMENTS) {
        trimString(line);
        if (line[0] == '\0' || line[0] == '#') continue;

        char *fields[12];
        int nFields = splitPipeFields(line, fields, 12);
        if (nFields >= 9) {
            Appointment a;
            memset(&a, 0, sizeof(a));
            snprintf(a.appointmentId, sizeof(a.appointmentId), "%s", fields[0]);
            snprintf(a.patientId, sizeof(a.patientId), "%s", fields[1]);
            snprintf(a.doctorId, sizeof(a.doctorId), "%s", fields[2]);
            if (!strToDepartment(fields[3], &a.department)) continue;
            snprintf(a.date, sizeof(a.date), "%s", fields[4]);
            snprintf(a.timeSlot, sizeof(a.timeSlot), "%s", fields[5]);
            a.priorityRank = atoi(fields[6]);
            a.consultationFee = strtod(fields[7], NULL);
            if (!strToAppointmentStatus(fields[8], &a.status)) continue;
            if (nFields >= 10) {
                snprintf(a.notes, sizeof(a.notes), "%s", fields[9]);
            } else {
                a.notes[0] = '\0';
            }

            if (findAppointmentIndexById(a.appointmentId) == -1) {
                appointments[appointmentCount++] = a;

                int seq = 0;
                if (sscanf(a.appointmentId, "APT%d", &seq) == 1 && seq >= nextAppointmentSeq) {
                    nextAppointmentSeq = seq + 1;
                }
            }
        }
    }
    fclose(fp);
}

void loadTreatments(void) {
    FILE *fp = fopen(FILE_TREATMENTS, "r");
    treatmentCount = 0;
    nextTreatmentSeq = 1;
    if (fp == NULL) {
        return;
    }

    char line[LINE_BUF_SIZE];
    while (fgets(line, sizeof(line), fp) != NULL && treatmentCount < MAX_TREATMENTS) {
        trimString(line);
        if (line[0] == '\0' || line[0] == '#') continue;

        char *fields[12];
        if (splitPipeFields(line, fields, 12) >= 9) {
            Treatment t;
            memset(&t, 0, sizeof(t));
            snprintf(t.treatmentId, sizeof(t.treatmentId), "%s", fields[0]);
            snprintf(t.appointmentId, sizeof(t.appointmentId), "%s", fields[1]);
            snprintf(t.patientId, sizeof(t.patientId), "%s", fields[2]);
            snprintf(t.doctorId, sizeof(t.doctorId), "%s", fields[3]);
            if (!strToDepartment(fields[4], &t.department)) continue;
            snprintf(t.completionDate, sizeof(t.completionDate), "%s", fields[5]);
            snprintf(t.diagnosis, sizeof(t.diagnosis), "%s", fields[6]);
            snprintf(t.prescription, sizeof(t.prescription), "%s", fields[7]);
            t.treatmentCharge = strtod(fields[8], NULL);

            treatments[treatmentCount++] = t;

            int seq = 0;
            if (sscanf(t.treatmentId, "TRT%d", &seq) == 1 && seq >= nextTreatmentSeq) {
                nextTreatmentSeq = seq + 1;
            }
        }
    }
    fclose(fp);
}

void loadBills(void) {
    FILE *fp = fopen(FILE_BILLS, "r");
    billCount = 0;
    nextBillSeq = 1;
    if (fp == NULL) {
        return;
    }

    char line[LINE_BUF_SIZE];
    while (fgets(line, sizeof(line), fp) != NULL && billCount < MAX_BILLS) {
        trimString(line);
        if (line[0] == '\0' || line[0] == '#') continue;

        char *fields[16];
        if (splitPipeFields(line, fields, 16) >= 14) {
            HospitalBill b;
            memset(&b, 0, sizeof(b));
            snprintf(b.billId, sizeof(b.billId), "%s", fields[0]);
            snprintf(b.appointmentId, sizeof(b.appointmentId), "%s", fields[1]);
            snprintf(b.treatmentId, sizeof(b.treatmentId), "%s", fields[2]);
            snprintf(b.patientId, sizeof(b.patientId), "%s", fields[3]);
            if (!strToPatientCategory(fields[4], &b.patientCategory)) continue;
            snprintf(b.doctorId, sizeof(b.doctorId), "%s", fields[5]);
            if (!strToDepartment(fields[6], &b.department)) continue;
            snprintf(b.billDate, sizeof(b.billDate), "%s", fields[7]);
            b.consultationFee = strtod(fields[8], NULL);
            b.treatmentCharge = strtod(fields[9], NULL);
            b.grossAmount = strtod(fields[10], NULL);
            b.discountRate = strtod(fields[11], NULL);
            b.discountAmount = strtod(fields[12], NULL);
            b.finalAmount = strtod(fields[13], NULL);

            bills[billCount++] = b;

            int seq = 0;
            if (sscanf(b.billId, "BILL%d", &seq) == 1 && seq >= nextBillSeq) {
                nextBillSeq = seq + 1;
            }
        }
    }
    fclose(fp);
}

void loadAllData(void) {
    loadPatients();
    loadDoctors();
    loadAppointments();
    loadTreatments();
    loadBills();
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

int savePatients(void) {
    const char *tmpFile = "patients.tmp";
    FILE *fp = fopen(tmpFile, "w");
    if (fp == NULL) {
        printf("[Error] Unable to open %s for writing.\n", tmpFile);
        return 0;
    }

    fprintf(fp, "# PatientID|Name|Age|Gender|Phone|Category\n");
    for (int i = 0; i < patientCount; i++) {
        fprintf(fp, "%s|%s|%d|%s|%s|%s\n",
                patients[i].patientId,
                patients[i].name,
                patients[i].age,
                patients[i].gender,
                patients[i].phone,
                patientCategoryToStr(patients[i].category));
    }

    int err = ferror(fp);
    fclose(fp);
    if (err) {
        remove(tmpFile);
        printf("[Error] Write error while saving patients.\n");
        return 0;
    }
    return replaceFileAtomically(tmpFile, FILE_PATIENTS);
}

int saveDoctors(void) {
    const char *tmpFile = "doctors.tmp";
    FILE *fp = fopen(tmpFile, "w");
    if (fp == NULL) {
        printf("[Error] Unable to open %s for writing.\n", tmpFile);
        return 0;
    }

    fprintf(fp, "# DoctorID|Name|Department|Qualification|Phone|DailyCapacity|ConsultationFee|Available\n");
    for (int i = 0; i < doctorCount; i++) {
        fprintf(fp, "%s|%s|%s|%s|%s|%d|%.2f|%d\n",
                doctors[i].doctorId,
                doctors[i].name,
                departmentToStr(doctors[i].department),
                doctors[i].qualification,
                doctors[i].phone,
                doctors[i].dailyCapacity,
                doctors[i].consultationFee,
                doctors[i].available);
    }

    int err = ferror(fp);
    fclose(fp);
    if (err) {
        remove(tmpFile);
        printf("[Error] Write error while saving doctors.\n");
        return 0;
    }
    return replaceFileAtomically(tmpFile, FILE_DOCTORS);
}

int saveAppointments(void) {
    const char *tmpFile = "appointments.tmp";
    FILE *fp = fopen(tmpFile, "w");
    if (fp == NULL) {
        printf("[Error] Unable to open %s for writing.\n", tmpFile);
        return 0;
    }

    fprintf(fp, "# AppointmentID|PatientID|DoctorID|Department|Date|Time|Priority|ConsultationFee|Status|Notes\n");
    for (int i = 0; i < appointmentCount; i++) {
        fprintf(fp, "%s|%s|%s|%s|%s|%s|%d|%.2f|%s|%s\n",
                appointments[i].appointmentId,
                appointments[i].patientId,
                appointments[i].doctorId,
                departmentToStr(appointments[i].department),
                appointments[i].date,
                appointments[i].timeSlot,
                appointments[i].priorityRank,
                appointments[i].consultationFee,
                appointmentStatusToStr(appointments[i].status),
                appointments[i].notes);
    }

    int err = ferror(fp);
    fclose(fp);
    if (err) {
        remove(tmpFile);
        printf("[Error] Write error while saving appointments.\n");
        return 0;
    }
    return replaceFileAtomically(tmpFile, FILE_APPOINTMENTS);
}

/* Append-only persistence for historical treatment records */
int appendTreatmentRecord(const Treatment *t) {
    int needHeader = 0;
    FILE *checkFp = fopen(FILE_TREATMENTS, "r");
    if (checkFp == NULL) {
        needHeader = 1;
    } else {
        fseek(checkFp, 0, SEEK_END);
        if (ftell(checkFp) == 0) {
            needHeader = 1;
        }
        fclose(checkFp);
    }

    FILE *fp = fopen(FILE_TREATMENTS, "a");
    if (fp == NULL) {
        printf("[Error] Unable to open %s for appending.\n", FILE_TREATMENTS);
        return 0;
    }

    if (needHeader) {
        fprintf(fp, "# TreatmentID|AppointmentID|PatientID|DoctorID|Department|CompletionDate|Diagnosis|Prescription|TreatmentCharge\n");
    }

    fprintf(fp, "%s|%s|%s|%s|%s|%s|%s|%s|%.2f\n",
            t->treatmentId,
            t->appointmentId,
            t->patientId,
            t->doctorId,
            departmentToStr(t->department),
            t->completionDate,
            t->diagnosis,
            t->prescription,
            t->treatmentCharge);

    int err = ferror(fp);
    fclose(fp);
    if (err) {
        printf("[Error] Write error while appending treatment record.\n");
        return 0;
    }
    return 1;
}

/* Append-only persistence for historical billing records */
int appendBillRecord(const HospitalBill *b) {
    int needHeader = 0;
    FILE *checkFp = fopen(FILE_BILLS, "r");
    if (checkFp == NULL) {
        needHeader = 1;
    } else {
        fseek(checkFp, 0, SEEK_END);
        if (ftell(checkFp) == 0) {
            needHeader = 1;
        }
        fclose(checkFp);
    }

    FILE *fp = fopen(FILE_BILLS, "a");
    if (fp == NULL) {
        printf("[Error] Unable to open %s for appending.\n", FILE_BILLS);
        return 0;
    }

    if (needHeader) {
        fprintf(fp, "# BillID|AppointmentID|TreatmentID|PatientID|PatientCategory|DoctorID|Department|BillDate|ConsultationFee|TreatmentCharge|GrossAmount|DiscountRate|DiscountAmount|FinalAmount\n");
    }

    fprintf(fp, "%s|%s|%s|%s|%s|%s|%s|%s|%.2f|%.2f|%.2f|%.2f|%.2f|%.2f\n",
            b->billId,
            b->appointmentId,
            b->treatmentId,
            b->patientId,
            patientCategoryToStr(b->patientCategory),
            b->doctorId,
            departmentToStr(b->department),
            b->billDate,
            b->consultationFee,
            b->treatmentCharge,
            b->grossAmount,
            b->discountRate,
            b->discountAmount,
            b->finalAmount);

    int err = ferror(fp);
    fclose(fp);
    if (err) {
        printf("[Error] Write error while appending bill record.\n");
        return 0;
    }
    return 1;
}

void saveAllStateData(void) {
    savePatients();
    saveDoctors();
    saveAppointments();
}

/* ============================================================================
 * 10. DISPLAY HELPERS
 * ============================================================================ */

void printDepartmentConfiguration(void) {
    printf("\nHospital Departments Configuration:\n");
    printf("------------------------------------------------------------------\n");
    printf("%-4s | %-18s | %-15s | %-18s\n",
           "No.", "Department", "Daily Capacity", "Consultation Fee");
    printf("------------------------------------------------------------------\n");
    for (int d = 0; d < NUM_DEPARTMENTS; d++) {
        Department dept = (Department)d;
        printf("%-4d | %-18s | %15d | Rs. %14.2f\n",
               d + 1,
               departmentToStr(dept),
               getDepartmentDailyCapacity(dept),
               getDepartmentConsultationFee(dept));
    }
    printf("------------------------------------------------------------------\n");
}

void printDoctorScheduleForDate(const char *doctorId, const char *date) {
    int docIdx = findDoctorIndexById(doctorId);
    if (docIdx < 0) return;

    int indices[MAX_APPOINTMENTS];
    int count = 0;
    for (int i = 0; i < appointmentCount; i++) {
        if (!equalsIgnoreCase(appointments[i].doctorId, doctorId)) continue;
        if (strcmp(appointments[i].date, date) != 0) continue;
        if (appointments[i].status == APT_CANCELLED) continue;
        indices[count++] = i;
    }

    /* Sort by priority rank ascending (Emergency > VIP > Staff > Regular), then time ascending */
    for (int i = 0; i < count - 1; i++) {
        for (int j = i + 1; j < count; j++) {
            Appointment *a = &appointments[indices[i]];
            Appointment *b = &appointments[indices[j]];
            int swap = 0;
            if (a->priorityRank > b->priorityRank) {
                swap = 1;
            } else if (a->priorityRank == b->priorityRank &&
                       strcmp(a->timeSlot, b->timeSlot) > 0) {
                swap = 1;
            }
            if (swap) {
                int tmp = indices[i];
                indices[i] = indices[j];
                indices[j] = tmp;
            }
        }
    }

    int used = countDoctorDailyLoad(doctorId, date, -1);
    printf("\nSchedule for Dr. %s (%s) on %s [Load: %d/%d]:\n",
           doctors[docIdx].name, departmentToStr(doctors[docIdx].department),
           date, used, doctors[docIdx].dailyCapacity);

    if (count == 0) {
        printf("  No active appointments scheduled for this date.\n");
        return;
    }

    printf("-------------------------------------------------------------------------------------\n");
    printf("%-8s | %-6s | %-8s | %-20s | %-10s | %-11s\n",
           "Apt ID", "Time", "Pat ID", "Patient Name", "Category", "Status");
    printf("-------------------------------------------------------------------------------------\n");
    for (int k = 0; k < count; k++) {
        Appointment *a = &appointments[indices[k]];
        int patIdx = findPatientIndexById(a->patientId);
        printf("%-8s | %-6s | %-8s | %-20.20s | %-10s | %-11s\n",
               a->appointmentId,
               a->timeSlot,
               a->patientId,
               patIdx >= 0 ? patients[patIdx].name : "Unknown",
               patIdx >= 0 ? patientCategoryToStr(patients[patIdx].category) : "Unknown",
               appointmentStatusToStr(a->status));
    }
    printf("-------------------------------------------------------------------------------------\n");
}

void printBillReceipt(const HospitalBill *bill, const Patient *pat,
                      const Doctor *doc, const Treatment *trt) {
    printf("\n====================================================================\n");
    printf("                         HOSPITAL BILL RECEIPT                      \n");
    printf("====================================================================\n");
    printf("  Bill ID           : %s\n", bill->billId);
    printf("  Bill Date         : %s\n", bill->billDate);
    printf("  Appointment ID    : %s\n", bill->appointmentId);
    printf("  Treatment ID      : %s\n", bill->treatmentId);
    printf("--------------------------------------------------------------------\n");
    printf("  Patient           : %s (%s)\n",
           pat ? pat->name : bill->patientId, bill->patientId);
    printf("  Patient Category  : %s (Discount: %.0f%%)\n",
           patientCategoryToStr(bill->patientCategory), bill->discountRate);
    printf("  Attending Doctor  : Dr. %s (%s)\n",
           doc ? doc->name : bill->doctorId, bill->doctorId);
    printf("  Department        : %s\n", departmentToStr(bill->department));
    if (trt != NULL) {
        printf("  Diagnosis         : %s\n", trt->diagnosis);
        printf("  Prescription      : %s\n", trt->prescription);
    }
    printf("--------------------------------------------------------------------\n");
    printf("  Consultation Fee  : Rs. %12.2f\n", bill->consultationFee);
    printf("  Treatment Charge  : Rs. %12.2f\n", bill->treatmentCharge);
    printf("  Gross Total       : Rs. %12.2f\n", bill->grossAmount);
    printf("  Discount (%.0f%%)    : Rs. -%11.2f\n", bill->discountRate, bill->discountAmount);
    printf("--------------------------------------------------------------------\n");
    printf("  FINAL PAYABLE     : Rs. %12.2f\n", bill->finalAmount);
    printf("====================================================================\n");
}

/* ============================================================================
 * 11. CORE MENU OPERATIONS
 * ============================================================================ */

/* Operation 1: Register Patient */
void registerPatient(void) {
    printf("\n--- 1. REGISTER PATIENT ---\n");
    if (patientCount >= MAX_PATIENTS) {
        printf("[Error] Maximum patient capacity (%d) reached.\n", MAX_PATIENTS);
        return;
    }

    Patient p;
    memset(&p, 0, sizeof(p));

    char suggestedId[20];
    snprintf(suggestedId, sizeof(suggestedId), "P%03d", nextPatientSeq);
    while (findPatientIndexById(suggestedId) != -1) {
        nextPatientSeq++;
        snprintf(suggestedId, sizeof(suggestedId), "P%03d", nextPatientSeq);
    }

    while (1) {
        char prompt[80];
        snprintf(prompt, sizeof(prompt),
                 "Enter Patient ID (press Enter for %s): ", suggestedId);
        readValidatedString(prompt, p.patientId, sizeof(p.patientId), 0, 1);
        if (p.patientId[0] == '\0') {
            generateNextPatientId(p.patientId, sizeof(p.patientId));
            break;
        }
        if (findPatientIndexById(p.patientId) != -1) {
            printf("[Error] Patient ID '%s' already exists. Enter a unique ID.\n", p.patientId);
            continue;
        }
        int seq = 0;
        if ((sscanf(p.patientId, "P%d", &seq) == 1 || sscanf(p.patientId, "p%d", &seq) == 1) &&
            seq >= nextPatientSeq) {
            nextPatientSeq = seq + 1;
        }
        break;
    }

    readValidatedString("Enter Patient Full Name: ", p.name, sizeof(p.name), 1, 0);
    p.age = readIntInRange("Enter Age (0-130): ", 0, 130);

    printf("Select Gender:\n");
    printf("  1. Male\n");
    printf("  2. Female\n");
    printf("  3. Other\n");
    int genderChoice = readIntInRange("Choice (1-3): ", 1, 3);
    if (genderChoice == 1)      snprintf(p.gender, sizeof(p.gender), "Male");
    else if (genderChoice == 2) snprintf(p.gender, sizeof(p.gender), "Female");
    else                        snprintf(p.gender, sizeof(p.gender), "Other");

    readValidatedPhone("Enter Contact Phone: ", p.phone, sizeof(p.phone));

    printf("Select Patient Category (Priority: Emergency > VIP > Staff > Regular):\n");
    printf("  1. Emergency (Highest Priority |  0%% discount)\n");
    printf("  2. VIP       (Priority 2       | 20%% discount)\n");
    printf("  3. Staff     (Priority 3       | 30%% discount)\n");
    printf("  4. Regular   (Priority 4       |  5%% discount)\n");
    int catChoice = readIntInRange("Choice (1-4): ", 1, 4);
    p.category = (PatientCategory)(catChoice - 1);

    patients[patientCount++] = p;
    savePatients();

    printf("\n[Success] Patient registered successfully!\n");
    printf("  Patient ID : %s\n", p.patientId);
    printf("  Name       : %s (%d yrs, %s)\n", p.name, p.age, p.gender);
    printf("  Phone      : %s\n", p.phone);
    printf("  Category   : %s (Discount: %.0f%%)\n",
           patientCategoryToStr(p.category), getPatientDiscountRate(p.category));
}

/* Operation 2: Register Doctor */
void registerDoctor(void) {
    printf("\n--- 2. REGISTER DOCTOR ---\n");
    if (doctorCount >= MAX_DOCTORS) {
        printf("[Error] Maximum doctor capacity (%d) reached.\n", MAX_DOCTORS);
        return;
    }

    Doctor d;
    memset(&d, 0, sizeof(d));

    char suggestedId[20];
    snprintf(suggestedId, sizeof(suggestedId), "D%03d", nextDoctorSeq);
    while (findDoctorIndexById(suggestedId) != -1) {
        nextDoctorSeq++;
        snprintf(suggestedId, sizeof(suggestedId), "D%03d", nextDoctorSeq);
    }

    while (1) {
        char prompt[80];
        snprintf(prompt, sizeof(prompt),
                 "Enter Doctor ID (press Enter for %s): ", suggestedId);
        readValidatedString(prompt, d.doctorId, sizeof(d.doctorId), 0, 1);
        if (d.doctorId[0] == '\0') {
            generateNextDoctorId(d.doctorId, sizeof(d.doctorId));
            break;
        }
        if (findDoctorIndexById(d.doctorId) != -1) {
            printf("[Error] Doctor ID '%s' already exists. Enter a unique ID.\n", d.doctorId);
            continue;
        }
        int seq = 0;
        if ((sscanf(d.doctorId, "D%d", &seq) == 1 || sscanf(d.doctorId, "d%d", &seq) == 1) &&
            seq >= nextDoctorSeq) {
            nextDoctorSeq = seq + 1;
        }
        break;
    }

    readValidatedString("Enter Doctor Name (without 'Dr.' prefix): ", d.name, sizeof(d.name), 1, 0);

    printDepartmentConfiguration();
    int deptChoice = readIntInRange("Select Department (1-5): ", 1, NUM_DEPARTMENTS);
    d.department = (Department)(deptChoice - 1);
    d.dailyCapacity = getDepartmentDailyCapacity(d.department);
    d.consultationFee = getDepartmentConsultationFee(d.department);

    readValidatedString("Enter Qualification / Specialization (e.g., MBBS, MD): ",
                        d.qualification, sizeof(d.qualification), 1, 0);
    readValidatedPhone("Enter Contact Phone: ", d.phone, sizeof(d.phone));
    d.available = 1;

    doctors[doctorCount++] = d;
    saveDoctors();

    printf("\n[Success] Doctor registered successfully!\n");
    printf("  Doctor ID        : %s\n", d.doctorId);
    printf("  Name             : Dr. %s (%s)\n", d.name, d.qualification);
    printf("  Department       : %s\n", departmentToStr(d.department));
    printf("  Daily Capacity   : %d appointments/day\n", d.dailyCapacity);
    printf("  Consultation Fee : Rs. %.2f\n", d.consultationFee);
    printf("  Status           : Available\n");
}

/* Operation 3: View Available Doctors */
void viewDoctors(void) {
    printf("\n--- 3. VIEW AVAILABLE DOCTORS ---\n");
    printDepartmentConfiguration();

    if (doctorCount == 0) {
        printf("\n[Info] No doctors registered yet. Use Option 2 to register doctors.\n");
        return;
    }

    char today[12], targetDate[12];
    getCurrentDateStr(today, sizeof(today));
    char datePrompt[128];
    snprintf(datePrompt, sizeof(datePrompt),
             "Enter date to check daily slot availability (YYYY-MM-DD, Enter for %s): ", today);
    readValidDate(datePrompt, targetDate, sizeof(targetDate), 1, today);

    printf("\nFilter by Department:\n");
    printf("  0. All Departments\n");
    for (int d = 0; d < NUM_DEPARTMENTS; d++) {
        printf("  %d. %s\n", d + 1, departmentToStr((Department)d));
    }
    int filterChoice = readIntInRange("Choice (0-5): ", 0, NUM_DEPARTMENTS);

    printf("\nAvailable Doctors on %s:\n", targetDate);
    printf("--------------------------------------------------------------------------------------------------------\n");
    printf("%-7s | %-20s | %-16s | %-15s | %-10s | %-11s | %-10s\n",
           "Doc ID", "Doctor Name", "Department", "Qualification", "Fee (Rs.)", "Slots Used", "Status");
    printf("--------------------------------------------------------------------------------------------------------\n");

    int shown = 0;
    for (int i = 0; i < doctorCount; i++) {
        Doctor *doc = &doctors[i];
        if (filterChoice != 0 && (int)doc->department != (filterChoice - 1)) {
            continue;
        }
        int used = countDoctorDailyLoad(doc->doctorId, targetDate, -1);
        int remaining = doc->dailyCapacity - used;
        const char *statusStr = !doc->available ? "Unavailable" :
                                (remaining > 0 ? "Available" : "Full");
        printf("%-7s | Dr. %-16.16s | %-16s | %-15.15s | %10.2f | %4d / %-4d | %-10s\n",
               doc->doctorId,
               doc->name,
               departmentToStr(doc->department),
               doc->qualification,
               doc->consultationFee,
               used, doc->dailyCapacity,
               statusStr);
        shown++;
    }
    printf("--------------------------------------------------------------------------------------------------------\n");

    if (shown == 0) {
        printf("[Info] No doctors found for the selected department.\n");
    }
}

/* Operation 4: Book Appointment */
void bookAppointment(void) {
    printf("\n--- 4. BOOK APPOINTMENT ---\n");
    if (patientCount == 0) {
        printf("[Error] No patients registered. Please register a patient first (Option 1).\n");
        return;
    }
    if (doctorCount == 0) {
        printf("[Error] No doctors registered. Please register a doctor first (Option 2).\n");
        return;
    }
    if (appointmentCount >= MAX_APPOINTMENTS) {
        printf("[Error] Maximum appointment storage capacity (%d) reached.\n", MAX_APPOINTMENTS);
        return;
    }

    char patientId[20];
    readValidatedString("Enter Patient ID: ", patientId, sizeof(patientId), 0, 0);
    int patIdx = findPatientIndexById(patientId);
    if (patIdx < 0) {
        printf("[Error] Patient ID '%s' not found.\n", patientId);
        return;
    }
    Patient *pat = &patients[patIdx];
    printf("  Patient  : %s | Category: %s | Priority: %d | Discount: %.0f%%\n",
           pat->name, patientCategoryToStr(pat->category),
           getPatientPriorityRank(pat->category) + 1,
           getPatientDiscountRate(pat->category));

    char today[12], date[12], timeSlot[8];
    getCurrentDateStr(today, sizeof(today));
    char datePrompt[128];
    snprintf(datePrompt, sizeof(datePrompt),
             "Enter Appointment Date (YYYY-MM-DD, Enter for %s): ", today);
    readValidDate(datePrompt, date, sizeof(date), 1, today);

    /* Display available doctors with daily slot usage for the chosen date */
    printf("\nRegistered Doctors for %s:\n", date);
    printf("----------------------------------------------------------------------------------------\n");
    printf("%-7s | %-20s | %-16s | %-10s | %-11s | %-10s\n",
           "Doc ID", "Doctor Name", "Department", "Fee (Rs.)", "Daily Load", "Status");
    printf("----------------------------------------------------------------------------------------\n");
    for (int i = 0; i < doctorCount; i++) {
        int used = countDoctorDailyLoad(doctors[i].doctorId, date, -1);
        printf("%-7s | Dr. %-16.16s | %-16s | %10.2f | %4d / %-4d | %-10s\n",
               doctors[i].doctorId, doctors[i].name,
               departmentToStr(doctors[i].department),
               doctors[i].consultationFee,
               used, doctors[i].dailyCapacity,
               !doctors[i].available ? "Unavailable" :
               (used < doctors[i].dailyCapacity ? "Available" : "Full"));
    }
    printf("----------------------------------------------------------------------------------------\n");

    char doctorId[20];
    readValidatedString("Enter Doctor ID: ", doctorId, sizeof(doctorId), 0, 0);
    int docIdx = findDoctorIndexById(doctorId);
    if (docIdx < 0) {
        printf("[Error] Doctor ID '%s' not found.\n", doctorId);
        return;
    }
    Doctor *doc = &doctors[docIdx];
    if (!doc->available) {
        printf("[Error] Dr. %s (%s) is currently unavailable.\n", doc->name, doc->doctorId);
        return;
    }

    printDoctorScheduleForDate(doc->doctorId, date);
    readValidTimeSlot("Enter Appointment Time (24h HH:MM, e.g., 09:30): ", timeSlot, sizeof(timeSlot));

    /* Business Rule 1: A patient cannot book two active appointments at the same time */
    int patConflictIdx = findPatientSlotConflict(pat->patientId, date, timeSlot, -1);
    if (patConflictIdx != -1) {
        Appointment *ca = &appointments[patConflictIdx];
        printf("[Error] Patient Conflict! %s (%s) already has appointment %s with Doctor %s on %s at %s.\n",
               pat->name, pat->patientId, ca->appointmentId, ca->doctorId, ca->date, ca->timeSlot);
        return;
    }

    int requesterPrio = getPatientPriorityRank(pat->category);
    int isEmergency = (pat->category == PAT_EMERGENCY);
    int docConflictIdx = findDoctorSlotConflict(doc->doctorId, date, timeSlot, -1);
    int dailyUsed = countDoctorDailyLoad(doc->doctorId, date, -1);
    int atCapacity = (dailyUsed >= doc->dailyCapacity);

    AppointmentStatus finalStatus = APT_SCHEDULED;
    char notes[120] = "Confirmed";

    /* Business Rule 2 & 3 & 4: Doctor time conflict, daily capacity & Emergency priority */
    if (docConflictIdx != -1) {
        Appointment *existing = &appointments[docConflictIdx];
        if (!isEmergency) {
            printf("[Error] Doctor Conflict! Dr. %s already has appointment %s at %s on %s.\n",
                   doc->name, existing->appointmentId, timeSlot, date);
            printf("        Please choose a different time slot or another doctor.\n");
            return;
        }

        /* Emergency patient colliding with an existing appointment at the exact time */
        if (existing->priorityRank <= requesterPrio) {
            printf("[Error] Time slot %s on %s is already held by another Emergency appointment (%s).\n",
                   timeSlot, date, existing->appointmentId);
            printf("        Please select an adjacent time slot for Dr. %s or another doctor.\n",
                   doc->name);
            return;
        }

        int existingPatIdx = findPatientIndexById(existing->patientId);
        if (!atCapacity) {
            /* Doctor still has spare daily capacity: shift lower-priority appointment to next free slot */
            char newSlot[8];
            if (findNextAvailableSlotForShift(doc->doctorId, existing->patientId,
                                              date, timeSlot, docConflictIdx,
                                              newSlot, sizeof(newSlot))) {
                snprintf(existing->timeSlot, sizeof(existing->timeSlot), "%s", newSlot);
                snprintf(existing->notes, sizeof(existing->notes),
                         "Shifted to %s due to Emergency priority", newSlot);
                printf("[Emergency Priority] Displaced appointment %s (%s - %s) shifted to %s.\n",
                       existing->appointmentId,
                       existingPatIdx >= 0 ? patients[existingPatIdx].name : existing->patientId,
                       existingPatIdx >= 0 ? patientCategoryToStr(patients[existingPatIdx].category) : "Unknown",
                       newSlot);
            } else {
                existing->status = APT_WAITLISTED;
                snprintf(existing->notes, sizeof(existing->notes),
                         "Waitlisted due to Emergency priority override");
                printf("[Emergency Priority] No same-day shift slot free; appointment %s moved to WAITLISTED.\n",
                       existing->appointmentId);
            }
        } else {
            /* Doctor is at daily capacity: move displaced appointment to WAITLISTED to preserve capacity limit */
            existing->status = APT_WAITLISTED;
            snprintf(existing->notes, sizeof(existing->notes),
                     "Waitlisted due to Emergency priority (capacity full)");
            printf("[Emergency Priority] Doctor at daily capacity (%d/%d). Displaced %s (%s) moved to WAITLISTED.\n",
                   dailyUsed, doc->dailyCapacity, existing->appointmentId,
                   existingPatIdx >= 0 ? patients[existingPatIdx].name : existing->patientId);
        }
        snprintf(notes, sizeof(notes), "Emergency Priority Allocation");
    } else if (atCapacity) {
        /* Requested time slot is free, but doctor has reached daily appointment capacity */
        if (isEmergency) {
            int preemptIdx = findLowestPriorityPreemptableAppointment(
                doc->doctorId, date, requesterPrio, -1);
            if (preemptIdx != -1) {
                Appointment *victim = &appointments[preemptIdx];
                int victimPatIdx = findPatientIndexById(victim->patientId);
                victim->status = APT_WAITLISTED;
                snprintf(victim->notes, sizeof(victim->notes),
                         "Waitlisted due to Emergency priority (capacity full)");
                printf("[Emergency Priority] Dr. %s reached daily capacity (%d/%d).\n",
                       doc->name, dailyUsed, doc->dailyCapacity);
                printf("                     Lowest-priority appointment %s (%s - %s at %s) moved to WAITLISTED.\n",
                       victim->appointmentId,
                       victimPatIdx >= 0 ? patients[victimPatIdx].name : victim->patientId,
                       victimPatIdx >= 0 ? patientCategoryToStr(patients[victimPatIdx].category) : "Unknown",
                       victim->timeSlot);
                snprintf(notes, sizeof(notes), "Emergency Priority Allocation");
            } else {
                printf("[Error] Dr. %s has reached maximum daily capacity (%d/%d) with Emergency/Completed appointments.\n",
                       doc->name, dailyUsed, doc->dailyCapacity);
                return;
            }
        } else {
            printf("[Error] Capacity Reached! Dr. %s already has %d/%d appointments on %s.\n",
                   doc->name, dailyUsed, doc->dailyCapacity, date);
            int joinWaitlist = readIntInRange("Add to Priority Waitlist instead? (1 = Yes, 0 = No): ", 0, 1);
            if (!joinWaitlist) {
                printf("[Info] Appointment booking cancelled.\n");
                return;
            }
            finalStatus = APT_WAITLISTED;
            snprintf(notes, sizeof(notes), "Waitlisted (daily capacity reached)");
        }
    }

    Appointment apt;
    memset(&apt, 0, sizeof(apt));
    generateNextAppointmentId(apt.appointmentId, sizeof(apt.appointmentId));
    snprintf(apt.patientId, sizeof(apt.patientId), "%s", pat->patientId);
    snprintf(apt.doctorId, sizeof(apt.doctorId), "%s", doc->doctorId);
    apt.department = doc->department;
    snprintf(apt.date, sizeof(apt.date), "%s", date);
    snprintf(apt.timeSlot, sizeof(apt.timeSlot), "%s", timeSlot);
    apt.priorityRank = requesterPrio;
    apt.consultationFee = doc->consultationFee;
    apt.status = finalStatus;
    snprintf(apt.notes, sizeof(apt.notes), "%s", notes);

    appointments[appointmentCount++] = apt;
    saveAppointments();

    printf("\n[Success] Appointment %s!\n",
           finalStatus == APT_SCHEDULED ? "booked successfully" : "added to priority waitlist");
    printf("  Appointment ID   : %s\n", apt.appointmentId);
    printf("  Patient          : %s (%s - %s)\n",
           pat->name, pat->patientId, patientCategoryToStr(pat->category));
    printf("  Doctor           : Dr. %s (%s)\n", doc->name, departmentToStr(doc->department));
    printf("  Date & Time      : %s at %s\n", apt.date, apt.timeSlot);
    printf("  Consultation Fee : Rs. %.2f (Patient Discount: %.0f%%)\n",
           apt.consultationFee, getPatientDiscountRate(pat->category));
    printf("  Status           : %s\n", appointmentStatusToStr(apt.status));
}

/* Operation 5: Cancel Appointment */
void cancelAppointment(void) {
    printf("\n--- 5. CANCEL APPOINTMENT ---\n");
    if (appointmentCount == 0) {
        printf("[Info] No appointments found in the system.\n");
        return;
    }

    char aptId[20];
    readValidatedString("Enter Appointment ID to cancel: ", aptId, sizeof(aptId), 0, 0);
    int idx = findAppointmentIndexById(aptId);
    if (idx < 0) {
        printf("[Error] Appointment ID '%s' not found.\n", aptId);
        return;
    }

    Appointment *apt = &appointments[idx];
    if (apt->status == APT_CANCELLED) {
        printf("[Error] Appointment %s is already CANCELLED.\n", apt->appointmentId);
        return;
    }
    if (apt->status == APT_COMPLETED) {
        printf("[Error] Appointment %s is already COMPLETED and cannot be cancelled.\n",
               apt->appointmentId);
        return;
    }

    int patIdx = findPatientIndexById(apt->patientId);
    int docIdx = findDoctorIndexById(apt->doctorId);
    printf("  Appointment : %s | Patient: %s | Doctor: Dr. %s\n",
           apt->appointmentId,
           patIdx >= 0 ? patients[patIdx].name : apt->patientId,
           docIdx >= 0 ? doctors[docIdx].name : apt->doctorId);
    printf("  Schedule    : %s at %s | Current Status: %s\n",
           apt->date, apt->timeSlot, appointmentStatusToStr(apt->status));

    char reason[80];
    readValidatedString("Enter cancellation reason (or press Enter for default): ",
                        reason, sizeof(reason), 1, 1);

    AppointmentStatus prevStatus = apt->status;
    apt->status = APT_CANCELLED;
    if (reason[0] != '\0') {
        snprintf(apt->notes, sizeof(apt->notes), "Cancelled: %s", reason);
    } else {
        snprintf(apt->notes, sizeof(apt->notes), "Cancelled by request");
    }

    printf("\n[Success] Appointment %s has been CANCELLED.\n", apt->appointmentId);

    /* If a SCHEDULED slot was freed, promote the highest-priority WAITLISTED appointment */
    if (prevStatus == APT_SCHEDULED) {
        promoteWaitlistedAppointments(apt->doctorId, apt->date);
    }

    saveAppointments();
}

/* Operation 6: Reschedule Appointment */
void rescheduleAppointment(void) {
    printf("\n--- 6. RESCHEDULE APPOINTMENT ---\n");
    if (appointmentCount == 0) {
        printf("[Info] No appointments found in the system.\n");
        return;
    }

    char aptId[20];
    readValidatedString("Enter Appointment ID to reschedule: ", aptId, sizeof(aptId), 0, 0);
    int idx = findAppointmentIndexById(aptId);
    if (idx < 0) {
        printf("[Error] Appointment ID '%s' not found.\n", aptId);
        return;
    }

    Appointment *apt = &appointments[idx];
    if (apt->status != APT_SCHEDULED && apt->status != APT_WAITLISTED) {
        printf("[Error] Only SCHEDULED or WAITLISTED appointments can be rescheduled (current: %s).\n",
               appointmentStatusToStr(apt->status));
        return;
    }

    int patIdx = findPatientIndexById(apt->patientId);
    int oldDocIdx = findDoctorIndexById(apt->doctorId);
    printf("  Current Appointment : %s | Patient: %s (%s)\n",
           apt->appointmentId,
           patIdx >= 0 ? patients[patIdx].name : apt->patientId,
           patIdx >= 0 ? patientCategoryToStr(patients[patIdx].category) : "Unknown");
    printf("  Current Doctor      : Dr. %s (%s) | Date: %s | Time: %s\n",
           oldDocIdx >= 0 ? doctors[oldDocIdx].name : apt->doctorId,
           departmentToStr(apt->department), apt->date, apt->timeSlot);

    char newDoctorId[20];
    char promptDoc[80];
    snprintf(promptDoc, sizeof(promptDoc),
             "Enter New Doctor ID (press Enter to keep %s): ", apt->doctorId);
    readValidatedString(promptDoc, newDoctorId, sizeof(newDoctorId), 0, 1);
    if (newDoctorId[0] == '\0') {
        snprintf(newDoctorId, sizeof(newDoctorId), "%s", apt->doctorId);
    }

    int newDocIdx = findDoctorIndexById(newDoctorId);
    if (newDocIdx < 0) {
        printf("[Error] Doctor ID '%s' not found.\n", newDoctorId);
        return;
    }
    Doctor *newDoc = &doctors[newDocIdx];
    if (!newDoc->available) {
        printf("[Error] Dr. %s (%s) is currently unavailable.\n", newDoc->name, newDoc->doctorId);
        return;
    }

    char newDate[12], newTime[8];
    char promptDate[80];
    snprintf(promptDate, sizeof(promptDate),
             "Enter New Date (YYYY-MM-DD, Enter to keep %s): ", apt->date);
    readValidDate(promptDate, newDate, sizeof(newDate), 1, apt->date);

    printDoctorScheduleForDate(newDoc->doctorId, newDate);
    readValidTimeSlot("Enter New Time Slot (24h HH:MM): ", newTime, sizeof(newTime));

    /* Check patient time conflict (ignoring this appointment itself) */
    int patConflict = findPatientSlotConflict(apt->patientId, newDate, newTime, idx);
    if (patConflict != -1) {
        printf("[Error] Patient Conflict! Patient %s already has appointment %s at %s on %s.\n",
               apt->patientId, appointments[patConflict].appointmentId, newTime, newDate);
        return;
    }

    int isEmergency = (patIdx >= 0 && patients[patIdx].category == PAT_EMERGENCY);
    int docConflict = findDoctorSlotConflict(newDoc->doctorId, newDate, newTime, idx);
    int newDailyUsed = countDoctorDailyLoad(newDoc->doctorId, newDate, idx);
    int atCapacity = (newDailyUsed >= newDoc->dailyCapacity);

    if (docConflict != -1) {
        Appointment *existing = &appointments[docConflict];
        if (!isEmergency || existing->priorityRank <= apt->priorityRank) {
            printf("[Error] Doctor Conflict! Dr. %s already has appointment %s at %s on %s.\n",
                   newDoc->name, existing->appointmentId, newTime, newDate);
            return;
        }
        /* Emergency priority shift/waitlist */
        if (!atCapacity) {
            char shiftedSlot[8];
            if (findNextAvailableSlotForShift(newDoc->doctorId, existing->patientId,
                                              newDate, newTime, docConflict,
                                              shiftedSlot, sizeof(shiftedSlot))) {
                snprintf(existing->timeSlot, sizeof(existing->timeSlot), "%s", shiftedSlot);
                snprintf(existing->notes, sizeof(existing->notes),
                         "Shifted to %s due to Emergency reschedule", shiftedSlot);
                printf("[Emergency Priority] Displaced appointment %s shifted to %s.\n",
                       existing->appointmentId, shiftedSlot);
            } else {
                existing->status = APT_WAITLISTED;
                snprintf(existing->notes, sizeof(existing->notes),
                         "Waitlisted due to Emergency reschedule");
            }
        } else {
            existing->status = APT_WAITLISTED;
            snprintf(existing->notes, sizeof(existing->notes),
                     "Waitlisted due to Emergency reschedule (capacity full)");
        }
    } else if (atCapacity) {
        if (isEmergency) {
            int victimIdx = findLowestPriorityPreemptableAppointment(
                newDoc->doctorId, newDate, apt->priorityRank, idx);
            if (victimIdx == -1) {
                printf("[Error] Dr. %s is at full daily capacity (%d/%d) with Emergency/Completed appointments.\n",
                       newDoc->name, newDailyUsed, newDoc->dailyCapacity);
                return;
            }
            appointments[victimIdx].status = APT_WAITLISTED;
            snprintf(appointments[victimIdx].notes, sizeof(appointments[victimIdx].notes),
                     "Waitlisted due to Emergency reschedule (capacity full)");
            printf("[Emergency Priority] Appointment %s moved to WAITLISTED to accommodate reschedule.\n",
                   appointments[victimIdx].appointmentId);
        } else {
            printf("[Error] Capacity Reached! Dr. %s already has %d/%d appointments on %s.\n",
                   newDoc->name, newDailyUsed, newDoc->dailyCapacity, newDate);
            return;
        }
    }

    char prevDoctorId[20], prevDate[12];
    AppointmentStatus prevStatus = apt->status;
    snprintf(prevDoctorId, sizeof(prevDoctorId), "%s", apt->doctorId);
    snprintf(prevDate, sizeof(prevDate), "%s", apt->date);

    snprintf(apt->doctorId, sizeof(apt->doctorId), "%s", newDoc->doctorId);
    apt->department = newDoc->department;
    apt->consultationFee = newDoc->consultationFee;
    snprintf(apt->date, sizeof(apt->date), "%s", newDate);
    snprintf(apt->timeSlot, sizeof(apt->timeSlot), "%s", newTime);
    apt->status = APT_SCHEDULED;
    snprintf(apt->notes, sizeof(apt->notes), "Rescheduled");

    printf("\n[Success] Appointment %s rescheduled successfully!\n", apt->appointmentId);
    printf("  New Doctor       : Dr. %s (%s)\n", newDoc->name, departmentToStr(newDoc->department));
    printf("  New Date & Time  : %s at %s\n", apt->date, apt->timeSlot);
    printf("  Consultation Fee : Rs. %.2f\n", apt->consultationFee);

    /* If an old scheduled slot on a different doctor/date was freed, promote waitlist */
    if (prevStatus == APT_SCHEDULED &&
        (!equalsIgnoreCase(prevDoctorId, newDoc->doctorId) || strcmp(prevDate, newDate) != 0)) {
        promoteWaitlistedAppointments(prevDoctorId, prevDate);
    }

    saveAppointments();
}

/* Operation 7: Complete Treatment & Generate Bill */
void completeTreatment(void) {
    printf("\n--- 7. COMPLETE TREATMENT & BILLING ---\n");
    if (appointmentCount == 0) {
        printf("[Info] No appointments in the system.\n");
        return;
    }

    /* List currently scheduled appointments for convenience */
    int scheduledCount = 0;
    printf("\nScheduled Appointments Awaiting Treatment:\n");
    printf("----------------------------------------------------------------------------------------\n");
    printf("%-8s | %-10s | %-5s | %-7s | %-18s | %-16s | %-10s\n",
           "Apt ID", "Date", "Time", "Pat ID", "Patient Name", "Department", "Category");
    printf("----------------------------------------------------------------------------------------\n");
    for (int i = 0; i < appointmentCount; i++) {
        if (appointments[i].status != APT_SCHEDULED) continue;
        int pIdx = findPatientIndexById(appointments[i].patientId);
        printf("%-8s | %-10s | %-5s | %-7s | %-18.18s | %-16s | %-10s\n",
               appointments[i].appointmentId,
               appointments[i].date,
               appointments[i].timeSlot,
               appointments[i].patientId,
               pIdx >= 0 ? patients[pIdx].name : "Unknown",
               departmentToStr(appointments[i].department),
               pIdx >= 0 ? patientCategoryToStr(patients[pIdx].category) : "Unknown");
        scheduledCount++;
    }
    printf("----------------------------------------------------------------------------------------\n");
    if (scheduledCount == 0) {
        printf("[Info] No SCHEDULED appointments pending treatment.\n");
        return;
    }

    if (treatmentCount >= MAX_TREATMENTS || billCount >= MAX_BILLS) {
        printf("[Error] Treatment or billing history storage limit reached.\n");
        return;
    }

    char aptId[20];
    readValidatedString("Enter Appointment ID to complete: ", aptId, sizeof(aptId), 0, 0);
    int idx = findAppointmentIndexById(aptId);
    if (idx < 0) {
        printf("[Error] Appointment ID '%s' not found.\n", aptId);
        return;
    }

    Appointment *apt = &appointments[idx];
    if (apt->status != APT_SCHEDULED) {
        printf("[Error] Appointment %s cannot be completed (current status: %s).\n",
               apt->appointmentId, appointmentStatusToStr(apt->status));
        return;
    }

    int patIdx = findPatientIndexById(apt->patientId);
    int docIdx = findDoctorIndexById(apt->doctorId);
    Patient *pat = (patIdx >= 0) ? &patients[patIdx] : NULL;
    Doctor *doc = (docIdx >= 0) ? &doctors[docIdx] : NULL;

    printf("\nCompleting Treatment for %s:\n", apt->appointmentId);
    printf("  Patient    : %s (%s)\n", pat ? pat->name : apt->patientId,
           pat ? patientCategoryToStr(pat->category) : "Unknown");
    printf("  Doctor     : Dr. %s (%s)\n", doc ? doc->name : apt->doctorId,
           departmentToStr(apt->department));
    printf("  Consult Fee: Rs. %.2f\n", apt->consultationFee);

    Treatment trt;
    memset(&trt, 0, sizeof(trt));
    generateNextTreatmentId(trt.treatmentId, sizeof(trt.treatmentId));
    snprintf(trt.appointmentId, sizeof(trt.appointmentId), "%s", apt->appointmentId);
    snprintf(trt.patientId, sizeof(trt.patientId), "%s", apt->patientId);
    snprintf(trt.doctorId, sizeof(trt.doctorId), "%s", apt->doctorId);
    trt.department = apt->department;

    char datePrompt[128];
    snprintf(datePrompt, sizeof(datePrompt),
             "Enter Treatment Completion Date (YYYY-MM-DD, Enter for %s): ", apt->date);
    readValidDate(datePrompt, trt.completionDate, sizeof(trt.completionDate), 1, apt->date);
    readValidatedString("Enter Diagnosis: ", trt.diagnosis, sizeof(trt.diagnosis), 1, 0);
    readValidatedString("Enter Prescription / Treatment Notes: ",
                        trt.prescription, sizeof(trt.prescription), 1, 0);
    trt.treatmentCharge = readDoubleInRange("Enter Additional Treatment / Lab Charges (Rs., 0 if none): ",
                                            0.0, 10000000.0);

    /* Calculate Bill */
    HospitalBill bill;
    memset(&bill, 0, sizeof(bill));
    generateNextBillId(bill.billId, sizeof(bill.billId));
    snprintf(bill.appointmentId, sizeof(bill.appointmentId), "%s", apt->appointmentId);
    snprintf(bill.treatmentId, sizeof(bill.treatmentId), "%s", trt.treatmentId);
    snprintf(bill.patientId, sizeof(bill.patientId), "%s", apt->patientId);
    bill.patientCategory = pat ? pat->category : PAT_REGULAR;
    snprintf(bill.doctorId, sizeof(bill.doctorId), "%s", apt->doctorId);
    bill.department = apt->department;
    snprintf(bill.billDate, sizeof(bill.billDate), "%s", trt.completionDate);

    bill.consultationFee = apt->consultationFee;
    bill.treatmentCharge = trt.treatmentCharge;
    bill.grossAmount = bill.consultationFee + bill.treatmentCharge;
    bill.discountRate = getPatientDiscountRate(bill.patientCategory);
    bill.discountAmount = bill.grossAmount * (bill.discountRate / 100.0);
    bill.finalAmount = bill.grossAmount - bill.discountAmount;

    /* Update appointment status & persist records */
    apt->status = APT_COMPLETED;
    snprintf(apt->notes, sizeof(apt->notes), "Completed (%s / %s)", trt.treatmentId, bill.billId);

    treatments[treatmentCount++] = trt;
    bills[billCount++] = bill;

    saveAppointments();
    appendTreatmentRecord(&trt);
    appendBillRecord(&bill);

    printf("\n[Success] Treatment recorded and bill generated!\n");
    printBillReceipt(&bill, pat, doc, &trt);
}

/* Operation 8: Search Patient & History */
void displayPatientFullHistory(int patIdx) {
    Patient *p = &patients[patIdx];
    printf("\n====================================================================\n");
    printf("                         PATIENT RECORD                             \n");
    printf("====================================================================\n");
    printf("  Patient ID : %s\n", p->patientId);
    printf("  Name       : %s\n", p->name);
    printf("  Age/Gender : %d / %s\n", p->age, p->gender);
    printf("  Phone      : %s\n", p->phone);
    printf("  Category   : %s (Priority %d | Discount: %.0f%%)\n",
           patientCategoryToStr(p->category),
           getPatientPriorityRank(p->category) + 1,
           getPatientDiscountRate(p->category));
    printf("====================================================================\n");

    /* 1. Appointments */
    printf("\n[Appointments History]\n");
    int aptShown = 0;
    printf("----------------------------------------------------------------------------------------------\n");
    printf("%-8s | %-10s | %-5s | %-7s | %-16s | %-10s | %-22s\n",
           "Apt ID", "Date", "Time", "Doc ID", "Department", "Status", "Notes");
    printf("----------------------------------------------------------------------------------------------\n");
    for (int i = 0; i < appointmentCount; i++) {
        if (!equalsIgnoreCase(appointments[i].patientId, p->patientId)) continue;
        printf("%-8s | %-10s | %-5s | %-7s | %-16s | %-10s | %-22.22s\n",
               appointments[i].appointmentId,
               appointments[i].date,
               appointments[i].timeSlot,
               appointments[i].doctorId,
               departmentToStr(appointments[i].department),
               appointmentStatusToStr(appointments[i].status),
               appointments[i].notes);
        aptShown++;
    }
    if (aptShown == 0) {
        printf("  No appointment records found.\n");
    }
    printf("----------------------------------------------------------------------------------------------\n");

    /* 2. Treatments */
    printf("\n[Treatment Records]\n");
    int trtShown = 0;
    for (int i = 0; i < treatmentCount; i++) {
        if (!equalsIgnoreCase(treatments[i].patientId, p->patientId)) continue;
        Treatment *t = &treatments[i];
        int dIdx = findDoctorIndexById(t->doctorId);
        printf("  - %s | Apt: %s | Date: %s | Dr. %s (%s)\n",
               t->treatmentId, t->appointmentId, t->completionDate,
               dIdx >= 0 ? doctors[dIdx].name : t->doctorId,
               departmentToStr(t->department));
        printf("    Diagnosis    : %s\n", t->diagnosis);
        printf("    Prescription : %s\n", t->prescription);
        printf("    Treatment Fee: Rs. %.2f\n", t->treatmentCharge);
        trtShown++;
    }
    if (trtShown == 0) {
        printf("  No treatment records found.\n");
    }

    /* 3. Bills */
    printf("\n[Billing History]\n");
    int billShown = 0;
    double totalPaid = 0.0;
    printf("------------------------------------------------------------------------------------------\n");
    printf("%-8s | %-10s | %-8s | %-11s | %-11s | %-10s | %-12s\n",
           "Bill ID", "Date", "Apt ID", "Consult", "Treatment", "Discount", "Final (Rs.)");
    printf("------------------------------------------------------------------------------------------\n");
    for (int i = 0; i < billCount; i++) {
        if (!equalsIgnoreCase(bills[i].patientId, p->patientId)) continue;
        HospitalBill *b = &bills[i];
        printf("%-8s | %-10s | %-8s | %11.2f | %11.2f | %10.2f | %12.2f\n",
               b->billId, b->billDate, b->appointmentId,
               b->consultationFee, b->treatmentCharge,
               b->discountAmount, b->finalAmount);
        totalPaid += b->finalAmount;
        billShown++;
    }
    if (billShown == 0) {
        printf("  No billing records found.\n");
    }
    printf("------------------------------------------------------------------------------------------\n");
    if (billShown > 0) {
        printf("  Total Amount Billed: Rs. %.2f (%d bill(s))\n", totalPaid, billShown);
    }
}

void listAllPatients(void) {
    if (patientCount == 0) {
        printf("[Info] No patients registered yet.\n");
        return;
    }
    printf("\nRegistered Patients (%d):\n", patientCount);
    printf("-------------------------------------------------------------------------------\n");
    printf("%-7s | %-22s | %-4s | %-7s | %-14s | %-10s\n",
           "Pat ID", "Name", "Age", "Gender", "Phone", "Category");
    printf("-------------------------------------------------------------------------------\n");
    for (int i = 0; i < patientCount; i++) {
        printf("%-7s | %-22.22s | %4d | %-7s | %-14s | %-10s\n",
               patients[i].patientId,
               patients[i].name,
               patients[i].age,
               patients[i].gender,
               patients[i].phone,
               patientCategoryToStr(patients[i].category));
    }
    printf("-------------------------------------------------------------------------------\n");
}

void searchPatientMenu(void) {
    printf("\n--- 8. SEARCH PATIENT HISTORY ---\n");
    if (patientCount == 0) {
        printf("[Info] No patients registered in the system.\n");
        return;
    }

    printf("  1. Search by Patient ID (Full History)\n");
    printf("  2. Search by Patient Name\n");
    printf("  3. List All Registered Patients\n");
    int opt = readIntInRange("Choice (1-3): ", 1, 3);

    if (opt == 1) {
        char patId[20];
        readValidatedString("Enter Patient ID: ", patId, sizeof(patId), 0, 0);
        int idx = findPatientIndexById(patId);
        if (idx < 0) {
            printf("[Error] Patient ID '%s' not found.\n", patId);
            return;
        }
        displayPatientFullHistory(idx);
    } else if (opt == 2) {
        char query[60];
        readValidatedString("Enter Name (or part of name): ", query, sizeof(query), 1, 0);
        int matches = 0;
        int lastIdx = -1;
        printf("\nMatching Patients:\n");
        printf("-------------------------------------------------------------------------------\n");
        printf("%-7s | %-22s | %-4s | %-7s | %-14s | %-10s\n",
               "Pat ID", "Name", "Age", "Gender", "Phone", "Category");
        printf("-------------------------------------------------------------------------------\n");
        for (int i = 0; i < patientCount; i++) {
            if (containsIgnoreCase(patients[i].name, query)) {
                printf("%-7s | %-22.22s | %4d | %-7s | %-14s | %-10s\n",
                       patients[i].patientId, patients[i].name,
                       patients[i].age, patients[i].gender,
                       patients[i].phone, patientCategoryToStr(patients[i].category));
                matches++;
                lastIdx = i;
            }
        }
        printf("-------------------------------------------------------------------------------\n");
        if (matches == 0) {
            printf("[Info] No patients matched '%s'.\n", query);
        } else if (matches == 1) {
            displayPatientFullHistory(lastIdx);
        }
    } else {
        listAllPatients();
    }
}

/* Operation 9: View Statistics */
void viewStatistics(void) {
    printf("\n--- 9. HOSPITAL STATISTICS & REVENUE REPORT ---\n");

    char today[12], targetDate[12];
    getCurrentDateStr(today, sizeof(today));
    char datePrompt[128];
    snprintf(datePrompt, sizeof(datePrompt),
             "Enter Date for Daily Statistics (YYYY-MM-DD, Enter for %s): ", today);
    readValidDate(datePrompt, targetDate, sizeof(targetDate), 1, today);

    /* Patient counts by category */
    int patByCat[NUM_PATIENT_CATEGORIES] = {0};
    for (int i = 0; i < patientCount; i++) {
        patByCat[patients[i].category]++;
    }

    /* Doctor counts by department */
    int docByDept[NUM_DEPARTMENTS] = {0};
    int availDoctors = 0;
    for (int i = 0; i < doctorCount; i++) {
        docByDept[doctors[i].department]++;
        if (doctors[i].available) availDoctors++;
    }

    /* Appointment stats (Daily & Overall) */
    int dailyScheduled = 0, dailyCompleted = 0, dailyCancelled = 0, dailyWaitlisted = 0;
    int totalScheduled = 0, totalCompleted = 0, totalCancelled = 0, totalWaitlisted = 0;

    int deptDailyApts[NUM_DEPARTMENTS] = {0};
    int deptTotalApts[NUM_DEPARTMENTS] = {0};

    for (int i = 0; i < appointmentCount; i++) {
        Appointment *a = &appointments[i];
        int isTargetDay = (strcmp(a->date, targetDate) == 0);

        if (a->status == APT_SCHEDULED)  { totalScheduled++;  if (isTargetDay) dailyScheduled++; }
        if (a->status == APT_COMPLETED)  { totalCompleted++;  if (isTargetDay) dailyCompleted++; }
        if (a->status == APT_CANCELLED)  { totalCancelled++;  if (isTargetDay) dailyCancelled++; }
        if (a->status == APT_WAITLISTED) { totalWaitlisted++; if (isTargetDay) dailyWaitlisted++; }

        if (a->status != APT_CANCELLED) {
            deptTotalApts[a->department]++;
            if (isTargetDay) deptDailyApts[a->department]++;
        }
    }

    /* Department-wise unique patient counts (all-time & daily) */
    int deptUniquePatients[NUM_DEPARTMENTS] = {0};
    int deptDailyUniquePatients[NUM_DEPARTMENTS] = {0};
    for (int d = 0; d < NUM_DEPARTMENTS; d++) {
        for (int p = 0; p < patientCount; p++) {
            int seenAll = 0, seenDay = 0;
            for (int a = 0; a < appointmentCount; a++) {
                if ((int)appointments[a].department != d) continue;
                if (appointments[a].status == APT_CANCELLED) continue;
                if (!equalsIgnoreCase(appointments[a].patientId, patients[p].patientId)) continue;
                seenAll = 1;
                if (strcmp(appointments[a].date, targetDate) == 0) {
                    seenDay = 1;
                }
            }
            if (seenAll) deptUniquePatients[d]++;
            if (seenDay) deptDailyUniquePatients[d]++;
        }
    }

    /* Billing & Revenue stats (Daily & Overall) */
    double dailyConsultRev = 0.0, dailyTreatRev = 0.0, dailyDiscounts = 0.0, dailyNetRev = 0.0;
    double totalConsultRev = 0.0, totalTreatRev = 0.0, totalDiscounts = 0.0, totalNetRev = 0.0;
    int dailyBillCount = 0;
    double revByDept[NUM_DEPARTMENTS] = {0.0};
    double dailyRevByDept[NUM_DEPARTMENTS] = {0.0};
    double revByCat[NUM_PATIENT_CATEGORIES] = {0.0};

    for (int i = 0; i < billCount; i++) {
        HospitalBill *b = &bills[i];
        totalConsultRev += b->consultationFee;
        totalTreatRev += b->treatmentCharge;
        totalDiscounts += b->discountAmount;
        totalNetRev += b->finalAmount;
        revByDept[b->department] += b->finalAmount;
        revByCat[b->patientCategory] += b->finalAmount;

        if (strcmp(b->billDate, targetDate) == 0) {
            dailyConsultRev += b->consultationFee;
            dailyTreatRev += b->treatmentCharge;
            dailyDiscounts += b->discountAmount;
            dailyNetRev += b->finalAmount;
            dailyRevByDept[b->department] += b->finalAmount;
            dailyBillCount++;
        }
    }

    int dailyTotalApts = dailyScheduled + dailyCompleted + dailyCancelled + dailyWaitlisted;

    printf("\n===========================================================================\n");
    printf("              HOSPITAL STATISTICS REPORT (Date: %s)                \n", targetDate);
    printf("===========================================================================\n");
    printf("  Total Registered Patients : %d  (Emergency: %d | VIP: %d | Staff: %d | Regular: %d)\n",
           patientCount,
           patByCat[PAT_EMERGENCY], patByCat[PAT_VIP],
           patByCat[PAT_STAFF], patByCat[PAT_REGULAR]);
    printf("  Total Registered Doctors  : %d  (Available: %d | Unavailable: %d)\n",
           doctorCount, availDoctors, doctorCount - availDoctors);
    printf("---------------------------------------------------------------------------\n");
    printf("  Daily Appointments (%s) : %d total\n", targetDate, dailyTotalApts);
    printf("    Scheduled: %d | Completed: %d | Cancelled: %d | Waitlisted: %d\n",
           dailyScheduled, dailyCompleted, dailyCancelled, dailyWaitlisted);
    printf("  Overall Appointments      : %d total\n", appointmentCount);
    printf("    Scheduled: %d | Completed: %d | Cancelled: %d | Waitlisted: %d\n",
           totalScheduled, totalCompleted, totalCancelled, totalWaitlisted);
    printf("  Cancelled Appointments    : %d (on %s) | %d (all-time)\n",
           dailyCancelled, targetDate, totalCancelled);
    printf("---------------------------------------------------------------------------\n");
    printf("  Total Daily Revenue (%s) : Rs. %12.2f  (%d bill(s))\n",
           targetDate, dailyNetRev, dailyBillCount);
    printf("    (Consult: Rs. %.2f | Treatment: Rs. %.2f | Discounts: -Rs. %.2f)\n",
           dailyConsultRev, dailyTreatRev, dailyDiscounts);
    printf("  Cumulative All-Time Revenue      : Rs. %12.2f  (%d bill(s))\n",
           totalNetRev, billCount);
    printf("    (Consult: Rs. %.2f | Treatment: Rs. %.2f | Discounts: -Rs. %.2f)\n",
           totalConsultRev, totalTreatRev, totalDiscounts);
    printf("===========================================================================\n");

    printf("\nDepartment-wise Summary:\n");
    printf("---------------------------------------------------------------------------------------------------\n");
    printf("%-17s | %-4s | %-9s | %-9s | %-9s | %-13s | %-13s\n",
           "Department", "Docs", "Day Pats", "All Pats", "All Apts", "Day Rev (Rs.)", "All Rev (Rs.)");
    printf("---------------------------------------------------------------------------------------------------\n");
    for (int d = 0; d < NUM_DEPARTMENTS; d++) {
        printf("%-17s | %4d | %9d | %9d | %9d | %13.2f | %13.2f\n",
               departmentToStr((Department)d),
               docByDept[d],
               deptDailyUniquePatients[d],
               deptUniquePatients[d],
               deptTotalApts[d],
               dailyRevByDept[d],
               revByDept[d]);
    }
    printf("---------------------------------------------------------------------------------------------------\n");

    printf("\nRevenue by Patient Category (All-Time):\n");
    printf("---------------------------------------------------------------\n");
    printf("%-14s | %-12s | %-12s | %-16s\n",
           "Category", "Discount (%)", "Patients", "Revenue (Rs.)");
    printf("---------------------------------------------------------------\n");
    for (int c = 0; c < NUM_PATIENT_CATEGORIES; c++) {
        PatientCategory cat = (PatientCategory)c;
        printf("%-14s | %11.0f%% | %12d | Rs. %12.2f\n",
               patientCategoryToStr(cat),
               getPatientDiscountRate(cat),
               patByCat[c],
               revByCat[c]);
    }
    printf("---------------------------------------------------------------\n");
}

void displayMainMenu(void) {
    printf("\nHOSPITAL MANAGEMENT SYSTEM\n");
    printf("==========================\n\n");
    printf("1. Register Patient\n");
    printf("2. Register Doctor\n");
    printf("3. View Doctors\n");
    printf("4. Book Appointment\n");
    printf("5. Cancel Appointment\n");
    printf("6. Reschedule Appointment\n");
    printf("7. Complete Treatment\n");
    printf("8. Search Patient\n");
    printf("9. View Statistics\n");
    printf("10. Exit\n");
}

/* ============================================================================
 * 12. MAIN FUNCTION
 * ============================================================================ */

int main(void) {
    loadAllData();

    printf("=================================================================\n");
    printf("      WELCOME TO HOSPITAL PATIENT & APPOINTMENT MANAGEMENT       \n");
    printf("=================================================================\n");
    printf("Restored Data -> Patients: %d | Doctors: %d | Appointments: %d | Treatments: %d | Bills: %d\n",
           patientCount, doctorCount, appointmentCount, treatmentCount, billCount);

    int choice;
    do {
        displayMainMenu();
        choice = readIntInRange("\nEnter your choice (1-10): ", 1, 10);
        if (choice == -1) {
            /* Graceful exit on EOF */
            saveAllStateData();
            printf("\n[Info] End of input reached. All state records saved.\n");
            break;
        }

        switch (choice) {
            case 1:  registerPatient();       break;
            case 2:  registerDoctor();        break;
            case 3:  viewDoctors();           break;
            case 4:  bookAppointment();       break;
            case 5:  cancelAppointment();     break;
            case 6:  rescheduleAppointment(); break;
            case 7:  completeTreatment();     break;
            case 8:  searchPatientMenu();     break;
            case 9:  viewStatistics();        break;
            case 10:
                saveAllStateData();
                printf("\n[Success] All records saved safely.\n");
                printf("          State files  : %s, %s, %s\n",
                       FILE_PATIENTS, FILE_DOCTORS, FILE_APPOINTMENTS);
                printf("          History files: %s, %s\n",
                       FILE_TREATMENTS, FILE_BILLS);
                printf("Goodbye!\n");
                break;
        }
    } while (choice != 10);

    return 0;
}
