/*
 * ============================================================================
 * Paper 03 - University Student Registration and Examination System
 * C Programming Final Practical Examination
 * ============================================================================
 * Features:
 *   - 5 University Departments (100 student capacity each -> 500 max students):
 *       Information Technology
 *       Computer Science
 *       Software Engineering
 *       Business Management
 *       Engineering
 *   - 4 Student Categories & Registration Fees (per subject):
 *       Local         - Rs.  5,000
 *       International - Rs. 15,000
 *       Scholarship   - Rs.      0
 *       Part-time     - Rs.  7,000
 *   - Business Rules:
 *       * Student IDs must be unique (case-insensitive)
 *       * Subject codes must be unique (case-insensitive)
 *       * Department student capacity (100 per department) cannot be exceeded
 *       * A student cannot enroll in the same subject twice
 *       * A student cannot enroll in more than 6 subjects
 *       * Marks must be between 0 and 100 (and only for enrolled subjects)
 *   - Grading & GPA Scale (4.0 Credit-Weighted Scale):
 *       85 - 100 : A (4.0) - Pass
 *       70 -  84 : B (3.0) - Pass
 *       55 -  69 : C (2.0) - Pass
 *       40 -  54 : D (1.0) - Pass
 *        0 -  39 : F (0.0) - Fail
 *   - Full Text File Persistence:
 *       students.txt    (state file, atomic temp-file rewrite)
 *       subjects.txt    (state file, atomic temp-file rewrite)
 *       enrollments.txt (state file, atomic temp-file rewrite)
 *       results.txt     (append-only exam results history using "a" mode)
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

#define NUM_DEPARTMENTS 5
#define DEPT_STUDENT_CAPACITY 100
#define MAX_STUDENTS (NUM_DEPARTMENTS * DEPT_STUDENT_CAPACITY)
#define MAX_SUBJECTS 200
#define MAX_SUBJECTS_PER_STUDENT 6
#define MAX_ENROLLMENTS (MAX_STUDENTS * MAX_SUBJECTS_PER_STUDENT)
#define MAX_RESULTS 6000

#define NUM_STUDENT_CATEGORIES 4

#define FEE_LOCAL 5000.0
#define FEE_INTERNATIONAL 15000.0
#define FEE_SCHOLARSHIP 0.0
#define FEE_PART_TIME 7000.0

#define DEFAULT_SUBJECT_CREDITS 3
#define MIN_SUBJECT_CREDITS 1
#define MAX_SUBJECT_CREDITS 6

#define PASS_MARK 40.0

#define FILE_STUDENTS "students.txt"
#define FILE_SUBJECTS "subjects.txt"
#define FILE_ENROLLMENTS "enrollments.txt"
#define FILE_RESULTS "results.txt"

#define LINE_BUF_SIZE 1024

/* ============================================================================
 * 2. ENUMERATIONS & STRUCTURES
 * ============================================================================ */

typedef enum {
    DEPT_IT = 0,
    DEPT_CS = 1,
    DEPT_SE = 2,
    DEPT_BM = 3,
    DEPT_ENG = 4
} Department;

typedef enum {
    CAT_LOCAL = 0,
    CAT_INTERNATIONAL = 1,
    CAT_SCHOLARSHIP = 2,
    CAT_PART_TIME = 3
} StudentCategory;

typedef struct {
    char studentId[20];
    char name[60];
    Department department;
    StudentCategory category;
    int yearOfStudy; /* 1 to 4 */
    char phone[25];
    char email[60];
} Student;

typedef struct {
    char subjectCode[20];
    char subjectName[80];
    Department department;
    int credits; /* 1 to 6 */
} Subject;

typedef struct {
    char enrollmentId[20];
    char studentId[20];
    char subjectCode[20];
    char enrollmentDate[12]; /* YYYY-MM-DD */
    double subjectFee;
} Enrollment;

typedef struct {
    char resultId[20];
    char studentId[20];
    char subjectCode[20];
    double marks;      /* 0.0 to 100.0 */
    char grade;        /* A, B, C, D, F */
    double gradePoint; /* 4.0, 3.0, 2.0, 1.0, 0.0 */
    int attemptNo;     /* 1, 2, ... preserves prior attempts */
    char examDate[12]; /* YYYY-MM-DD */
} ExamResult;

typedef struct {
    int enrolledCount;
    int gradedCount;
    int passedCount;
    int failedCount;
    double totalMarks;
    double averageMarks;
    double gpa;
    int totalCreditsGraded;
    double totalRegistrationFee;
} StudentAcademicSummary;

/* ============================================================================
 * 3. GLOBAL STATE ARRAYS
 * ============================================================================ */

static Student students[MAX_STUDENTS];
static int studentCount = 0;

static Subject subjects[MAX_SUBJECTS];
static int subjectCount = 0;

static Enrollment enrollments[MAX_ENROLLMENTS];
static int enrollmentCount = 0;

static ExamResult results[MAX_RESULTS];
static int resultCount = 0;

static int nextStudentSeq = 1;
static int nextSubjectSeq = 1;
static int nextEnrollmentSeq = 1;
static int nextResultSeq = 1;

/* ============================================================================
 * 4. FUNCTION DECLARATIONS
 * ============================================================================ */

/* Configuration & Conversion Helpers */
const char *departmentToStr(Department dept);
const char *departmentShortCode(Department dept);
int strToDepartment(const char *str, Department *out);

const char *studentCategoryToStr(StudentCategory cat);
int strToStudentCategory(const char *str, StudentCategory *out);
double getFeePerSubject(StudentCategory cat);

char calculateGrade(double marks);
double calculateGradePoint(char grade);
int isPassingGrade(char grade);

/* String & Date Utilities */
int equalsIgnoreCase(const char *a, const char *b);
int containsIgnoreCase(const char *haystack, const char *needle);
void trimString(char *str);
void toUpperString(char *str);
int splitPipeFields(char *line, char *fields[], int maxFields);
void getCurrentDateStr(char *buf, size_t size);

/* Safe Console Input Utilities */
int readLine(char *buf, size_t size);
int readIntInRange(const char *prompt, int minVal, int maxVal);
double readDoubleInRange(const char *prompt, double minVal, double maxVal);
void readValidatedString(const char *prompt, char *out, size_t size, int allowSpaces, int allowEmpty);
void readValidatedCode(const char *prompt, char *out, size_t size, int allowEmpty);
void readValidatedPhone(const char *prompt, char *out, size_t size);
void readValidatedEmail(const char *prompt, char *out, size_t size);

/* Lookup, Sequence & Academic Calculation Helpers */
int findStudentIndexById(const char *studentId);
int findSubjectIndexByCode(const char *subjectCode);
int findEnrollmentIndex(const char *studentId, const char *subjectCode);
int findLatestResultIndex(const char *studentId, const char *subjectCode);
int countAttemptsForStudentSubject(const char *studentId, const char *subjectCode);
int countStudentsInDepartment(Department dept);
int countStudentEnrollments(const char *studentId);

void generateNextStudentId(char *out, size_t size);
void generateNextSubjectCode(char *out, size_t size);
void generateNextEnrollmentId(char *out, size_t size);
void generateNextResultId(char *out, size_t size);

void computeStudentAcademicSummary(int studentIdx, StudentAcademicSummary *summary);
void updateStudentEnrollmentFees(const char *studentId, StudentCategory newCat);
int compareStudentPerformance(int idxA, const StudentAcademicSummary *sumA,
                              int idxB, const StudentAcademicSummary *sumB);

/* File Persistence Functions */
void loadStudents(void);
void loadSubjects(void);
void loadEnrollments(void);
void loadResults(void);
void loadAllData(void);

int saveStudents(void);
int saveSubjects(void);
int saveEnrollments(void);
void saveAllStateData(void);
int appendResultRecord(const ExamResult *r);

/* Display Helpers */
void displayDepartmentsMenu(void);
void displayCategoriesMenu(void);
void displaySubjectsTable(const char *highlightStudentId);
void displayStudentProfile(int studentIdx);
void displayStudentTranscript(int studentIdx);

/* Main Functional Operations */
void registerStudent(void);
void addSubject(void);
void enrollStudent(void);
void updateStudent(void);
void enterMarks(void);
void viewResultsMenu(void);
void identifyFailedStudents(void);
void viewAllResultsTable(void);
void searchStudentMenu(void);
void viewDepartmentStatistics(void);
void viewTopStudents(void);
void displayMainMenu(void);

/* ============================================================================
 * 5. CONFIGURATION & CONVERSION HELPERS
 * ============================================================================ */

const char *departmentToStr(Department dept) {
    switch (dept) {
        case DEPT_IT:  return "Information Technology";
        case DEPT_CS:  return "Computer Science";
        case DEPT_SE:  return "Software Engineering";
        case DEPT_BM:  return "Business Management";
        case DEPT_ENG: return "Engineering";
        default:       return "Unknown";
    }
}

const char *departmentShortCode(Department dept) {
    switch (dept) {
        case DEPT_IT:  return "IT";
        case DEPT_CS:  return "CS";
        case DEPT_SE:  return "SE";
        case DEPT_BM:  return "BM";
        case DEPT_ENG: return "ENG";
        default:       return "UNK";
    }
}

int strToDepartment(const char *str, Department *out) {
    if (equalsIgnoreCase(str, "Information Technology") || equalsIgnoreCase(str, "IT")) {
        *out = DEPT_IT;
        return 1;
    }
    if (equalsIgnoreCase(str, "Computer Science") || equalsIgnoreCase(str, "CS")) {
        *out = DEPT_CS;
        return 1;
    }
    if (equalsIgnoreCase(str, "Software Engineering") || equalsIgnoreCase(str, "SE")) {
        *out = DEPT_SE;
        return 1;
    }
    if (equalsIgnoreCase(str, "Business Management") || equalsIgnoreCase(str, "BM")) {
        *out = DEPT_BM;
        return 1;
    }
    if (equalsIgnoreCase(str, "Engineering") || equalsIgnoreCase(str, "ENG")) {
        *out = DEPT_ENG;
        return 1;
    }
    return 0;
}

const char *studentCategoryToStr(StudentCategory cat) {
    switch (cat) {
        case CAT_LOCAL:         return "Local";
        case CAT_INTERNATIONAL: return "International";
        case CAT_SCHOLARSHIP:   return "Scholarship";
        case CAT_PART_TIME:     return "Part-time";
        default:                return "Unknown";
    }
}

int strToStudentCategory(const char *str, StudentCategory *out) {
    if (equalsIgnoreCase(str, "Local")) {
        *out = CAT_LOCAL;
        return 1;
    }
    if (equalsIgnoreCase(str, "International")) {
        *out = CAT_INTERNATIONAL;
        return 1;
    }
    if (equalsIgnoreCase(str, "Scholarship")) {
        *out = CAT_SCHOLARSHIP;
        return 1;
    }
    if (equalsIgnoreCase(str, "Part-time") || equalsIgnoreCase(str, "PartTime")) {
        *out = CAT_PART_TIME;
        return 1;
    }
    return 0;
}

