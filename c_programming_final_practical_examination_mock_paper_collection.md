# C Programming – Final Practical Examination Mock Paper Collection

## 10 Complete Model Examination Papers: Console-Based Management Systems in C

* **Scope:** 10 different real-world scenarios (Advanced Practical)
* **Core Focus:** Structures (`struct`), business rules, data validation, statistics, and text file persistence
* **Purpose:** Prepare for a final practical assessment similar to the Car Park Management System assignment, covering programming, problem analysis, data structures, business rules, persistence, statistics, and viva defense.
* **Suggested Examination Duration:** 3 hours per paper
* **Suggested Total Marks:** 100 marks per paper
* **Programming Language:** C
* **Submission Requirements:** Complete source code (`.c`), text data files (`.txt`), and a report containing screenshots of program execution.

---

## General Examination Instructions (Apply to All 10 Papers)

1. Develop a menu-driven, console-based application.
2. Use structures (`struct`) to represent the main entities.
3. Use arrays of structures to manage records.
4. Implement each major operation using separate functions.
5. Validate all user inputs.
6. Use text files to permanently store the data.
7. Restore saved data when the application starts.
8. Save updated data when the application exits.
9. Display meaningful error and success messages.
10. Maintain accurate statistics throughout program execution.

> **File Handling Requirement:** Every paper must support adding, updating, and retrieving records from text files. Simply saving data at exit is not enough if the scenario requires historical records. Use separate files for current records and transaction history where appropriate.

---

## Paper 01 – Hotel Reservation and Room Management System

* **Marks:** 100 | **Difficulty:** Medium–Hard

### Scenario
A hotel requires a computerized system to manage room reservations, customer details, room allocation, check-in, check-out, and payments.

### Part A – System Requirements (20 marks)

**Room Categories & Capacities:**

| Room Category | Maximum Rooms | Rate per Night (Rs.) |
| :--- | :---: | :---: |
| Standard | 40 | 5,000 |
| Deluxe | 30 | 8,000 |
| Executive | 20 | 12,000 |
| Suite | 10 | 20,000 |

**Customer Categories, Priority & Discounts:**
* **Categories:** VIP, Corporate, Registered, Guest
* **Priority Order:** `VIP > Corporate > Registered > Guest`
* **Discounts:**
  * VIP – 25%
  * Corporate – 15%
  * Registered – 10%
  * Guest – 0%

### Part B – Functional Requirements (35 marks)
Develop the following operations:
1. Register a new customer.
2. Check room availability.
3. Reserve a room.
4. Cancel a reservation.
5. Check-in a customer.
6. Check-out a customer.
7. Search reservations using reservation ID.
8. Display customer reservation history.

**Business Rules:**
* A room cannot be allocated to two customers during overlapping dates.
* VIP customers receive priority when rooms are limited.
* A customer cannot make more than three active reservations.
* A cancellation within 24 hours of check-in incurs a 10% cancellation fee.

### Part C – Billing and Statistics (20 marks)
* **Calculate:** Total nights stayed, room charge, discount, cancellation fee (where applicable), and final payable amount.
* **Display:** Total rooms, occupied rooms, available rooms, reserved rooms, total revenue, and number of reservations by customer category.

### Part D – File Handling (15 marks)

| File | Purpose |
| :--- | :--- |
| `customers.txt` | Customer details |
| `rooms.txt` | Room information |
| `reservations.txt` | Current reservations |
| `payments.txt` | Payment history |

**Requirements:**
* Load all saved information at startup.
* Append payment records after successful checkout.
* Update reservation information after cancellation or checkout.
* Preserve historical payment records.

### Part E – Testing and Documentation (10 marks)
Submit screenshots showing: customer registration, successful reservation, room availability, checkout and bill, statistics, and data restoration after restarting the program.

### Main Menu
```text
HOTEL MANAGEMENT SYSTEM
=======================

1. Register Customer
2. Check Room Availability
3. Make Reservation
4. Cancel Reservation
5. Check-in Customer
6. Check-out Customer
7. Search Reservation
8. View Room Statistics
9. View Revenue Report
10. Exit
```

