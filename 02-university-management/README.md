# University Student Registration and Academic Results System

> **Source:** [university_management.c](./university_management.c) (2,395 lines) · **Tutorial:** [TUTORIAL.md](./TUTORIAL.md) · **Monorepo Index:** [C-Lab](../README.md)

A standalone C11 console application for managing university student registrations, department capacities, subject catalogs, course enrollments, assessment marks, GPA calculation, academic standings, and multi-file text persistence.

---

## Scenario

A five-faculty university registrar office manages student intake across Information Technology, Computer Science, Software Engineering, Business Management, and Engineering, each capped at 100 students. Tuition per subject varies by student category (Local, International, Scholarship, Part-time), and students may enroll in up to six subjects per term. The registrar needs a reliable console system to enforce department and enrollment caps, record course marks (including retake attempts without overwriting prior records), compute credit-weighted GPAs, flag at-risk students with more than two failed subjects, and produce department-level academic performance reports.

---

## User Stories

- **As a Registrar Officer**, I want to register and update students while enforcing unique Student IDs and the 100-student department cap, so that faculty enrollment quotas are never exceeded.
- **As an Academic Advisor**, I want to enroll students in up to six unique subjects and calculate category-based subject fees automatically, so that course loads and fee assessments stay accurate.
- **As a Lecturer**, I want to record assessment marks (`0–100`) and preserve every retake attempt in an append-only history, so that transcripts accurately reflect both latest GPA standings and full attempt history.
- **As a Faculty Dean**, I want to view department pass percentages, top-performing students, and students with more than two failed subjects, so that I can recognize top achievers and intervene early for struggling students.

---

## System Configuration

### Departments (100 Student Capacity Each — 500 Max Students)

- Information Technology
- Computer Science
- Software Engineering
- Business Management
- Engineering

### Student Categories & Registration Fees

| Student Category | Fee per Subject (Rs.) |
| :--- | :---: |
| Local | 5,000.00 |
| International | 15,000.00 |
| Scholarship | 0.00 |
| Part-time | 7,000.00 |

### Grading & Grade-Point Scale

| Marks Range | Letter Grade | Grade Point | Status |
| :---: | :---: | :---: | :---: |
| 85–100 | `A` | 4.0 | Pass |
| 70–84 | `B` | 3.0 | Pass |
| 55–69 | `C` | 2.0 | Pass |
| 40–54 | `D` | 1.0 | Pass |
| 0–39 | `F` | 0.0 | Fail |

---

## Main Menu & Operations

```text
UNIVERSITY MANAGEMENT SYSTEM
============================

1. Register Student
2. Add Subject
3. Enroll Student
4. Update Student
5. Enter Marks
6. View Results
7. Search Student
8. View Department Statistics
9. View Top Students
10. Exit
```

- **Register Student / Update Student:** Creates or edits student profiles (name, department with capacity enforcement, category, academic year, phone, email) with unique ID validation.
- **Add Subject:** Registers subjects with unique subject code, title, department, and credit weight (`1–6`, default `3`).
- **Enroll Student:** Enrolls a student in a subject (up to 6 subjects max), computes the category-based subject fee, and records the enrollment.
- **Enter Marks:** Records assessment marks (`0–100`), automatically computes grade and grade point, and tracks attempt numbers (`AttemptNo`) so retakes preserve historical records.
- **View Results:** Displays individual student transcripts (subject marks, grades, total, average, credit-weighted GPA, pass/fail status) as well as failed-student listings and students with more than 2 failed subjects.
- **Search Student:** Looks up a student by ID and prints profile, enrolled subjects, total registration fees, and academic summary.
- **View Department Statistics & Top Students:** Computes department-wise enrollment, pass percentages, highest-performing student rankings, and at-risk counts (`> 2` failed subjects).

---

## Business Rules

- **Unique Identifiers:** Student IDs and Subject Codes must be unique.
- **Department Capacity Cap:** Each of the 5 departments holds at most **100 students**.
- **Enrollment Restrictions:** A student cannot enroll in the same subject twice and cannot exceed **6 enrolled subjects**.
- **Marks Validation:** Marks must be between `0` and `100` (pass threshold: `40.0`), and the student must be enrolled in the subject.
- **Historical Result Preservation:** Re-entering marks creates a new attempt record in `results.txt` rather than erasing previous attempts.

---

## Data Models

- **Enums:** `Department`, `StudentCategory`
- **Structs:** `Student`, `Subject`, `Enrollment`, `CourseResult`, `StudentAcademicSummary`

---

## Data Persistence & File Formats

| File | Update Strategy | Record Schema |
| :--- | :--- | :--- |
| `students.txt` | Atomic rewrite (`.tmp` → `rename`) | `StudentID\|Name\|Department\|Category\|Year\|Phone\|Email` |
| `subjects.txt` | Atomic rewrite (`.tmp` → `rename`) | `SubjectCode\|SubjectName\|Department\|Credits` |
| `enrollments.txt` | Atomic rewrite (`.tmp` → `rename`) | `EnrollmentID\|StudentID\|SubjectCode\|EnrollmentDate\|SubjectFee` |
| `results.txt` | **Append-only** (`"a"` mode) | `ResultID\|StudentID\|SubjectCode\|Marks\|Grade\|GradePoint\|AttemptNo\|ResultDate\|Status` |

---

## Build & Run

### Windows (PowerShell + MinGW GCC)

```powershell
cd 02-university-management
gcc -Wall -Wextra -Wpedantic -std=c11 -o university_management.exe university_management.c
.\university_management.exe
```

### Linux / macOS (GCC)

```bash
cd 02-university-management
gcc -Wall -Wextra -Wpedantic -std=c11 -o university_management university_management.c
./university_management
```

---

## Verification Checklist

1. Register students across multiple departments and categories; confirm duplicate ID rejection.
2. Add subjects and test duplicate-enrollment rejection as well as the 6-subject limit.
3. Enter valid and out-of-range marks (`< 0` or `> 100`) and verify letter grades (`A–F`) and GPA calculations.
4. Check Department Statistics (pass percentage, students with `> 2` failures) and Top Students.
5. Restart the program and verify students, enrollments, and all course result attempts restore cleanly.

---

## Further Reading

- **[TUTORIAL.md](./TUTORIAL.md)** — Full step-by-step code walkthrough covering academic summaries, GPA computation, and architecture Q&A.
- **[PRACTICE_GUIDE.md](../PRACTICE_GUIDE.md)** — Shared C architecture patterns and file-handling reference across the monorepo.
