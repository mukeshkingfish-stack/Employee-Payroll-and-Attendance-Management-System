# Employee-Payroll-and-Attendance-Management-System
A C program that stores employee details, records daily attendance, and calculates salary with allowances and deductions to get net pay. It generates payslips and monthly salary reports, and saves all data in files. It uses arrays, structures, union, pointers, functions, file pointers and storage classes for different purposes

Features

1 Add employees with name, department, basic salary and payment details (bank account or UPI ID)

2 Automatic employee ID for every new employee

3 Daily attendance for each month: present (P), absent (A), half day (H) and holiday (W)

4 Salary calculation with HRA, DA and a fixed allowance

5 Deductions for loss of pay (absent days), provident fund and tax

6 Payslip for each employee

7 Monthly salary report for all employees

8 All data is saved in files, so nothing is lost when the program is closed

Files

File	Purpose
* payroll.c	- Source code
* employees.dat -	Employee records (created on first run)
* attendance.dat -	Attendance records (created on first run)
* payroll.dat -	Calculated salary records
* payslips.txt -	Saved payslips
* salary_report_MM_YYYY.txt -	Monthly salary report
How to Compile

You need a C compiler such as GCC.

gcc -std=c99 -Wall -Wextra payroll.c -o payroll
How to Run

Linux / macOS:

./payroll

Windows:

payroll.exe

How to Use

Choose 1 to add an employee.

Choose 2 to record attendance for a month. Type one letter per day (P, A, H or W), or type ALLP to mark every day present.

Choose 3 to calculate salary and print a payslip.

Choose 4 to generate the monthly salary report.
Choose 5 to list all employees.
Choose 0 to save and exit.