---

## Paper 02 – Hospital Patient and Appointment Management System

* **Marks:** 100 | **Difficulty:** Hard

### Scenario
A private hospital requires a system to manage patient registrations, doctor appointments, treatment records, and billing.

### Part A – Hospital Configuration (20 marks)

**Departments, Capacities & Consultation Charges:**

| Department | Daily Appointment Capacity | Consultation Fee (Rs.) |
| :--- | :---: | :---: |
| General Medicine | 20 | 1,500 |
| Pediatrics | 15 | 2,000 |
| Cardiology | 10 | 3,500 |
| Dental | 12 | 2,500 |
| Orthopedics | 10 | 3,000 |

**Patient Categories, Priority & Discounts:**
* **Categories:** Emergency, VIP, Staff, Regular
* **Priority Order:** `Emergency > VIP > Staff > Regular`
* **Discounts:**
  * Emergency – 0%
  * VIP – 20%
  * Staff – 30%
  * Regular – 5%

### Part B – Functional Requirements (35 marks)
1. Register a patient.
2. Register doctors.
3. View available doctors.
4. Book an appointment.
5. Cancel an appointment.
6. Reschedule an appointment.
7. Record treatment completion.
8. Search patient history.

**Business Rules:**
* One doctor cannot have two appointments at the same time.
* Emergency appointments receive priority.
* A patient cannot book two appointments at the same time.
* A doctor cannot exceed the daily appointment capacity.

### Part C – Billing and Statistics (20 marks)
* **Generate Bills:** Include consultation charges, treatment charges, and applicable discounts.
* **Display:** Total registered patients, total doctors, daily appointments, cancelled appointments, department-wise patient counts, and total daily revenue.

### Part D – File Handling (15 marks)

| File | Purpose |
| :--- | :--- |
| `patients.txt` | Patient information |
| `doctors.txt` | Doctor information |
| `appointments.txt` | Appointment records |
| `treatments.txt` | Treatment records |
| `hospital_bills.txt` | Billing history |

Load, append, and update the appropriate records. Preserve completed appointment history.

### Part E – Testing (10 marks)
Demonstrate an emergency booking, appointment conflict prevention, cancellation, treatment completion, billing, and data restoration.

### Main Menu
```text
HOSPITAL MANAGEMENT SYSTEM
==========================

1. Register Patient
2. Register Doctor
3. View Doctors
4. Book Appointment
5. Cancel Appointment
6. Reschedule Appointment
7. Complete Treatment
8. Search Patient
9. View Statistics
10. Exit
```

---

## Paper 03 – University Student Registration and Examination System

* **Marks:** 100 | **Difficulty:** Medium–Hard

### Scenario
A university wants to automate student registration, course enrollment, examination marks, and academic reports.

### Part A – System Configuration (20 marks)
* **Departments (100 student capacity each):**
  * Information Technology
  * Computer Science
  * Software Engineering
  * Business Management
  * Engineering
* **Maximum Subjects per Student:** 6

**Student Categories & Registration Fees:**

| Student Category | Fee per Subject (Rs.) |
| :--- | :---: |
| Local | 5,000 |
| International | 15,000 |
| Scholarship | 0 |
| Part-time | 7,000 |

### Part B – Functional Requirements (35 marks)
1. Register students.
2. Add subjects.
3. Enroll students in subjects.
4. Update student details.
5. Enter examination marks.
6. Search students by ID.
7. Display individual results.
8. Identify students who have failed.

**Business Rules:**
* Student IDs must be unique.
* A student cannot enroll in the same subject twice.
* A student cannot enroll in more than six subjects.
* Marks must be between 0 and 100.

### Part C – Academic Statistics (20 marks)

**Grading Scale:**

| Marks | Grade |
| :---: | :---: |
| 85–100 | A |
| 70–84 | B |
| 55–69 | C |
| 40–54 | D |
| 0–39 | F |