double getFeePerSubject(StudentCategory cat) {
    switch (cat) {
        case CAT_LOCAL:         return FEE_LOCAL;
        case CAT_INTERNATIONAL: return FEE_INTERNATIONAL;
        case CAT_SCHOLARSHIP:   return FEE_SCHOLARSHIP;
        case CAT_PART_TIME:     return FEE_PART_TIME;
        default:                return FEE_LOCAL;
    }
}

char calculateGrade(double marks) {
    if (marks >= 85.0) return 'A';
    if (marks >= 70.0) return 'B';
    if (marks >= 55.0) return 'C';
    if (marks >= 40.0) return 'D';
    return 'F';
}

double calculateGradePoint(char grade) {
    switch (toupper((unsigned char)grade)) {
        case 'A': return 4.0;
        case 'B': return 3.0;
        case 'C': return 2.0;
        case 'D': return 1.0;
        case 'F': return 0.0;
        default:  return 0.0;
    }
}

int isPassingGrade(char grade) {
    return toupper((unsigned char)grade) != 'F';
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
    return (*a == '\0' && *b == '\0');
}

int containsIgnoreCase(const char *haystack, const char *needle) {
    if (*needle == '\0') return 1;
    size_t needleLen = strlen(needle);
    for (const char *p = haystack; *p; p++) {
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

void toUpperString(char *str) {
    if (str == NULL) return;
    while (*str) {
        *str = (char)toupper((unsigned char)*str);
        str++;
    }
}

int splitPipeFields(char *line, char *fields[], int maxFields) {
    int count = 0;
    char *p = line;
    while (count < maxFields) {
        fields[count++] = p;
        char *sep = strchr(p, '|');
        if (sep == NULL) break;
        *sep = '\0';
        p = sep + 1;
    }
    for (int i = 0; i < count; i++) {
        trimString(fields[i]);
    }
    return count;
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

/* ============================================================================
 * 7. SAFE CONSOLE INPUT UTILITIES
 * ============================================================================ */

int readLine(char *buf, size_t size) {
    if (fgets(buf, (int)size, stdin) == NULL) {
        buf[0] = '\0';
        return 0;
    }
    if (strchr(buf, '\n') == NULL) {
        int ch;
        while ((ch = getchar()) != '\n' && ch != EOF) {
            /* flush remainder of overlong line */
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
            return -1; /* EOF */
        }
        if (buf[0] == '\0') {
            printf("[Error] Input cannot be empty. Enter an integer between %d and %d.\n",
                   minVal, maxVal);
            continue;
        }
        char *endPtr = NULL;
        long val = strtol(buf, &endPtr, 10);
        if (endPtr == buf || *endPtr != '\0') {
            printf("[Error] Invalid integer. Please enter a whole number.\n");
            continue;
        }
        if (val < minVal || val > maxVal) {
            printf("[Error] Value must be between %d and %d.\n", minVal, maxVal);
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
            return -1.0; /* EOF */
        }
        if (buf[0] == '\0') {
            printf("[Error] Input cannot be empty. Enter a number between %.2f and %.2f.\n",
                   minVal, maxVal);
            continue;
        }
        char *endPtr = NULL;
        double val = strtod(buf, &endPtr);
        if (endPtr == buf || *endPtr != '\0') {
            printf("[Error] Invalid numeric value. Please enter a valid number.\n");
            continue;
        }
        if (val < minVal || val > maxVal) {
            printf("[Error] Value must be between %.2f and %.2f.\n", minVal, maxVal);
            continue;
        }
        return val;
    }
}

void readValidatedString(const char *prompt, char *out, size_t size, int allowSpaces, int allowEmpty) {
    char buf[LINE_BUF_SIZE];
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
            printf("[Error] The '|' character is reserved and not allowed.\n");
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
        snprintf(out, size, "%s", buf);
        return;
    }
}

void readValidatedCode(const char *prompt, char *out, size_t size, int allowEmpty) {
    char buf[LINE_BUF_SIZE];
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
            printf("[Error] Code/ID cannot be empty.\n");
            continue;
        }
        if (strlen(buf) >= size) {
            printf("[Error] Code/ID is too long (maximum %zu characters).\n", size - 1);
            continue;
        }
        int valid = 1;
        for (size_t i = 0; buf[i] != '\0'; i++) {
            unsigned char c = (unsigned char)buf[i];
            if (!isalnum(c) && c != '-' && c != '_') {
                valid = 0;
                break;
            }
        }
        if (!valid) {
            printf("[Error] Only letters, digits, '-' and '_' are allowed (no spaces).\n");
            continue;
        }
        toUpperString(buf);
        snprintf(out, size, "%s", buf);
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
        if (!valid || digits < 7 || digits > 15 || strlen(buf) >= size) {
            printf("[Error] Enter a valid phone number (7-15 digits; +, -, spaces allowed).\n");
            continue;
        }
        snprintf(out, size, "%s", buf);
        return;
    }
}

void readValidatedEmail(const char *prompt, char *out, size_t size) {
    char buf[128];
    while (1) {
        printf("%s", prompt);
        if (!readLine(buf, sizeof(buf))) {
            out[0] = '\0';
            return;
        }
        if (buf[0] == '\0') {
            printf("[Error] Email cannot be empty.\n");
            continue;
        }
        if (strchr(buf, '|') != NULL || strchr(buf, ' ') != NULL) {
            printf("[Error] Email cannot contain spaces or '|'.\n");
            continue;
        }
        const char *at = strchr(buf, '@');
        const char *dot = (at != NULL) ? strchr(at + 1, '.') : NULL;
        if (at == NULL || at == buf || dot == NULL || dot == at + 1 || dot[1] == '\0' ||
            strlen(buf) >= size) {
            printf("[Error] Enter a valid email address (e.g., student@uni.edu).\n");
            continue;
        }
        snprintf(out, size, "%s", buf);
        return;
    }
}

/* ============================================================================
 * 8. LOOKUP, SEQUENCE & ACADEMIC CALCULATION HELPERS
 * ============================================================================ */

int findStudentIndexById(const char *studentId) {
    for (int i = 0; i < studentCount; i++) {
        if (equalsIgnoreCase(students[i].studentId, studentId)) {
            return i;
        }
    }
    return -1;
}

int findSubjectIndexByCode(const char *subjectCode) {
    for (int i = 0; i < subjectCount; i++) {
        if (equalsIgnoreCase(subjects[i].subjectCode, subjectCode)) {
            return i;
        }
    }
    return -1;
}

int findEnrollmentIndex(const char *studentId, const char *subjectCode) {
    for (int i = 0; i < enrollmentCount; i++) {
        if (equalsIgnoreCase(enrollments[i].studentId, studentId) &&
            equalsIgnoreCase(enrollments[i].subjectCode, subjectCode)) {
            return i;
        }
    }
    return -1;
}

/* Returns index of the latest exam result for (studentId, subjectCode), or -1 */
int findLatestResultIndex(const char *studentId, const char *subjectCode) {
    int latestIdx = -1;
    int maxAttempt = -1;
    for (int i = 0; i < resultCount; i++) {
        if (equalsIgnoreCase(results[i].studentId, studentId) &&
            equalsIgnoreCase(results[i].subjectCode, subjectCode)) {
            if (results[i].attemptNo >= maxAttempt) {
                maxAttempt = results[i].attemptNo;
                latestIdx = i;
            }
        }
    }
    return latestIdx;
}

int countAttemptsForStudentSubject(const char *studentId, const char *subjectCode) {
    int count = 0;
    for (int i = 0; i < resultCount; i++) {
        if (equalsIgnoreCase(results[i].studentId, studentId) &&
            equalsIgnoreCase(results[i].subjectCode, subjectCode)) {
            count++;
        }
    }
    return count;
}

int countStudentsInDepartment(Department dept) {
    int count = 0;
    for (int i = 0; i < studentCount; i++) {
        if (students[i].department == dept) {
            count++;
        }
    }
    return count;
}

int countStudentEnrollments(const char *studentId) {
    int count = 0;
    for (int i = 0; i < enrollmentCount; i++) {
        if (equalsIgnoreCase(enrollments[i].studentId, studentId)) {
            count++;
        }
    }
    return count;
}

void generateNextStudentId(char *out, size_t size) {
    do {
        snprintf(out, size, "STU%03d", nextStudentSeq++);
    } while (findStudentIndexById(out) != -1);
}

void generateNextSubjectCode(char *out, size_t size) {
    do {
        snprintf(out, size, "SUB%03d", nextSubjectSeq++);
    } while (findSubjectIndexByCode(out) != -1);
}

void generateNextEnrollmentId(char *out, size_t size) {
    snprintf(out, size, "ENR%04d", nextEnrollmentSeq++);
}

void generateNextResultId(char *out, size_t size) {
    snprintf(out, size, "RES%04d", nextResultSeq++);
}

/*
 * Computes comprehensive academic metrics for a student based on all enrolled
 * subjects and their latest exam results.
 */
void computeStudentAcademicSummary(int studentIdx, StudentAcademicSummary *summary) {
    memset(summary, 0, sizeof(*summary));
    if (studentIdx < 0 || studentIdx >= studentCount) return;

    const Student *s = &students[studentIdx];
    double weightedGradePoints = 0.0;

    for (int i = 0; i < enrollmentCount; i++) {
        if (!equalsIgnoreCase(enrollments[i].studentId, s->studentId)) continue;

        summary->enrolledCount++;
        summary->totalRegistrationFee += enrollments[i].subjectFee;

        int resIdx = findLatestResultIndex(s->studentId, enrollments[i].subjectCode);
        if (resIdx >= 0) {
            const ExamResult *r = &results[resIdx];
            int subIdx = findSubjectIndexByCode(enrollments[i].subjectCode);
            int credits = (subIdx >= 0 && subjects[subIdx].credits > 0)
                              ? subjects[subIdx].credits
                              : DEFAULT_SUBJECT_CREDITS;

            summary->gradedCount++;
            summary->totalMarks += r->marks;
            weightedGradePoints += r->gradePoint * credits;
            summary->totalCreditsGraded += credits;

            if (isPassingGrade(r->grade)) {
                summary->passedCount++;
            } else {
                summary->failedCount++;
            }
        }
    }

    if (summary->gradedCount > 0) {
        summary->averageMarks = summary->totalMarks / summary->gradedCount;
    }
    if (summary->totalCreditsGraded > 0) {
        summary->gpa = weightedGradePoints / summary->totalCreditsGraded;
    }
}

void updateStudentEnrollmentFees(const char *studentId, StudentCategory newCat) {
    double newFee = getFeePerSubject(newCat);
    for (int i = 0; i < enrollmentCount; i++) {
        if (equalsIgnoreCase(enrollments[i].studentId, studentId)) {
            enrollments[i].subjectFee = newFee;
        }
    }
}

/*
 * Returns > 0 if student A outperforms student B, < 0 if B outperforms A, 0 if tied.
 * Ranking order: Higher GPA -> Higher Average Marks -> Higher Total Marks ->
 * Fewer Failed Subjects -> Student ID ascending.
 */
int compareStudentPerformance(int idxA, const StudentAcademicSummary *sumA,
                              int idxB, const StudentAcademicSummary *sumB) {
    const double EPS = 1e-6;
    if (sumA->gpa > sumB->gpa + EPS) return 1;
    if (sumA->gpa + EPS < sumB->gpa) return -1;

    if (sumA->averageMarks > sumB->averageMarks + EPS) return 1;
    if (sumA->averageMarks + EPS < sumB->averageMarks) return -1;

    if (sumA->totalMarks > sumB->totalMarks + EPS) return 1;
    if (sumA->totalMarks + EPS < sumB->totalMarks) return -1;

    if (sumA->failedCount < sumB->failedCount) return 1;
    if (sumA->failedCount > sumB->failedCount) return -1;

    int idCmp = strcmp(students[idxA].studentId, students[idxB].studentId);
    if (idCmp < 0) return 1;
    if (idCmp > 0) return -1;
    return 0;
}

/* ============================================================================
 * 9. FILE LOADING & SAVING FUNCTIONS
 * ============================================================================ */

void loadStudents(void) {
    FILE *fp = fopen(FILE_STUDENTS, "r");
    studentCount = 0;
    nextStudentSeq = 1;
    if (fp == NULL) {
        return; /* First run: file does not exist yet */
    }

    char line[LINE_BUF_SIZE];
    while (fgets(line, sizeof(line), fp) != NULL && studentCount < MAX_STUDENTS) {
        trimString(line);
        if (line[0] == '\0' || line[0] == '#') continue;

        char *fields[10];
        if (splitPipeFields(line, fields, 10) >= 7) {
            Student s;
            memset(&s, 0, sizeof(s));
            snprintf(s.studentId, sizeof(s.studentId), "%s", fields[0]);
            toUpperString(s.studentId);
            snprintf(s.name, sizeof(s.name), "%s", fields[1]);
            if (!strToDepartment(fields[2], &s.department)) continue;
            if (!strToStudentCategory(fields[3], &s.category)) continue;
            s.yearOfStudy = atoi(fields[4]);
            if (s.yearOfStudy < 1 || s.yearOfStudy > 4) s.yearOfStudy = 1;
            snprintf(s.phone, sizeof(s.phone), "%s", fields[5]);
            snprintf(s.email, sizeof(s.email), "%s", fields[6]);

            if (findStudentIndexById(s.studentId) == -1 &&
                countStudentsInDepartment(s.department) < DEPT_STUDENT_CAPACITY) {
                students[studentCount++] = s;

                int seq = 0;
                if (sscanf(s.studentId, "STU%d", &seq) == 1 && seq >= nextStudentSeq) {
                    nextStudentSeq = seq + 1;
                }
            }
        }
    }
    fclose(fp);
}

void loadSubjects(void) {
    FILE *fp = fopen(FILE_SUBJECTS, "r");
    subjectCount = 0;
    nextSubjectSeq = 1;
    if (fp == NULL) {
        return;
    }

    char line[LINE_BUF_SIZE];
    while (fgets(line, sizeof(line), fp) != NULL && subjectCount < MAX_SUBJECTS) {
        trimString(line);
        if (line[0] == '\0' || line[0] == '#') continue;

        char *fields[6];
        if (splitPipeFields(line, fields, 6) >= 4) {
            Subject sub;
            memset(&sub, 0, sizeof(sub));
            snprintf(sub.subjectCode, sizeof(sub.subjectCode), "%s", fields[0]);
            toUpperString(sub.subjectCode);
            snprintf(sub.subjectName, sizeof(sub.subjectName), "%s", fields[1]);
            if (!strToDepartment(fields[2], &sub.department)) continue;
            sub.credits = atoi(fields[3]);
            if (sub.credits < MIN_SUBJECT_CREDITS || sub.credits > MAX_SUBJECT_CREDITS) {
                sub.credits = DEFAULT_SUBJECT_CREDITS;
            }

            if (findSubjectIndexByCode(sub.subjectCode) == -1) {
                subjects[subjectCount++] = sub;

                int seq = 0;
                if (sscanf(sub.subjectCode, "SUB%d", &seq) == 1 && seq >= nextSubjectSeq) {
                    nextSubjectSeq = seq + 1;
                }
            }
        }
    }
    fclose(fp);
}

void loadEnrollments(void) {
    FILE *fp = fopen(FILE_ENROLLMENTS, "r");
    enrollmentCount = 0;
    nextEnrollmentSeq = 1;
    if (fp == NULL) {
        return;
    }

    char line[LINE_BUF_SIZE];
    while (fgets(line, sizeof(line), fp) != NULL && enrollmentCount < MAX_ENROLLMENTS) {
        trimString(line);
        if (line[0] == '\0' || line[0] == '#') continue;

        char *fields[8];
        if (splitPipeFields(line, fields, 8) >= 5) {
            Enrollment e;
            memset(&e, 0, sizeof(e));
            snprintf(e.enrollmentId, sizeof(e.enrollmentId), "%s", fields[0]);
            snprintf(e.studentId, sizeof(e.studentId), "%s", fields[1]);
            toUpperString(e.studentId);
            snprintf(e.subjectCode, sizeof(e.subjectCode), "%s", fields[2]);
            toUpperString(e.subjectCode);
            snprintf(e.enrollmentDate, sizeof(e.enrollmentDate), "%s", fields[3]);
            e.subjectFee = strtod(fields[4], NULL);
            if (e.subjectFee < 0.0) e.subjectFee = 0.0;

            /* Enforce business rules on restored records as well */
            if (findEnrollmentIndex(e.studentId, e.subjectCode) == -1 &&
                countStudentEnrollments(e.studentId) < MAX_SUBJECTS_PER_STUDENT) {
                enrollments[enrollmentCount++] = e;

                int seq = 0;
                if (sscanf(e.enrollmentId, "ENR%d", &seq) == 1 && seq >= nextEnrollmentSeq) {
                    nextEnrollmentSeq = seq + 1;
                }
            }
        }
    }
    fclose(fp);
}

void loadResults(void) {
    FILE *fp = fopen(FILE_RESULTS, "r");
    resultCount = 0;
    nextResultSeq = 1;
    if (fp == NULL) {
        return;
    }

    char line[LINE_BUF_SIZE];
    while (fgets(line, sizeof(line), fp) != NULL && resultCount < MAX_RESULTS) {
        trimString(line);
        if (line[0] == '\0' || line[0] == '#') continue;

        char *fields[10];
        int nFields = splitPipeFields(line, fields, 10);
        if (nFields >= 8) {
            ExamResult r;
            memset(&r, 0, sizeof(r));
            snprintf(r.resultId, sizeof(r.resultId), "%s", fields[0]);
            snprintf(r.studentId, sizeof(r.studentId), "%s", fields[1]);
            toUpperString(r.studentId);
            snprintf(r.subjectCode, sizeof(r.subjectCode), "%s", fields[2]);
            toUpperString(r.subjectCode);

            r.marks = strtod(fields[3], NULL);
            if (r.marks < 0.0 || r.marks > 100.0) continue;

            r.grade = calculateGrade(r.marks);
            r.gradePoint = calculateGradePoint(r.grade);
            r.attemptNo = atoi(fields[6]);
            if (r.attemptNo < 1) r.attemptNo = 1;
            snprintf(r.examDate, sizeof(r.examDate), "%s", fields[7]);

            results[resultCount++] = r;

            int seq = 0;
            if (sscanf(r.resultId, "RES%d", &seq) == 1 && seq >= nextResultSeq) {
                nextResultSeq = seq + 1;
            }
        }
    }
    fclose(fp);
}

void loadAllData(void) {
    loadStudents();
    loadSubjects();
    loadEnrollments();
    loadResults();
}

/* Safe atomic file replacement using temporary file + remove/rename (Windows-safe) */
static int replaceFileAtomically(const char *tmpPath, const char *targetPath) {
    remove(targetPath);
    if (rename(tmpPath, targetPath) != 0) {
        printf("[Error] Failed to update %s from temporary file.\n", targetPath);
        return 0;
    }
    return 1;
}

int saveStudents(void) {
    const char *tmpFile = "students.tmp";
    FILE *fp = fopen(tmpFile, "w");
    if (fp == NULL) {
        printf("[Error] Unable to open %s for writing.\n", tmpFile);
        return 0;
    }

    fprintf(fp, "# StudentID|Name|Department|Category|Year|Phone|Email\n");
    for (int i = 0; i < studentCount; i++) {
        fprintf(fp, "%s|%s|%s|%s|%d|%s|%s\n",
                students[i].studentId,
                students[i].name,
                departmentToStr(students[i].department),
                studentCategoryToStr(students[i].category),
                students[i].yearOfStudy,
                students[i].phone,
                students[i].email);
    }

    int err = ferror(fp);
    fclose(fp);
    if (err) {
        remove(tmpFile);
        printf("[Error] Write error while saving student records.\n");
        return 0;
    }
    return replaceFileAtomically(tmpFile, FILE_STUDENTS);
}

int saveSubjects(void) {
    const char *tmpFile = "subjects.tmp";
    FILE *fp = fopen(tmpFile, "w");
    if (fp == NULL) {
        printf("[Error] Unable to open %s for writing.\n", tmpFile);
        return 0;
    }

    fprintf(fp, "# SubjectCode|SubjectName|Department|Credits\n");
    for (int i = 0; i < subjectCount; i++) {
        fprintf(fp, "%s|%s|%s|%d\n",
                subjects[i].subjectCode,
                subjects[i].subjectName,
                departmentToStr(subjects[i].department),
                subjects[i].credits);
    }

    int err = ferror(fp);
    fclose(fp);
    if (err) {
        remove(tmpFile);
        printf("[Error] Write error while saving subject records.\n");
        return 0;
    }
    return replaceFileAtomically(tmpFile, FILE_SUBJECTS);
}

int saveEnrollments(void) {
    const char *tmpFile = "enrollments.tmp";
    FILE *fp = fopen(tmpFile, "w");
    if (fp == NULL) {
        printf("[Error] Unable to open %s for writing.\n", tmpFile);
        return 0;
    }

    fprintf(fp, "# EnrollmentID|StudentID|SubjectCode|EnrollmentDate|SubjectFee\n");
    for (int i = 0; i < enrollmentCount; i++) {
        fprintf(fp, "%s|%s|%s|%s|%.2f\n",
                enrollments[i].enrollmentId,
                enrollments[i].studentId,
                enrollments[i].subjectCode,
                enrollments[i].enrollmentDate,
                enrollments[i].subjectFee);
    }

    int err = ferror(fp);
    fclose(fp);
    if (err) {
        remove(tmpFile);
        printf("[Error] Write error while saving enrollment records.\n");
        return 0;
    }
    return replaceFileAtomically(tmpFile, FILE_ENROLLMENTS);
}