**Calculate:**
* Total marks and average marks.
* GPA using a defined grade-point scale.
* Department pass percentage.
* Highest-performing student.
* Number of students with more than two failed subjects.

### Part D – File Handling (15 marks)

| File | Purpose |
| :--- | :--- |
| `students.txt` | Student records |
| `subjects.txt` | Subject details |
| `enrollments.txt` | Course enrollments |
| `results.txt` | Examination results |

The system must restore all records when reopened and preserve previously entered examination results.

### Part E – Testing (10 marks)
Demonstrate registration, enrollment restrictions, mark entry, grade calculation, result search, and file restoration.

### Main Menu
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

---

## Paper 04 – Supermarket Inventory and Billing System

* **Marks:** 100 | **Difficulty:** Medium–Hard

### Scenario
Develop a supermarket management application to handle product stock, purchases, discounts, and daily sales.

### Part A – System Configuration (20 marks)

**Product Categories & Capacities:**

| Category | Maximum Products |
| :--- | :---: |
| Food | 100 |
| Beverages | 75 |
| Electronics | 50 |
| Clothing | 60 |
| Household | 80 |

**Customer Types & Discounts:**
* Gold – 15%
* Silver – 10%
* Regular – 0%
* Employee – 20%

### Part B – Functional Requirements (35 marks)
1. Add products.
2. Update product details.
3. Remove products.
4. Search products.
5. Restock products.
6. Process customer purchases.
7. Generate invoices.
8. View purchase history.

**Business Rules:**
* Product IDs must be unique.
* Negative prices and quantities are not accepted.
* Stock cannot become negative.
* Low stock must be indicated when quantity is below 10.
* A purchase must reduce inventory immediately.

### Part C – Billing and Statistics (20 marks)
* **Calculate:** Subtotal, customer discount, final amount, total daily revenue, total units sold, most popular product, and low-stock products.

### Part D – File Handling (15 marks)

| File | Purpose |
| :--- | :--- |
| `products.txt` | Product details |
| `customers.txt` | Customer details |
| `sales.txt` | Sales transactions |
| `sales_items.txt` | Individual items per invoice |

Support loading, updating, and appending records. Do not overwrite sales history when saving the latest inventory.

### Part E – Testing (10 marks)
Demonstrate product registration, restocking, purchasing, invoice generation, insufficient stock validation, and file restoration.

### Main Menu
```text
SUPERMARKET MANAGEMENT SYSTEM
=============================

1. Add Product
2. Update Product
3. Delete Product
4. Search Product
5. Restock Product
6. Make Purchase
7. Generate Invoice
8. View Inventory
9. View Sales Statistics
10. Exit
```

---

## Paper 05 – Vehicle Rental Management System

* **Marks:** 100 | **Difficulty:** Hard

### Scenario
A vehicle rental company needs to manage vehicles, customers, reservations, rental operations, returns, and payments.

### Part A – Vehicle Configuration (20 marks)

**Vehicle Types, Capacities & Daily Charges:**

| Vehicle Type | Capacity | Daily Fee (Rs.) |
| :--- | :---: | :---: |
| Motorcycle | 30 | 2,000 |
| Car | 50 | 5,000 |
| SUV | 25 | 8,000 |
| Van | 20 | 10,000 |
| Bus | 10 | 15,000 |

**Customer Types & Discounts:**
* Premium – 20%
* Corporate – 15%
* Registered – 10%
* Guest – 0%

### Part B – Functional Requirements (35 marks)
1. Register vehicles.
2. Register customers.
3. Check availability.
4. Reserve vehicles.
5. Cancel reservations.
6. Rent vehicles.
7. Return vehicles.
8. Register maintenance.

**Business Rules:**
* A rented vehicle cannot be reserved.
* A vehicle under maintenance cannot be rented.
* A vehicle cannot have overlapping reservations.
* Rental periods must be valid.
* Late returns incur Rs. 500 per hour.

### Part C – Calculations and Statistics (20 marks)
* **Calculate:** Rental duration, base charges, discounts, late charges, and final payment.
* **Display:** Available vehicles, rented vehicles, vehicles under maintenance, total revenue, and vehicle-type-wise rental statistics.

### Part D – File Handling (15 marks)

| File | Purpose |
| :--- | :--- |
| `vehicles.txt` | Vehicle records |
| `customers.txt` | Customer records |
| `rentals.txt` | Active rental records |
| `rental_history.txt` | Completed rental records |
| `maintenance.txt` | Maintenance history |

### Part E – Testing (10 marks)
Demonstrate vehicle reservation, rental, return, maintenance restriction, late fee calculation, and restoration.

### Main Menu
```text
VEHICLE RENTAL SYSTEM
=====================

1. Register Vehicle
2. Register Customer
3. Check Availability
4. Reserve Vehicle
5. Cancel Reservation
6. Rent Vehicle
7. Return Vehicle
8. Register Maintenance
9. View Statistics
10. Exit
```

---

## Paper 06 – Bank Account and Transaction Management System

* **Marks:** 100 | **Difficulty:** Hard

### Scenario
A bank requires a computerized application to manage customer accounts, deposits, withdrawals, fund transfers, and transaction history.

### Part A – System Configuration (20 marks)

**Account Types, Minimum Balances, Limits & Interest Rates:**

| Account Type | Minimum Balance | Maximum Daily Withdrawal | Annual Interest Rate |
| :--- | :---: | :---: | :---: |
| Savings | Rs. 1,000 | Rs. 50,000 | 4% |
| Current | Rs. 5,000 | Rs. 100,000 | 1% |
| Fixed Deposit | Rs. 10,000 | Not allowed before maturity | 8% |

**Customer Types:**
* Premium
* Regular
* Senior Citizen *(receives an additional +1% annual interest)*

### Part B – Functional Requirements (35 marks)
1. Create a new account.
2. Register customers.
3. Deposit money.
4. Withdraw money.
5. Transfer money between accounts.
6. Check account balance.
7. Search accounts.
8. Display transaction history.
9. Close an account.

**Business Rules:**
* Account numbers must be unique.
* Deposits must be greater than zero.
* Withdrawals cannot exceed the available balance or daily limit.
* The minimum balance must be maintained.
* Both accounts must be updated during a successful transfer.
* Fixed deposits cannot be withdrawn before maturity.

### Part C – Calculations and Statistics (20 marks)
* **Calculate:** Current account balance, annual interest, total deposits, total withdrawals, total bank balance, number of accounts by type, and total transactions.
* Generate transaction receipts.

### Part D – File Handling (15 marks)

| File | Purpose |
| :--- | :--- |
| `customers.txt` | Customer details |
| `accounts.txt` | Account details |
| `transactions.txt` | Transaction history |
| `fixed_deposits.txt` | Fixed deposit details |

**Important Requirements:**
* Restore account balances at startup.
* Append each transaction to the transaction history.
* Update account balances after deposits, withdrawals, and transfers.
* Ensure transfers are not partially recorded if the operation fails.

### Part E – Testing (10 marks)
Demonstrate account creation, deposit, withdrawal, transfer, insufficient balance validation, interest calculation, and restoration.

### Main Menu
```text
BANK MANAGEMENT SYSTEM
======================

1. Create Account
2. Deposit Money
3. Withdraw Money
4. Transfer Money
5. Check Balance
6. Search Account
7. View Transaction History
8. Calculate Interest
9. View Bank Statistics
10. Exit
```

---

## Paper 07 – Railway Ticket Reservation System

* **Marks:** 100 | **Difficulty:** Hard

### Scenario
A railway company wants to automate train schedules, passenger reservations, seat allocation, cancellations, and ticket payments.

### Part A – System Configuration (20 marks)

**Train Categories, Capacities & Ticket Prices:**