void saveAllStateData(void) {
    saveStudents();
    saveSubjects();
    saveEnrollments();
}

/* Append-only persistence for examination results (preserves all previous entries) */
int appendResultRecord(const ExamResult *r) {
    int needHeader = 0;
    FILE *checkFp = fopen(FILE_RESULTS, "r");
    if (checkFp == NULL) {
        needHeader = 1;
    } else {
        fseek(checkFp, 0, SEEK_END);
        if (ftell(checkFp) == 0) {
            needHeader = 1;
        }
        fclose(checkFp);
    }

    FILE *fp = fopen(FILE_RESULTS, "a");
    if (fp == NULL) {
        printf("[Error] Unable to open %s for appending.\n", FILE_RESULTS);
        return 0;
    }

    if (needHeader) {
        fprintf(fp, "# ResultID|StudentID|SubjectCode|Marks|Grade|GradePoint|AttemptNo|ExamDate|Status\n");
    }

    fprintf(fp, "%s|%s|%s|%.2f|%c|%.2f|%d|%s|%s\n",
            r->resultId,
            r->studentId,
            r->subjectCode,
            r->marks,
            r->grade,
            r->gradePoint,
            r->attemptNo,
            r->examDate,
            isPassingGrade(r->grade) ? "PASS" : "FAIL");

    int err = ferror(fp);
    fclose(fp);
    if (err) {
        printf("[Error] Write error while appending examination result.\n");
        return 0;
    }
    return 1;
}

/* ============================================================================
 * 10. DISPLAY HELPERS
 * ============================================================================ */

void displayDepartmentsMenu(void) {
    printf("\nDepartments (Capacity: %d students each):\n", DEPT_STUDENT_CAPACITY);
    for (int d = 0; d < NUM_DEPARTMENTS; d++) {
        int current = countStudentsInDepartment((Department)d);
        printf("  %d. %-24s (%3d / %d registered%s)\n",
               d + 1,
               departmentToStr((Department)d),
               current,
               DEPT_STUDENT_CAPACITY,
               current >= DEPT_STUDENT_CAPACITY ? " - FULL" : "");
    }
}

void displayCategoriesMenu(void) {
    printf("\nStudent Categories & Fee per Subject:\n");
    for (int c = 0; c < NUM_STUDENT_CATEGORIES; c++) {
        StudentCategory cat = (StudentCategory)c;
        printf("  %d. %-15s (Rs. %8.2f / subject)\n",
               c + 1,
               studentCategoryToStr(cat),
               getFeePerSubject(cat));
    }
}

void displaySubjectsTable(const char *highlightStudentId) {
    printf("\n-------------------------------------------------------------------------------\n");
    printf("%-10s | %-32s | %-22s | %-7s",
           "Code", "Subject Name", "Department", "Credits");
    if (highlightStudentId != NULL) {
        printf(" | %-10s", "Status");
    }
    printf("\n-------------------------------------------------------------------------------\n");

    for (int i = 0; i < subjectCount; i++) {
        printf("%-10s | %-32.32s | %-22.22s | %7d",
               subjects[i].subjectCode,
               subjects[i].subjectName,
               departmentToStr(subjects[i].department),
               subjects[i].credits);
        if (highlightStudentId != NULL) {
            int enrolled = (findEnrollmentIndex(highlightStudentId, subjects[i].subjectCode) != -1);
            printf(" | %-10s", enrolled ? "ENROLLED" : "Available");
        }
        printf("\n");
    }
    printf("-------------------------------------------------------------------------------\n");
}

void displayStudentProfile(int studentIdx) {
    if (studentIdx < 0 || studentIdx >= studentCount) return;
    const Student *s = &students[studentIdx];
    StudentAcademicSummary sum;
    computeStudentAcademicSummary(studentIdx, &sum);

    printf("\n=======================================================================\n");
    printf("                       STUDENT PROFILE                                 \n");
    printf("=======================================================================\n");
    printf("  Student ID       : %s\n", s->studentId);
    printf("  Full Name        : %s\n", s->name);
    printf("  Department       : %s\n", departmentToStr(s->department));
    printf("  Student Category : %s (Rs. %.2f / subject)\n",
           studentCategoryToStr(s->category), getFeePerSubject(s->category));
    printf("  Year of Study    : Year %d\n", s->yearOfStudy);
    printf("  Phone            : %s\n", s->phone);
    printf("  Email            : %s\n", s->email);
    printf("-----------------------------------------------------------------------\n");
    printf("  Enrolled Subjects: %d / %d\n", sum.enrolledCount, MAX_SUBJECTS_PER_STUDENT);
    printf("  Total Reg. Fee   : Rs. %.2f\n", sum.totalRegistrationFee);
    if (sum.gradedCount > 0) {
        printf("  Subjects Graded  : %d (Passed: %d | Failed: %d)\n",
               sum.gradedCount, sum.passedCount, sum.failedCount);
        printf("  Total Marks      : %.2f / %.2f\n", sum.totalMarks, sum.gradedCount * 100.0);
        printf("  Average Marks    : %.2f%%\n", sum.averageMarks);
        printf("  GPA (4.0 Scale)  : %.2f\n", sum.gpa);
        printf("  Academic Status  : %s%s\n",
               sum.failedCount == 0 ? "PASS" : "FAIL",
               sum.failedCount > 2 ? " [ACADEMIC PROBATION: >2 FAILED SUBJECTS]" : "");
    } else {
        printf("  Academic Status  : Pending (No examination marks recorded yet)\n");
    }
    printf("=======================================================================\n");

    if (sum.enrolledCount > 0) {
        printf("\nEnrolled Subjects:\n");
        printf("-------------------------------------------------------------------------------\n");
        printf("%-10s | %-10s | %-28s | %-10s | %-10s\n",
               "Enroll ID", "Code", "Subject Name", "Date", "Fee (Rs.)");
        printf("-------------------------------------------------------------------------------\n");
        for (int i = 0; i < enrollmentCount; i++) {
            if (!equalsIgnoreCase(enrollments[i].studentId, s->studentId)) continue;
            int subIdx = findSubjectIndexByCode(enrollments[i].subjectCode);
            printf("%-10s | %-10s | %-28.28s | %-10s | %10.2f\n",
                   enrollments[i].enrollmentId,
                   enrollments[i].subjectCode,
                   subIdx >= 0 ? subjects[subIdx].subjectName : "(Unknown)",
                   enrollments[i].enrollmentDate,
                   enrollments[i].subjectFee);
        }
        printf("-------------------------------------------------------------------------------\n");
    }
}

void displayStudentTranscript(int studentIdx) {
    if (studentIdx < 0 || studentIdx >= studentCount) return;
    const Student *s = &students[studentIdx];
    StudentAcademicSummary sum;
    computeStudentAcademicSummary(studentIdx, &sum);

    printf("\n======================================================================================\n");
    printf("                        OFFICIAL EXAMINATION RESULT SHEET                             \n");
    printf("======================================================================================\n");
    printf("  Student ID : %-15s  Name       : %s\n", s->studentId, s->name);
    printf("  Department : %-24s  Year       : Year %d\n",
           departmentToStr(s->department), s->yearOfStudy);
    printf("  Category   : %-15s  Total Fees : Rs. %.2f (%d subject(s))\n",
           studentCategoryToStr(s->category), sum.totalRegistrationFee, sum.enrolledCount);
    printf("--------------------------------------------------------------------------------------\n");

    if (sum.enrolledCount == 0) {
        printf("  [Info] This student is not enrolled in any subjects yet.\n");
        printf("======================================================================================\n");
        return;
    }

    printf("%-9s | %-28s | %-4s | %-7s | %-5s | %-5s | %-4s | %-8s\n",
           "Code", "Subject Name", "Cr.", "Marks", "Grade", "GP", "Att#", "Status");
    printf("--------------------------------------------------------------------------------------\n");

    int hasMultipleAttempts = 0;
    for (int i = 0; i < enrollmentCount; i++) {
        if (!equalsIgnoreCase(enrollments[i].studentId, s->studentId)) continue;
        int subIdx = findSubjectIndexByCode(enrollments[i].subjectCode);
        const char *subName = (subIdx >= 0) ? subjects[subIdx].subjectName : "(Unknown)";
        int credits = (subIdx >= 0) ? subjects[subIdx].credits : DEFAULT_SUBJECT_CREDITS;

        int resIdx = findLatestResultIndex(s->studentId, enrollments[i].subjectCode);
        if (resIdx >= 0) {
            const ExamResult *r = &results[resIdx];
            if (r->attemptNo > 1) hasMultipleAttempts = 1;
            printf("%-9s | %-28.28s | %4d | %7.2f |   %c   | %5.2f | %4d | %-8s\n",
                   enrollments[i].subjectCode,
                   subName,
                   credits,
                   r->marks,
                   r->grade,
                   r->gradePoint,
                   r->attemptNo,
                   isPassingGrade(r->grade) ? "PASS" : "FAIL");
        } else {
            printf("%-9s | %-28.28s | %4d | %7s |   -   |   -   |   -  | %-8s\n",
                   enrollments[i].subjectCode,
                   subName,
                   credits,
                   "N/A",
                   "PENDING");
        }
    }

    printf("--------------------------------------------------------------------------------------\n");
    if (sum.gradedCount > 0) {
        printf("  Graded Subjects : %d / %d   |   Passed: %d   |   Failed: %d\n",
               sum.gradedCount, sum.enrolledCount, sum.passedCount, sum.failedCount);
        printf("  Total Marks     : %.2f / %.2f\n", sum.totalMarks, sum.gradedCount * 100.0);
        printf("  Average Marks   : %.2f%%\n", sum.averageMarks);
        printf("  GPA (4.0 Scale) : %.2f  (Credit-weighted across %d graded credits)\n",
               sum.gpa, sum.totalCreditsGraded);
        printf("  Overall Result  : %s", sum.failedCount == 0 ? "PASS" : "FAIL");
        if (sum.failedCount > 2) {
            printf("  *** WARNING: MORE THAN 2 FAILED SUBJECTS ***");
        }
        printf("\n");
    } else {
        printf("  No examination marks have been recorded for this student yet.\n");
    }
    printf("======================================================================================\n");

    if (hasMultipleAttempts) {
        printf("\nPrevious / Historical Examination Attempts:\n");
        printf("---------------------------------------------------------------------------\n");
        printf("%-9s | %-9s | %-4s | %-7s | %-5s | %-10s | %-6s\n",
               "ResultID", "Code", "Att#", "Marks", "Grade", "Exam Date", "Status");
        printf("---------------------------------------------------------------------------\n");
        for (int i = 0; i < resultCount; i++) {
            if (!equalsIgnoreCase(results[i].studentId, s->studentId)) continue;
            if (countAttemptsForStudentSubject(s->studentId, results[i].subjectCode) > 1) {
                printf("%-9s | %-9s | %4d | %7.2f |   %c   | %-10s | %-6s\n",
                       results[i].resultId,
                       results[i].subjectCode,
                       results[i].attemptNo,
                       results[i].marks,
                       results[i].grade,
                       results[i].examDate,
                       isPassingGrade(results[i].grade) ? "PASS" : "FAIL");
            }
        }
        printf("---------------------------------------------------------------------------\n");
    }
}