| Train Type | Seat Capacity | Ticket Price (Rs.) |
| :--- | :---: | :---: |
| Express | 100 | 1,500 |
| Intercity | 150 | 2,000 |
| Normal | 200 | 800 |
| Night Mail | 120 | 1,200 |
| Luxury | 80 | 3,000 |

**Passenger Categories, Priority & Discounts:**
* **Categories:** Disabled, VIP, Senior Citizen, Regular, Student
* **Priority Order:** `Disabled > VIP > Senior Citizen > Regular > Student`
* **Discounts:**
  * Disabled – 50%
  * VIP – 25%
  * Senior Citizen – 20%
  * Regular – 0%
  * Student – 10%

### Part B – Functional Requirements (35 marks)
1. Register passengers.
2. Add train schedules.
3. Search trains by source and destination.
4. Check seat availability.
5. Reserve tickets.
6. Cancel tickets.
7. Allocate seats.
8. Print tickets.
9. Search reservations.

**Business Rules:**
* A seat cannot be reserved twice for the same train journey.
* Each train has a fixed seat capacity.
* Disabled passengers must receive priority seating.
* If all seats are occupied, maintain a waiting list.
* Cancelled seats should be made available again.
* A passenger cannot reserve the same journey twice.

### Part C – Calculations and Statistics (20 marks)
* **Calculate:** Ticket charges, discounts, total payable amount, available seats, occupied seats, waiting-list passengers, daily revenue, and train-wise passenger statistics.

### Part D – File Handling (15 marks)

| File | Purpose |
| :--- | :--- |
| `passengers.txt` | Passenger details |
| `trains.txt` | Train information |
| `schedules.txt` | Journey schedules |
| `tickets.txt` | Active reservations |
| `ticket_history.txt` | Cancelled and completed tickets |

Implement file loading, updating, and historical record preservation.

### Part E – Testing (10 marks)
Demonstrate ticket booking, duplicate-seat prevention, waiting-list allocation, cancellation, priority seating, and data restoration.

### Main Menu
```text
RAILWAY RESERVATION SYSTEM
==========================

1. Register Passenger
2. Add Train
3. Search Trains
4. Check Seat Availability
5. Reserve Ticket
6. Cancel Ticket
7. View Ticket
8. View Waiting List
9. View Revenue Statistics
10. Exit
```

---

## Paper 08 – Parking Lot and Vehicle Wash Management System

* **Marks:** 100 | **Difficulty:** Hard

### Scenario
A vehicle service centre wants a computerized system to manage parking spaces and vehicle washing appointments. *(This paper deliberately combines two interconnected subsystems to test multi-operation management in one application.)*

### Part A – System Configuration (20 marks)

**Parking Capacities & Hourly Rates:**

| Vehicle Type | Capacity | First Hour Fee (Rs.) | Additional Hourly Charge (Rs.) |
| :--- | :---: | :---: | :---: |
| Motorcycle | 50 | 20 | 30 |
| Three-wheeler | 30 | 30 | 40 |
| Car | 60 | 40 | 50 |
| Van | 20 | 50 | 60 |
| Bus | 10 | 80 | 100 |

**Customer Categories, Priority & Discounts:**
* **Categories:** Disabled, VIP, Staff, Registered, Guest
* **Priority Order:** `Disabled > VIP > Staff > Registered > Guest`
* **Discounts:**
  * Disabled – 60%
  * VIP – 50%
  * Staff – 30%
  * Registered – 10%
  * Guest – 0%

### Part B – Functional Requirements (35 marks)

**Parking Operations:**
1. Enter vehicle.
2. Exit vehicle.
3. Check parking availability.
4. Display parking layout.
5. Search vehicle.
6. Generate parking bill.

**Vehicle Washing Operations:**
1. Register washing appointment.
2. Select washing type.
3. Cancel washing appointment.
4. Complete washing service.
5. Generate washing bill.

**Washing Services & Pricing:**

| Service | Price (Rs.) |
| :--- | :---: |
| Basic Wash | 500 |
| Full Wash | 1,000 |
| Premium Wash | 1,500 |
| Interior Cleaning | 2,000 |