/* ============================================================================
 * 11. MAIN FUNCTIONAL OPERATIONS
 * ============================================================================ */

/* Menu 1: Register Student */
void registerStudent(void) {
    printf("\n--- REGISTER NEW STUDENT ---\n");

    if (studentCount >= MAX_STUDENTS) {
        printf("[Error] University student capacity (%d) has been reached!\n", MAX_STUDENTS);
        return;
    }

    Student s;
    memset(&s, 0, sizeof(s));

    /* Unique Student ID (custom or auto-generated) */
    while (1) {
        char suggested[20];
        snprintf(suggested, sizeof(suggested), "STU%03d", nextStudentSeq);
        char prompt[128];
        snprintf(prompt, sizeof(prompt),
                 "Enter Student ID (press Enter for auto '%s', or '0' to cancel): ",
                 suggested);

        char inputId[20];
        readValidatedCode(prompt, inputId, sizeof(inputId), 1);

        if (strcmp(inputId, "0") == 0) {
            printf("[Info] Student registration cancelled.\n");
            return;
        }
        if (inputId[0] == '\0') {
            generateNextStudentId(s.studentId, sizeof(s.studentId));
            printf("  -> Assigned Student ID: %s\n", s.studentId);
            break;
        }
        if (findStudentIndexById(inputId) != -1) {
            printf("[Error] Student ID '%s' already exists! Student IDs must be unique.\n", inputId);
            continue;
        }
        snprintf(s.studentId, sizeof(s.studentId), "%s", inputId);
        int seq = 0;
        if (sscanf(s.studentId, "STU%d", &seq) == 1 && seq >= nextStudentSeq) {
            nextStudentSeq = seq + 1;
        }
        break;
    }

    readValidatedString("Enter Full Name: ", s.name, sizeof(s.name), 1, 0);
    if (s.name[0] == '\0') return;

    displayDepartmentsMenu();
    int deptChoice = readIntInRange("Select Department (1-5): ", 1, NUM_DEPARTMENTS);
    if (deptChoice == -1) return;
    s.department = (Department)(deptChoice - 1);

    if (countStudentsInDepartment(s.department) >= DEPT_STUDENT_CAPACITY) {
        printf("[Error] Department '%s' has reached its maximum capacity of %d students!\n",
               departmentToStr(s.department), DEPT_STUDENT_CAPACITY);
        return;
    }

    displayCategoriesMenu();
    int catChoice = readIntInRange("Select Student Category (1-4): ", 1, NUM_STUDENT_CATEGORIES);
    if (catChoice == -1) return;
    s.category = (StudentCategory)(catChoice - 1);

    int year = readIntInRange("Enter Year of Study (1-4): ", 1, 4);
    if (year == -1) return;
    s.yearOfStudy = year;

    readValidatedPhone("Enter Phone Number: ", s.phone, sizeof(s.phone));
    if (s.phone[0] == '\0') return;

    readValidatedEmail("Enter Email Address: ", s.email, sizeof(s.email));
    if (s.email[0] == '\0') return;

    students[studentCount++] = s;
    saveStudents();

    printf("\n[Success] Student registered successfully!\n");
    printf("  Student ID       : %s\n", s.studentId);
    printf("  Name             : %s\n", s.name);
    printf("  Department       : %s (%d / %d)\n",
           departmentToStr(s.department),
           countStudentsInDepartment(s.department),
           DEPT_STUDENT_CAPACITY);
    printf("  Category         : %s (Fee: Rs. %.2f per subject)\n",
           studentCategoryToStr(s.category),
           getFeePerSubject(s.category));
}

/* Menu 2: Add Subject */
void addSubject(void) {
    printf("\n--- ADD NEW SUBJECT ---\n");

    if (subjectCount > 0) {
        printf("Currently Registered Subjects (%d):", subjectCount);
        displaySubjectsTable(NULL);
    }

    if (subjectCount >= MAX_SUBJECTS) {
        printf("[Error] Maximum subject catalog capacity (%d) reached!\n", MAX_SUBJECTS);
        return;
    }

    Subject sub;
    memset(&sub, 0, sizeof(sub));

    while (1) {
        char suggested[20];
        snprintf(suggested, sizeof(suggested), "SUB%03d", nextSubjectSeq);
        char prompt[128];
        snprintf(prompt, sizeof(prompt),
                 "Enter Subject Code (e.g., CS101; Enter for '%s', '0' to cancel): ",
                 suggested);

        char inputCode[20];
        readValidatedCode(prompt, inputCode, sizeof(inputCode), 1);

        if (strcmp(inputCode, "0") == 0) {
            printf("[Info] Add subject cancelled.\n");
            return;
        }
        if (inputCode[0] == '\0') {
            generateNextSubjectCode(sub.subjectCode, sizeof(sub.subjectCode));
            printf("  -> Assigned Subject Code: %s\n", sub.subjectCode);
            break;
        }
        if (findSubjectIndexByCode(inputCode) != -1) {
            printf("[Error] Subject Code '%s' already exists! Codes must be unique.\n", inputCode);
            continue;
        }
        snprintf(sub.subjectCode, sizeof(sub.subjectCode), "%s", inputCode);
        int seq = 0;
        if (sscanf(sub.subjectCode, "SUB%d", &seq) == 1 && seq >= nextSubjectSeq) {
            nextSubjectSeq = seq + 1;
        }
        break;
    }

    readValidatedString("Enter Subject Name: ", sub.subjectName, sizeof(sub.subjectName), 1, 0);
    if (sub.subjectName[0] == '\0') return;

    displayDepartmentsMenu();
    int deptChoice = readIntInRange("Select Offering Department (1-5): ", 1, NUM_DEPARTMENTS);
    if (deptChoice == -1) return;
    sub.department = (Department)(deptChoice - 1);

    int credits = readIntInRange("Enter Credit Value (1-6, standard is 3): ",
                                 MIN_SUBJECT_CREDITS, MAX_SUBJECT_CREDITS);
    if (credits == -1) return;
    sub.credits = credits;

    subjects[subjectCount++] = sub;
    saveSubjects();

    printf("\n[Success] Subject added successfully!\n");
    printf("  Code       : %s\n", sub.subjectCode);
    printf("  Name       : %s\n", sub.subjectName);
    printf("  Department : %s\n", departmentToStr(sub.department));
    printf("  Credits    : %d\n", sub.credits);
}

/* Menu 3: Enroll Student in a Subject */
void enrollStudent(void) {
    printf("\n--- ENROLL STUDENT IN SUBJECT ---\n");

    if (studentCount == 0) {
        printf("[Error] No students registered yet. Please register a student first.\n");
        return;
    }
    if (subjectCount == 0) {
        printf("[Error] No subjects available yet. Please add subjects first.\n");
        return;
    }
    if (enrollmentCount >= MAX_ENROLLMENTS) {
        printf("[Error] Maximum enrollment storage capacity reached!\n");
        return;
    }

    char studentId[20];
    readValidatedCode("Enter Student ID (or '0' to cancel): ", studentId, sizeof(studentId), 0);
    if (studentId[0] == '\0' || strcmp(studentId, "0") == 0) return;

    int sIdx = findStudentIndexById(studentId);
    if (sIdx == -1) {
        printf("[Error] Student with ID '%s' not found.\n", studentId);
        return;
    }

    const Student *s = &students[sIdx];
    int currentEnrolled = countStudentEnrollments(s->studentId);
    double feePerSubj = getFeePerSubject(s->category);

    printf("\nStudent    : %s (%s)\n", s->name, s->studentId);
    printf("Department : %s | Category: %s (Rs. %.2f / subject)\n",
           departmentToStr(s->department), studentCategoryToStr(s->category), feePerSubj);
    printf("Enrolled   : %d / %d subjects\n", currentEnrolled, MAX_SUBJECTS_PER_STUDENT);

    if (currentEnrolled >= MAX_SUBJECTS_PER_STUDENT) {
        printf("[Error] Enrollment limit reached! A student cannot enroll in more than %d subjects.\n",
               MAX_SUBJECTS_PER_STUDENT);
        return;
    }

    displaySubjectsTable(s->studentId);

    char subjectCode[20];
    readValidatedCode("Enter Subject Code to enroll (or '0' to cancel): ",
                      subjectCode, sizeof(subjectCode), 0);
    if (subjectCode[0] == '\0' || strcmp(subjectCode, "0") == 0) return;

    int subIdx = findSubjectIndexByCode(subjectCode);
    if (subIdx == -1) {
        printf("[Error] Subject with code '%s' not found.\n", subjectCode);
        return;
    }

    if (findEnrollmentIndex(s->studentId, subjects[subIdx].subjectCode) != -1) {
        printf("[Error] Duplicate enrollment! Student %s is already enrolled in %s (%s).\n",
               s->studentId, subjects[subIdx].subjectCode, subjects[subIdx].subjectName);
        return;
    }

    Enrollment e;
    memset(&e, 0, sizeof(e));
    generateNextEnrollmentId(e.enrollmentId, sizeof(e.enrollmentId));
    snprintf(e.studentId, sizeof(e.studentId), "%s", s->studentId);
    snprintf(e.subjectCode, sizeof(e.subjectCode), "%s", subjects[subIdx].subjectCode);
    getCurrentDateStr(e.enrollmentDate, sizeof(e.enrollmentDate));
    e.subjectFee = feePerSubj;

    enrollments[enrollmentCount++] = e;
    saveEnrollments();

    StudentAcademicSummary sum;
    computeStudentAcademicSummary(sIdx, &sum);

    printf("\n[Success] Enrollment completed!\n");
    printf("  Enrollment ID    : %s\n", e.enrollmentId);
    printf("  Student          : %s (%s)\n", s->name, s->studentId);
    printf("  Subject          : %s - %s (%d credits)\n",
           subjects[subIdx].subjectCode, subjects[subIdx].subjectName, subjects[subIdx].credits);
    printf("  Subject Fee      : Rs. %.2f\n", e.subjectFee);
    printf("  Enrolled Subjects: %d / %d\n", sum.enrolledCount, MAX_SUBJECTS_PER_STUDENT);
    printf("  Total Reg. Fee   : Rs. %.2f\n", sum.totalRegistrationFee);
}

/* Menu 4: Update Student Details */
void updateStudent(void) {
    printf("\n--- UPDATE STUDENT DETAILS ---\n");

    if (studentCount == 0) {
        printf("[Error] No students registered yet.\n");
        return;
    }

    char studentId[20];
    readValidatedCode("Enter Student ID to update (or '0' to cancel): ",
                      studentId, sizeof(studentId), 0);
    if (studentId[0] == '\0' || strcmp(studentId, "0") == 0) return;

    int sIdx = findStudentIndexById(studentId);
    if (sIdx == -1) {
        printf("[Error] Student with ID '%s' not found.\n", studentId);
        return;
    }

    Student *s = &students[sIdx];
    int modified = 0;
    int feesModified = 0;

    while (1) {
        printf("\nUpdating Student [%s]:\n", s->studentId);
        printf("  1. Full Name        : %s\n", s->name);
        printf("  2. Department       : %s\n", departmentToStr(s->department));
        printf("  3. Student Category : %s (Rs. %.2f / subject)\n",
               studentCategoryToStr(s->category), getFeePerSubject(s->category));
        printf("  4. Year of Study    : Year %d\n", s->yearOfStudy);
        printf("  5. Phone Number     : %s\n", s->phone);
        printf("  6. Email Address    : %s\n", s->email);
        printf("  7. Save & Return to Main Menu\n");

        int opt = readIntInRange("Select field to update (1-7): ", 1, 7);
        if (opt == -1 || opt == 7) break;

        switch (opt) {
            case 1:
                readValidatedString("Enter New Full Name: ", s->name, sizeof(s->name), 1, 0);
                modified = 1;
                printf("[Info] Name updated.\n");
                break;

            case 2: {
                displayDepartmentsMenu();
                int deptChoice = readIntInRange("Select New Department (1-5): ", 1, NUM_DEPARTMENTS);
                if (deptChoice == -1) break;
                Department newDept = (Department)(deptChoice - 1);
                if (newDept == s->department) {
                    printf("[Info] Student is already in %s.\n", departmentToStr(newDept));
                } else if (countStudentsInDepartment(newDept) >= DEPT_STUDENT_CAPACITY) {
                    printf("[Error] Target department '%s' is at full capacity (%d/%d)!\n",
                           departmentToStr(newDept), DEPT_STUDENT_CAPACITY, DEPT_STUDENT_CAPACITY);
                } else {
                    s->department = newDept;
                    modified = 1;
                    printf("[Info] Department updated to %s.\n", departmentToStr(newDept));
                }
                break;
            }

            case 3: {
                displayCategoriesMenu();
                int catChoice = readIntInRange("Select New Category (1-4): ",
                                               1, NUM_STUDENT_CATEGORIES);
                if (catChoice == -1) break;
                StudentCategory newCat = (StudentCategory)(catChoice - 1);
                if (newCat != s->category) {
                    s->category = newCat;
                    updateStudentEnrollmentFees(s->studentId, newCat);
                    modified = 1;
                    feesModified = 1;
                    printf("[Info] Category updated to %s (Rs. %.2f/subject). Existing enrollment fees recalculated.\n",
                           studentCategoryToStr(newCat), getFeePerSubject(newCat));
                } else {
                    printf("[Info] Category unchanged.\n");
                }
                break;
            }

            case 4: {
                int yr = readIntInRange("Enter New Year of Study (1-4): ", 1, 4);
                if (yr != -1) {
                    s->yearOfStudy = yr;
                    modified = 1;
                    printf("[Info] Year of study updated to Year %d.\n", yr);
                }
                break;
            }

            case 5:
                readValidatedPhone("Enter New Phone Number: ", s->phone, sizeof(s->phone));
                modified = 1;
                printf("[Info] Phone number updated.\n");
                break;

            case 6:
                readValidatedEmail("Enter New Email Address: ", s->email, sizeof(s->email));
                modified = 1;
                printf("[Info] Email updated.\n");
                break;
        }
    }

    if (modified) {
        saveStudents();
        if (feesModified) {
            saveEnrollments();
        }
        printf("\n[Success] Student record '%s' updated and saved to %s.\n",
               s->studentId, FILE_STUDENTS);
    } else {
        printf("\n[Info] No changes were made.\n");
    }
}

/* Menu 5: Enter Examination Marks */
void enterMarks(void) {
    printf("\n--- ENTER EXAMINATION MARKS ---\n");

    if (studentCount == 0 || enrollmentCount == 0) {
        printf("[Error] Ensure students are registered and enrolled in subjects first.\n");
        return;
    }
    if (resultCount >= MAX_RESULTS) {
        printf("[Error] Maximum examination result storage capacity reached!\n");
        return;
    }

    char studentId[20];
    readValidatedCode("Enter Student ID (or '0' to cancel): ", studentId, sizeof(studentId), 0);
    if (studentId[0] == '\0' || strcmp(studentId, "0") == 0) return;

    int sIdx = findStudentIndexById(studentId);
    if (sIdx == -1) {
        printf("[Error] Student with ID '%s' not found.\n", studentId);
        return;
    }

    const Student *s = &students[sIdx];
    int enrolledCnt = countStudentEnrollments(s->studentId);
    if (enrolledCnt == 0) {
        printf("[Error] Student %s (%s) is not enrolled in any subjects.\n", s->name, s->studentId);
        return;
    }

    printf("\nEnrolled Subjects for %s (%s):\n", s->name, s->studentId);
    printf("--------------------------------------------------------------------------\n");
    printf("%-10s | %-30s | %-10s | %-6s | %-5s\n",
           "Code", "Subject Name", "Last Marks", "Grade", "Att#");
    printf("--------------------------------------------------------------------------\n");
    for (int i = 0; i < enrollmentCount; i++) {
        if (!equalsIgnoreCase(enrollments[i].studentId, s->studentId)) continue;
        int subIdx = findSubjectIndexByCode(enrollments[i].subjectCode);
        int resIdx = findLatestResultIndex(s->studentId, enrollments[i].subjectCode);
        if (resIdx >= 0) {
            printf("%-10s | %-30.30s | %10.2f |   %c    | %5d\n",
                   enrollments[i].subjectCode,
                   subIdx >= 0 ? subjects[subIdx].subjectName : "(Unknown)",
                   results[resIdx].marks,
                   results[resIdx].grade,
                   results[resIdx].attemptNo);
        } else {
            printf("%-10s | %-30.30s | %10s |   -    |     0\n",
                   enrollments[i].subjectCode,
                   subIdx >= 0 ? subjects[subIdx].subjectName : "(Unknown)",
                   "Not Graded");
        }
    }
    printf("--------------------------------------------------------------------------\n");

    char subjectCode[20];
    readValidatedCode("Enter Subject Code to grade (or '0' to cancel): ",
                      subjectCode, sizeof(subjectCode), 0);
    if (subjectCode[0] == '\0' || strcmp(subjectCode, "0") == 0) return;

    if (findEnrollmentIndex(s->studentId, subjectCode) == -1) {
        printf("[Error] Student %s is NOT enrolled in subject '%s'!\n", s->studentId, subjectCode);
        return;
    }

    int prevIdx = findLatestResultIndex(s->studentId, subjectCode);
    int nextAttempt = 1;
    if (prevIdx >= 0) {
        printf("[Notice] Previous result exists: Marks = %.2f, Grade = %c (Attempt #%d on %s).\n",
               results[prevIdx].marks, results[prevIdx].grade,
               results[prevIdx].attemptNo, results[prevIdx].examDate);
        printf("         Previous results are preserved in %s.\n", FILE_RESULTS);
        int confirm = readIntInRange("Record a new attempt/re-sit result? (1 = Yes, 0 = Cancel): ", 0, 1);
        if (confirm != 1) {
            printf("[Info] Mark entry cancelled.\n");
            return;
        }
        nextAttempt = results[prevIdx].attemptNo + 1;
    }

    double marks = readDoubleInRange("Enter Examination Marks (0 - 100): ", 0.0, 100.0);
    if (marks < 0.0) return; /* EOF */

    ExamResult r;
    memset(&r, 0, sizeof(r));
    generateNextResultId(r.resultId, sizeof(r.resultId));
    snprintf(r.studentId, sizeof(r.studentId), "%s", s->studentId);
    snprintf(r.subjectCode, sizeof(r.subjectCode), "%s", subjectCode);
    r.marks = marks;
    r.grade = calculateGrade(marks);
    r.gradePoint = calculateGradePoint(r.grade);
    r.attemptNo = nextAttempt;
    getCurrentDateStr(r.examDate, sizeof(r.examDate));

    results[resultCount++] = r;
    appendResultRecord(&r);

    StudentAcademicSummary sum;
    computeStudentAcademicSummary(sIdx, &sum);

    printf("\n[Success] Examination marks recorded and appended to %s!\n", FILE_RESULTS);
    printf("  Result ID     : %s (Attempt #%d)\n", r.resultId, r.attemptNo);
    printf("  Student       : %s (%s)\n", s->name, s->studentId);
    printf("  Subject       : %s\n", r.subjectCode);
    printf("  Marks         : %.2f / 100.00\n", r.marks);
    printf("  Grade         : %c (Grade Point: %.2f) -> %s\n",
           r.grade, r.gradePoint, isPassingGrade(r.grade) ? "PASS" : "FAIL");
    printf("  Updated Stats : Total = %.2f | Avg = %.2f%% | GPA = %.2f | Failed Subjects = %d\n",
           sum.totalMarks, sum.averageMarks, sum.gpa, sum.failedCount);
}

/* Menu 6 Helper: Identify Failed Students (including >2 failed subjects highlight) */
void identifyFailedStudents(void) {
    printf("\n==========================================================================================\n");
    printf("                            FAILED STUDENTS REPORT                                        \n");
    printf("==========================================================================================\n");

    int totalFailedStudents = 0;
    int moreThanTwoFailed = 0;

    printf("%-9s | %-20s | %-18s | %-6s | %-6s | %-5s | %s\n",
           "Stu ID", "Name", "Department", "Failed", "Avg%", "GPA", "Failed Subjects");
    printf("------------------------------------------------------------------------------------------\n");

    for (int i = 0; i < studentCount; i++) {
        StudentAcademicSummary sum;
        computeStudentAcademicSummary(i, &sum);
        if (sum.failedCount <= 0) continue;

        totalFailedStudents++;
        if (sum.failedCount > 2) {
            moreThanTwoFailed++;
        }

        char failedList[160];
        failedList[0] = '\0';
        for (int e = 0; e < enrollmentCount; e++) {
            if (!equalsIgnoreCase(enrollments[e].studentId, students[i].studentId)) continue;
            int resIdx = findLatestResultIndex(students[i].studentId, enrollments[e].subjectCode);
            if (resIdx >= 0 && !isPassingGrade(results[resIdx].grade)) {
                char item[32];
                snprintf(item, sizeof(item), "%s(%.0f)",
                         enrollments[e].subjectCode, results[resIdx].marks);
                if (failedList[0] != '\0') {
                    strncat(failedList, ", ", sizeof(failedList) - strlen(failedList) - 1);
                }
                strncat(failedList, item, sizeof(failedList) - strlen(failedList) - 1);
            }
        }

        printf("%-9s | %-20.20s | %-18.18s | %3d/%-2d | %6.2f | %5.2f | %s%s\n",
               students[i].studentId,
               students[i].name,
               departmentToStr(students[i].department),
               sum.failedCount,
               sum.gradedCount,
               sum.averageMarks,
               sum.gpa,
               failedList,
               sum.failedCount > 2 ? " [>2 FAILS]" : "");
    }

    if (totalFailedStudents == 0) {
        printf("  No failed students found! All evaluated students have passed their subjects.\n");
    }

    printf("------------------------------------------------------------------------------------------\n");
    printf("  Total Students with >= 1 Failed Subject  : %d\n", totalFailedStudents);
    printf("  Students with > 2 Failed Subjects (>2 F) : %d\n", moreThanTwoFailed);
    printf("==========================================================================================\n");
}