**Business Rules:**
* No duplicate active vehicle numbers.
* No vehicle can occupy more than one slot.
* Parking capacity must never be exceeded.
* A washing appointment must have an available service slot.
* Completed services must be recorded.

### Part C – Calculations and Statistics (20 marks)
* **Display:** Allocated and available parking slots, vehicle-type statistics, customer-type statistics, total parking income, total washing income, and most frequently used washing service.

### Part D – File Handling (15 marks)

| File | Purpose |
| :--- | :--- |
| `parking.txt` | Current parked vehicles |
| `parking_history.txt` | Previous parking records |
| `washing.txt` | Washing appointments |
| `washing_history.txt` | Completed washing records |
| `payments.txt` | All payment details |

### Part E – Testing (10 marks)
Demonstrate parking allocation, vehicle exit, time-based charges, washing appointment, service completion, statistics, and restoration.

### Main Menu
```text
VEHICLE SERVICE CENTRE
======================

1. Enter Vehicle
2. Exit Vehicle
3. Check Parking Availability
4. View Parking Layout
5. Register Washing Appointment
6. Cancel Washing Appointment
7. Complete Washing Service
8. View Payment History
9. View Statistics
10. Exit
```

---

## Paper 09 – Cinema Ticket Booking and Seat Management System

* **Marks:** 100 | **Difficulty:** Medium–Hard

### Scenario
A cinema wants to develop a ticket reservation system to manage movies, showtimes, customer registrations, seat allocations, and ticket payments.

### Part A – System Configuration (20 marks)

**Cinema Halls & Capacities:**

| Hall | Seat Capacity |
| :--- | :---: |
| Hall 1 | 100 |
| Hall 2 | 80 |
| Hall 3 | 60 |
| Hall 4 | 50 |

**Seat Categories & Ticket Prices:**

| Seat Type | Price (Rs.) |
| :--- | :---: |
| Platinum | 2,000 |
| Gold | 1,500 |
| Silver | 1,000 |
| Normal | 700 |

**Customer Categories & Discounts:**
* VIP – 20% discount
* Student – 15% discount
* Regular – 0% discount

### Part B – Functional Requirements (35 marks)
1. Add movies.
2. Register customers.
3. Create showtimes.
4. View available shows.
5. Check seat availability.
6. Book tickets.
7. Cancel bookings.
8. Print tickets.
9. Search booking records.

**Business Rules:**
* A seat cannot be booked twice for the same show.
* Each show has a fixed capacity.
* A customer can book a maximum of five seats per transaction.
* A show cannot be booked after its starting time.
* Cancelled seats must become available.

### Part C – Statistics (20 marks)
* **Calculate:** Total tickets sold, total available seats, total bookings, cancelled tickets, revenue per movie, most popular movie, and hall-wise occupancy percentage.

### Part D – File Handling (15 marks)

| File | Purpose |
| :--- | :--- |
| `movies.txt` | Movie details |
| `halls.txt` | Hall information |
| `shows.txt` | Show schedules |
| `customers.txt` | Customer information |
| `bookings.txt` | Active bookings |
| `booking_history.txt` | Booking history |

The application must restore active bookings and show information after restarting.

### Part E – Testing (10 marks)
Demonstrate movie registration, show creation, seat selection, duplicate booking prevention, cancellation, ticket generation, and file restoration.

### Main Menu
```text
CINEMA MANAGEMENT SYSTEM
========================

1. Add Movie
2. Register Customer
3. Create Show
4. View Available Shows
5. Check Seat Availability
6. Book Tickets
7. Cancel Booking
8. Print Ticket
9. View Statistics
10. Exit
```

---

## Paper 10 – Electricity and Water Billing Management System

* **Marks:** 100 | **Difficulty:** Hard

### Scenario
A utility service provider requires an application to manage customer registrations, electricity and water consumption, monthly bills, and payments.

### Part A – System Configuration (20 marks)