/* Menu 6 Helper: View All Recorded Examination Results */
void viewAllResultsTable(void) {
    printf("\n===================================================================================\n");
    printf("                  ALL EXAMINATION RESULT RECORDS (%d entries)                      \n",
           resultCount);
    printf("===================================================================================\n");
    if (resultCount == 0) {
        printf("  No examination results recorded yet.\n");
        printf("===================================================================================\n");
        return;
    }

    printf("%-9s | %-9s | %-18s | %-8s | %-7s | %-5s | %-4s | %-10s | %-4s\n",
           "Res ID", "Stu ID", "Student Name", "Subj", "Marks", "Grade", "Att#", "Date", "Stat");
    printf("-----------------------------------------------------------------------------------\n");
    for (int i = 0; i < resultCount; i++) {
        int sIdx = findStudentIndexById(results[i].studentId);
        printf("%-9s | %-9s | %-18.18s | %-8s | %7.2f |   %c   | %4d | %-10s | %-4s\n",
               results[i].resultId,
               results[i].studentId,
               sIdx >= 0 ? students[sIdx].name : "(Unknown)",
               results[i].subjectCode,
               results[i].marks,
               results[i].grade,
               results[i].attemptNo,
               results[i].examDate,
               isPassingGrade(results[i].grade) ? "PASS" : "FAIL");
    }
    printf("===================================================================================\n");
}

/* Menu 6: View Results (Individual Transcript, Failed Students, All Records) */
void viewResultsMenu(void) {
    while (1) {
        printf("\n--- VIEW EXAMINATION RESULTS ---\n");
        printf("1. Display Individual Student Results (by Student ID)\n");
        printf("2. Identify Failed Students (and >2 Failed Subjects)\n");
        printf("3. View All Recorded Exam Results\n");
        printf("4. Back to Main Menu\n");

        int opt = readIntInRange("Select option (1-4): ", 1, 4);
        if (opt == -1 || opt == 4) return;

        switch (opt) {
            case 1: {
                if (studentCount == 0) {
                    printf("[Info] No students registered yet.\n");
                    break;
                }
                char studentId[20];
                readValidatedCode("Enter Student ID: ", studentId, sizeof(studentId), 0);
                if (studentId[0] == '\0') break;
                int sIdx = findStudentIndexById(studentId);
                if (sIdx == -1) {
                    printf("[Error] Student with ID '%s' not found.\n", studentId);
                } else {
                    displayStudentTranscript(sIdx);
                }
                break;
            }
            case 2:
                identifyFailedStudents();
                break;
            case 3:
                viewAllResultsTable();
                break;
        }
    }
}

/* Menu 7: Search Student */
void searchStudentMenu(void) {
    if (studentCount == 0) {
        printf("\n[Info] No students registered yet.\n");
        return;
    }

    while (1) {
        printf("\n--- SEARCH & VIEW STUDENTS ---\n");
        printf("1. Search Student by ID\n");
        printf("2. Search Student by Name\n");
        printf("3. List All Registered Students\n");
        printf("4. Back to Main Menu\n");

        int opt = readIntInRange("Select option (1-4): ", 1, 4);
        if (opt == -1 || opt == 4) return;

        switch (opt) {
            case 1: {
                char studentId[20];
                readValidatedCode("Enter Student ID: ", studentId, sizeof(studentId), 0);
                if (studentId[0] == '\0') break;
                int sIdx = findStudentIndexById(studentId);
                if (sIdx == -1) {
                    printf("[Error] No student found with ID '%s'.\n", studentId);
                } else {
                    displayStudentProfile(sIdx);
                }
                break;
            }
            case 2: {
                char query[60];
                readValidatedString("Enter Name (or partial name): ", query, sizeof(query), 1, 0);
                if (query[0] == '\0') break;

                int matches = 0;
                printf("\nMatching Students:\n");
                printf("----------------------------------------------------------------------------------------\n");
                printf("%-9s | %-22s | %-22s | %-13s | %-4s | %-6s\n",
                       "Stu ID", "Name", "Department", "Category", "Subj", "GPA");
                printf("----------------------------------------------------------------------------------------\n");
                for (int i = 0; i < studentCount; i++) {
                    if (containsIgnoreCase(students[i].name, query)) {
                        StudentAcademicSummary sum;
                        computeStudentAcademicSummary(i, &sum);
                        printf("%-9s | %-22.22s | %-22.22s | %-13s | %d/%d  | ",
                               students[i].studentId,
                               students[i].name,
                               departmentToStr(students[i].department),
                               studentCategoryToStr(students[i].category),
                               sum.enrolledCount,
                               MAX_SUBJECTS_PER_STUDENT);
                        if (sum.gradedCount > 0) {
                            printf("%6.2f\n", sum.gpa);
                        } else {
                            printf("  N/A \n");
                        }
                        matches++;
                    }
                }
                if (matches == 0) {
                    printf("  No students matched '%s'.\n", query);
                }
                printf("----------------------------------------------------------------------------------------\n");
                break;
            }
            case 3: {
                printf("\nAll Registered Students (%d / %d):\n", studentCount, MAX_STUDENTS);
                printf("---------------------------------------------------------------------------------------------------\n");
                printf("%-9s | %-20s | %-22s | %-13s | %-4s | %-4s | %-6s | %-10s\n",
                       "Stu ID", "Name", "Department", "Category", "Year", "Subj", "GPA", "Fees (Rs.)");
                printf("---------------------------------------------------------------------------------------------------\n");
                for (int i = 0; i < studentCount; i++) {
                    StudentAcademicSummary sum;
                    computeStudentAcademicSummary(i, &sum);
                    printf("%-9s | %-20.20s | %-22.22s | %-13s |   %d  | %d/%d  | ",
                           students[i].studentId,
                           students[i].name,
                           departmentToStr(students[i].department),
                           studentCategoryToStr(students[i].category),
                           students[i].yearOfStudy,
                           sum.enrolledCount,
                           MAX_SUBJECTS_PER_STUDENT);
                    if (sum.gradedCount > 0) {
                        printf("%6.2f | %10.2f\n", sum.gpa, sum.totalRegistrationFee);
                    } else {
                        printf("  N/A  | %10.2f\n", sum.totalRegistrationFee);
                    }
                }
                printf("---------------------------------------------------------------------------------------------------\n");
                break;
            }
        }
    }
}

/* Menu 8: View Department & University Academic Statistics */
void viewDepartmentStatistics(void) {
    int deptRegistered[NUM_DEPARTMENTS] = {0};
    int deptEvaluated[NUM_DEPARTMENTS] = {0};
    int deptPassed[NUM_DEPARTMENTS] = {0};
    int deptFailed[NUM_DEPARTMENTS] = {0};
    int deptMoreThanTwoFails[NUM_DEPARTMENTS] = {0};
    double deptAvgMarksSum[NUM_DEPARTMENTS] = {0.0};
    double deptGpaSum[NUM_DEPARTMENTS] = {0.0};
    double deptTotalFees[NUM_DEPARTMENTS] = {0.0};

    int catStudents[NUM_STUDENT_CATEGORIES] = {0};
    int catEnrollments[NUM_STUDENT_CATEGORIES] = {0};
    double catFees[NUM_STUDENT_CATEGORIES] = {0.0};

    int totalEvaluated = 0;
    int totalPassed = 0;
    int totalFailed = 0;
    int totalMoreThanTwoFails = 0;
    double grandTotalFees = 0.0;

    int bestStudentIdx = -1;
    StudentAcademicSummary bestSum;
    memset(&bestSum, 0, sizeof(bestSum));

    for (int i = 0; i < studentCount; i++) {
        Department d = students[i].department;
        StudentCategory c = students[i].category;
        StudentAcademicSummary sum;
        computeStudentAcademicSummary(i, &sum);

        deptRegistered[d]++;
        deptTotalFees[d] += sum.totalRegistrationFee;

        catStudents[c]++;
        catEnrollments[c] += sum.enrolledCount;
        catFees[c] += sum.totalRegistrationFee;
        grandTotalFees += sum.totalRegistrationFee;

        if (sum.gradedCount > 0) {
            totalEvaluated++;
            deptEvaluated[d]++;
            deptAvgMarksSum[d] += sum.averageMarks;
            deptGpaSum[d] += sum.gpa;

            if (sum.failedCount == 0) {
                totalPassed++;
                deptPassed[d]++;
            } else {
                totalFailed++;
                deptFailed[d]++;
            }

            if (sum.failedCount > 2) {
                totalMoreThanTwoFails++;
                deptMoreThanTwoFails[d]++;
            }

            if (bestStudentIdx == -1 ||
                compareStudentPerformance(i, &sum, bestStudentIdx, &bestSum) > 0) {
                bestStudentIdx = i;
                bestSum = sum;
            }
        }
    }

    /* Grade distribution across latest results of all active enrollments */
    int gradeCounts[5] = {0}; /* 0=A, 1=B, 2=C, 3=D, 4=F */
    int totalLatestGrades = 0;
    for (int e = 0; e < enrollmentCount; e++) {
        int rIdx = findLatestResultIndex(enrollments[e].studentId, enrollments[e].subjectCode);
        if (rIdx >= 0) {
            totalLatestGrades++;
            switch (results[rIdx].grade) {
                case 'A': gradeCounts[0]++; break;
                case 'B': gradeCounts[1]++; break;
                case 'C': gradeCounts[2]++; break;
                case 'D': gradeCounts[3]++; break;
                default:  gradeCounts[4]++; break;
            }
        }
    }

    printf("\n========================================================================================================\n");
    printf("                         UNIVERSITY ACADEMIC & DEPARTMENT STATISTICS                                    \n");
    printf("========================================================================================================\n");
    printf("  Grading Scale : A (85-100, 4.0) | B (70-84, 3.0) | C (55-69, 2.0) | D (40-54, 1.0) | F (0-39, 0.0)\n");
    printf("--------------------------------------------------------------------------------------------------------\n");
    printf("  Registered Students : %d / %d   |   Subjects: %d   |   Enrollments: %d   |   Exam Logs: %d\n",
           studentCount, MAX_STUDENTS, subjectCount, enrollmentCount, resultCount);
    printf("  Evaluated Students  : %d   |   Passed: %d   |   Failed: %d",
           totalEvaluated, totalPassed, totalFailed);
    if (totalEvaluated > 0) {
        printf("   |   Overall Pass Rate: %.2f%%\n", (totalPassed * 100.0) / totalEvaluated);
    } else {
        printf("   |   Overall Pass Rate: N/A\n");
    }
    printf("  Students with > 2 Failed Subjects : %d\n", totalMoreThanTwoFails);
    printf("  Total Registration Fees Collected : Rs. %.2f\n", grandTotalFees);
    if (bestStudentIdx >= 0) {
        printf("  Highest-Performing Student        : %s (%s) - %s | GPA: %.2f | Avg: %.2f%% | Total: %.2f\n",
               students[bestStudentIdx].name,
               students[bestStudentIdx].studentId,
               departmentToStr(students[bestStudentIdx].department),
               bestSum.gpa,
               bestSum.averageMarks,
               bestSum.totalMarks);
    } else {
        printf("  Highest-Performing Student        : N/A (no exam marks recorded yet)\n");
    }
    printf("========================================================================================================\n");

    printf("\nDepartment-wise Performance & Capacity:\n");
    printf("--------------------------------------------------------------------------------------------------------\n");
    printf("%-22s | %-7s | %-4s | %-4s | %-4s | %-4s | %-8s | %-6s | %-5s | %-12s\n",
           "Department", "Cap", "Eval", "Pass", "Fail", ">2F", "Pass %", "Avg%", "GPA", "Fees (Rs.)");
    printf("--------------------------------------------------------------------------------------------------------\n");
    for (int d = 0; d < NUM_DEPARTMENTS; d++) {
        char capStr[16];
        snprintf(capStr, sizeof(capStr), "%d/%d", deptRegistered[d], DEPT_STUDENT_CAPACITY);

        if (deptEvaluated[d] > 0) {
            double passPct = (deptPassed[d] * 100.0) / deptEvaluated[d];
            double avgM = deptAvgMarksSum[d] / deptEvaluated[d];
            double avgG = deptGpaSum[d] / deptEvaluated[d];
            printf("%-22s | %-7s | %4d | %4d | %4d | %4d | %7.2f%% | %6.2f | %5.2f | %12.2f\n",
                   departmentToStr((Department)d),
                   capStr,
                   deptEvaluated[d],
                   deptPassed[d],
                   deptFailed[d],
                   deptMoreThanTwoFails[d],
                   passPct,
                   avgM,
                   avgG,
                   deptTotalFees[d]);
        } else {
            printf("%-22s | %-7s | %4d | %4d | %4d | %4d | %8s | %6s | %5s | %12.2f\n",
                   departmentToStr((Department)d),
                   capStr,
                   0, 0, 0, 0, "N/A", "N/A", "N/A",
                   deptTotalFees[d]);
        }
    }
    printf("--------------------------------------------------------------------------------------------------------\n");

    printf("\nRegistration Fees by Student Category:\n");
    printf("----------------------------------------------------------------------------\n");
    printf("%-15s | %-14s | %-10s | %-12s | %-14s\n",
           "Category", "Fee/Subj (Rs.)", "Students", "Enrollments", "Total (Rs.)");
    printf("----------------------------------------------------------------------------\n");
    for (int c = 0; c < NUM_STUDENT_CATEGORIES; c++) {
        printf("%-15s | %14.2f | %10d | %12d | %14.2f\n",
               studentCategoryToStr((StudentCategory)c),
               getFeePerSubject((StudentCategory)c),
               catStudents[c],
               catEnrollments[c],
               catFees[c]);
    }
    printf("----------------------------------------------------------------------------\n");

    printf("\nGrade Distribution (Latest Exam Results: %d graded subject entries):\n", totalLatestGrades);
    const char gradeLabels[5] = {'A', 'B', 'C', 'D', 'F'};
    for (int g = 0; g < 5; g++) {
        double pct = (totalLatestGrades > 0) ? (gradeCounts[g] * 100.0 / totalLatestGrades) : 0.0;
        printf("  Grade %c : %3d (%5.1f%%)\n", gradeLabels[g], gradeCounts[g], pct);
    }
}

/* Menu 9: View Top Performing Students */
void viewTopStudents(void) {
    printf("\n==========================================================================================\n");
    printf("                          TOP PERFORMING STUDENTS REPORT                                  \n");
    printf("==========================================================================================\n");

    int evalIndices[MAX_STUDENTS];
    StudentAcademicSummary evalSummaries[MAX_STUDENTS];
    int evalCount = 0;

    for (int i = 0; i < studentCount; i++) {
        StudentAcademicSummary sum;
        computeStudentAcademicSummary(i, &sum);
        if (sum.gradedCount > 0) {
            evalIndices[evalCount] = i;
            evalSummaries[evalCount] = sum;
            evalCount++;
        }
    }

    if (evalCount == 0) {
        printf("  No examination results recorded yet. Enter marks first to rank students.\n");
        printf("==========================================================================================\n");
        return;
    }

    /* Sort evaluated students in descending order of performance */
    for (int i = 0; i < evalCount - 1; i++) {
        int bestPos = i;
        for (int j = i + 1; j < evalCount; j++) {
            if (compareStudentPerformance(evalIndices[j], &evalSummaries[j],
                                          evalIndices[bestPos], &evalSummaries[bestPos]) > 0) {
                bestPos = j;
            }
        }
        if (bestPos != i) {
            int tmpIdx = evalIndices[i];
            evalIndices[i] = evalIndices[bestPos];
            evalIndices[bestPos] = tmpIdx;

            StudentAcademicSummary tmpSum = evalSummaries[i];
            evalSummaries[i] = evalSummaries[bestPos];
            evalSummaries[bestPos] = tmpSum;
        }
    }

    /* Highlight #1 Highest-Performing Student */
    const Student *top = &students[evalIndices[0]];
    const StudentAcademicSummary *topSum = &evalSummaries[0];
    printf("\n  *** HIGHEST-PERFORMING STUDENT OVERALL ***\n");
    printf("  Name       : %s (%s)\n", top->name, top->studentId);
    printf("  Department : %s  |  Category: %s\n",
           departmentToStr(top->department), studentCategoryToStr(top->category));
    printf("  GPA        : %.2f / 4.00  |  Average: %.2f%%  |  Total Marks: %.2f / %.2f (%d subj)\n",
           topSum->gpa, topSum->averageMarks, topSum->totalMarks,
           topSum->gradedCount * 100.0, topSum->gradedCount);
    printf("------------------------------------------------------------------------------------------\n");

    printf("\nOverall Academic Leaderboard (Ranked by GPA, Average Marks, Total Marks):\n");
    printf("--------------------------------------------------------------------------------------------\n");
    printf("%-4s | %-9s | %-20s | %-22s | %-4s | %-7s | %-6s | %-5s | %-6s\n",
           "Rank", "Stu ID", "Name", "Department", "Subj", "Total", "Avg%", "GPA", "Status");
    printf("--------------------------------------------------------------------------------------------\n");
    for (int i = 0; i < evalCount; i++) {
        const Student *s = &students[evalIndices[i]];
        const StudentAcademicSummary *sum = &evalSummaries[i];
        printf("#%-3d | %-9s | %-20.20s | %-22.22s | %4d | %7.2f | %6.2f | %5.2f | %-6s\n",
               i + 1,
               s->studentId,
               s->name,
               departmentToStr(s->department),
               sum->gradedCount,
               sum->totalMarks,
               sum->averageMarks,
               sum->gpa,
               sum->failedCount == 0 ? "PASS" : "FAIL");
    }
    printf("--------------------------------------------------------------------------------------------\n");

    printf("\nTop Student per Department:\n");
    printf("------------------------------------------------------------------------------------------\n");
    printf("%-22s | %-9s | %-20s | %-6s | %-5s | %-7s\n",
           "Department", "Stu ID", "Top Student", "Avg%", "GPA", "Total");
    printf("------------------------------------------------------------------------------------------\n");
    for (int d = 0; d < NUM_DEPARTMENTS; d++) {
        int found = 0;
        for (int i = 0; i < evalCount; i++) {
            if (students[evalIndices[i]].department == (Department)d) {
                const Student *s = &students[evalIndices[i]];
                const StudentAcademicSummary *sum = &evalSummaries[i];
                printf("%-22s | %-9s | %-20.20s | %6.2f | %5.2f | %7.2f\n",
                       departmentToStr((Department)d),
                       s->studentId,
                       s->name,
                       sum->averageMarks,
                       sum->gpa,
                       sum->totalMarks);
                found = 1;
                break; /* Already sorted in descending order */
            }
        }
        if (!found) {
            printf("%-22s | %-9s | %-20s | %-6s | %-5s | %-7s\n",
                   departmentToStr((Department)d), "-", "(No graded students)", "N/A", "N/A", "N/A");
        }
    }
    printf("------------------------------------------------------------------------------------------\n");
}

void displayMainMenu(void) {
    printf("\nUNIVERSITY MANAGEMENT SYSTEM\n");
    printf("============================\n\n");
    printf("1. Register Student\n");
    printf("2. Add Subject\n");
    printf("3. Enroll Student\n");
    printf("4. Update Student\n");
    printf("5. Enter Marks\n");
    printf("6. View Results\n");
    printf("7. Search Student\n");
    printf("8. View Department Statistics\n");
    printf("9. View Top Students\n");
    printf("10. Exit\n");
}

/* ============================================================================
 * 12. MAIN FUNCTION
 * ============================================================================ */

int main(void) {
    loadAllData();

    printf("=================================================================\n");
    printf("     WELCOME TO UNIVERSITY STUDENT & EXAMINATION MANAGEMENT      \n");
    printf("=================================================================\n");
    printf("Restored Data -> Students: %d | Subjects: %d | Enrollments: %d | Results: %d\n",
           studentCount, subjectCount, enrollmentCount, resultCount);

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
            case 1:  registerStudent();          break;
            case 2:  addSubject();               break;
            case 3:  enrollStudent();            break;
            case 4:  updateStudent();            break;
            case 5:  enterMarks();               break;
            case 6:  viewResultsMenu();          break;
            case 7:  searchStudentMenu();        break;
            case 8:  viewDepartmentStatistics(); break;
            case 9:  viewTopStudents();          break;
            case 10:
                saveAllStateData();
                printf("\n[Success] All records saved safely.\n");
                printf("          State files  : %s, %s, %s\n",
                       FILE_STUDENTS, FILE_SUBJECTS, FILE_ENROLLMENTS);
                printf("          History file : %s\n", FILE_RESULTS);
                printf("Goodbye!\n");
                break;
        }
    } while (choice != 10);

    return 0;
}