**Progressive Tariff Rates:**

| Electricity Consumption Band | Rate per Unit (Rs.) | Water Consumption Band | Rate per Unit (Rs.) |
| :--- | :---: | :--- | :---: |
| First 30 units | 10 | First 10 units | 20 |
| Next 60 units (31–90) | 15 | Next 20 units (11–30) | 30 |
| Above 90 units | 25 | Above 30 units | 50 |

**Customer Categories, Fixed Monthly Charges & Discounts:**

| Customer Category | Fixed Monthly Charge (Rs.) | Discount |
| :--- | :---: | :---: |
| Domestic | 100 | 0% |
| Commercial | 300 | 5% |
| Industrial | 500 | 10% |
| Government | 150 | 15% |

### Part B – Functional Requirements (35 marks)
1. Register customers.
2. Generate customer account numbers.
3. Record monthly electricity meter readings.
4. Record monthly water meter readings.
5. Calculate electricity bills.
6. Calculate water bills.
7. Generate combined monthly bills.
8. Record customer payments.
9. Search previous bills.
10. Identify overdue payments.

**Business Rules:**
* Meter readings cannot be negative.
* New readings cannot be less than previous readings.
* The same customer cannot receive duplicate bills for the same month.
* Customers cannot pay more than the outstanding balance unless advance payments are supported.
* Unpaid bills must remain outstanding.

### Part C – Calculations and Statistics (20 marks)
* **Calculate:** Electricity consumption, water consumption, electricity charges, water charges, fixed charges, discount, total bill, outstanding balance, total monthly revenue, and number of unpaid customers.
* Apply a **progressive tariff**: each rate applies only to units within its respective consumption band.

### Part D – File Handling (15 marks)

| File | Purpose |
| :--- | :--- |
| `customers.txt` | Customer details |
| `electricity.txt` | Electricity readings |
| `water.txt` | Water readings |
| `bills.txt` | Generated bills |
| `payments.txt` | Payment history |

**Requirements:**
* Restore customer and meter details at startup.
* Maintain historical monthly readings.
* Do not overwrite old bills.
* Update outstanding balances after payment.
* Preserve previous payment records.

### Part E – Testing (10 marks)
Demonstrate customer registration, meter reading entry, progressive billing, duplicate bill prevention, payment, outstanding balance, and restoration.

### Main Menu
```text
UTILITY BILLING MANAGEMENT SYSTEM
=================================

1. Register Customer
2. Record Electricity Reading
3. Record Water Reading
4. Generate Monthly Bill
5. View Customer Bill
6. Make Payment
7. View Payment History
8. View Outstanding Bills
9. View Monthly Statistics
10. Exit
```

---

## Common Marking Scheme – All 10 Papers

Every paper follows the same 100-mark structure:

| Assessment Area | Marks |
| :--- | :---: |
| Requirement analysis and system design | 10 |
| Structures and data organization | 10 |
| Menu and function implementation | 10 |
| Main functional operations | 25 |
| Business rules and validation | 10 |
| Calculations and statistics | 10 |
| File handling and data persistence | 15 |
| Testing and screenshots | 5 |
| Code quality and usability | 5 |
| **Total** | **100** |

---

## Special Preparation: File Handling in C

### 1. Essential File Operations

| Function | Purpose | Function | Purpose |
| :--- | :--- | :--- | :--- |
| `fopen()` | Open or create a file | `fgetc()` | Read a character |
| `fclose()` | Close a file | `fputc()` | Write a character |
| `fprintf()` | Write formatted data | `remove()` | Delete a file |
| `fscanf()` | Read formatted data | `rename()` | Rename a file |
| `fgets()` | Read a line | `feof()` | Check end-of-file |
| `fputs()` | Write a string | `rewind()` | Return to beginning |

### 2. File Opening Modes

| Mode | Meaning |
| :--- | :--- |
| `"r"` | Read existing file |
| `"w"` | Create or overwrite file |
| `"a"` | Append data |
| `"r+"` | Read and write existing file |
| `"w+"` | Read and write, overwrite file |
| `"a+"` | Read and append |

> **Important Examination Question:** What happens if you use `"w"` to save transaction history?
> **Answer:** Existing contents are erased. Always use `"a"` when you want to preserve previous transaction records.

### 3. File Handling Practice Checklist

- [ ] Create a text file and save 10 student records (`fopen`, `fprintf`, `fclose`).
- [ ] Load all student records when the program starts (`fscanf` or `fgets` into arrays of structures).
- [ ] Search a record by ID from a file using sequential searching.
- [ ] Update an existing customer's details using a temporary file and `rename()` strategy.
- [ ] Delete a product without deleting other records by rewriting remaining records to a temporary file.
- [ ] Append every completed transaction to history using `"a"` mode.
- [ ] Restore all records after restarting the program.
- [ ] Handle missing, empty, or corrupted files safely (`NULL` pointer checks and return-value validation).

### 4. Recommended Program Architecture

```c
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// 1. Constants
// 2. Structures
// 3. Global variables / state arrays
// 4. Function declarations
// 5. File loading functions
// 6. Main menu functions
// 7. Insert / Update / Delete functions
// 8. Search functions
// 9. Calculation functions
// 10. Statistics and reports
// 11. File saving functions
// 12. Main function
```

Example modular function signatures:
```c
void loadData();
void saveData();

void addRecord();
void updateRecord();
void deleteRecord();
void searchRecord();

void displayRecords();
void calculateBill();
void viewStatistics();

void mainMenu();
```

---

## Viva Defense Preparation (20 Core Questions)

1. What is a structure (`struct`) in C?
2. Why did you use an array of structures?
3. What is the difference between an array and a structure?
4. What is the difference between `fopen(..., "w")` and `fopen(..., "a")`?
5. How do you restore data when the program starts?
6. How do you update an existing record in a text file?
7. Why do you use a temporary file?
8. What happens if a file does not exist when opened in `"r"` mode?
9. How do you prevent duplicate IDs?
10. How do you prevent exceeding the maximum capacity?
11. What is the difference between local and global variables?
12. Why do you organize code into functions?
13. What is a pointer, and how does `FILE *` work?
14. What is the difference between `strcmp()` and `==`?
15. How do you calculate a duration using date and time?
16. How do you maintain real-time statistics?
17. How do you handle invalid user input (e.g., non-numeric input or buffer leftovers)?
18. What happens if the program crashes before saving?
19. How do you maintain transaction history without overwriting past logs?
20. What improvements would you make to your system?

---

## Suggested Practice Order & Strategy

Practice in order of increasing architectural complexity:

| Order | Scenario | Primary Skill Tested |
| :---: | :--- | :--- |
| 1 | **Paper 04 – Supermarket** | Inventory CRUD and billing |
| 2 | **Paper 03 – University** | Structures, grading, and academic calculations |
| 3 | **Library *(Bonus Model)*** | Borrowing rules and file management |
| 4 | **Paper 01 – Hotel** | Reservations and date-overlap handling |
| 5 | **Paper 05 – Vehicle Rental** | Fleet allocation and time-based billing |
| 6 | **Paper 09 – Cinema** | 2D/indexed seat allocation |
| 7 | **Paper 07 – Railway** | Priority seating and waiting lists |
| 8 | **Paper 02 – Hospital** | Doctor scheduling and emergency priority |
| 9 | **Paper 08 – Parking + Vehicle Wash** | Multiple interconnected subsystems |
| 10 | **Paper 10 – Electricity & Water** | Progressive slab tariffs and overdue tracking |

### Final Examination Strategy
1. **Master one reusable template** rather than memorizing ten separate programs: focus on **arrays of structs**, **CRUD operations**, **state vs. append-only text files**, **business rule guards**, and **real-time statistics**.
2. **Persistence Stress Test:** For every paper you build, enter records, perform transactions, exit the program, reopen it, and verify that both active records and historical logs survive intact.