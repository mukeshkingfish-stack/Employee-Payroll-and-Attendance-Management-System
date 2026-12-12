/*
 * Employee Payroll and Attendance Management System
 * -------------------------------------------------
 * Compile :  gcc -std=c99 -Wall -Wextra payroll.c -o payroll
 * Run     :  ./payroll
 *
 * Where each mandatory C concept is used
 *   Arrays          : employees[], attendanceRecords[], char status[] (daily attendance)
 *   Functions       : addEmployee(), calculateSalary(), calculateAttendance(), generatePayslip()
 *   Pointers        : calculateSalary(const Employee *, const Attendance *, Salary *)
 *   Structures      : Employee, Attendance, Salary
 *   Union           : PaymentDetails (bank account OR UPI id)
 *   File pointers   : employees.dat, attendance.dat, payroll.dat, payslips.txt, salary_report_MM_YYYY.txt
 *   Storage classes : static  -> employeeCount, attendanceCount
 *                     register-> loop counters/accumulators in calculateAttendance()
 *                     auto    -> local variables in calculateSalary()
 *                     extern  -> shared payroll settings (HRA_PERCENT, DA_PERCENT, ...)
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>

#define MAX_EMPLOYEES   100
#define MAX_ATTENDANCE  (MAX_EMPLOYEES * 12)
#define NAME_LEN        50
#define DEPT_LEN        30
#define EMP_FILE        "employees.dat"
#define ATT_FILE        "attendance.dat"
#define PAYROLL_FILE    "payroll.dat"
#define PAYSLIP_FILE    "payslips.txt"

/* ------------------------------------------------------------------ */
/* Shared payroll settings (defined once; other functions reach them   */
/* through "extern" declarations).                                     */
/* ------------------------------------------------------------------ */
double HRA_PERCENT      = 20.0;     /* House Rent Allowance, % of basic          */
double DA_PERCENT       = 10.0;     /* Dearness Allowance, % of basic            */
double FIXED_ALLOWANCE  = 1500.0;   /* Fixed monthly allowance                   */
double PF_PERCENT       = 12.0;     /* Provident Fund deduction, % of basic      */
double TAX_THRESHOLD    = 30000.0;  /* Tax applies if earned salary exceeds this */
double TAX_PERCENT      = 5.0;      /* Income tax, % of earned salary            */

/* ------------------------------------------------------------------ */
/* Structures and union                                                */
/* ------------------------------------------------------------------ */
typedef union {                     /* alternative payment details */
    char bankAccount[20];
    char upiId[40];
} PaymentDetails;

typedef struct {
    int            id;
    char           name[NAME_LEN];
    char           department[DEPT_LEN];
    double         basicSalary;     /* monthly basic salary            */
    int            paymentType;     /* 1 = bank account, 2 = UPI id    */
    PaymentDetails payment;         /* which member is valid depends on paymentType */
} Employee;

typedef struct {
    int  empId;
    int  month;                     /* 1..12                           */
    int  year;
    int  daysInMonth;
    char status[32];                /* one char per day: P, A, H, W    */
} Attendance;

typedef struct {
    int    empId;
    int    month;
    int    year;
    double workingDays;
    double effectiveDays;           /* present days (half day = 0.5)   */
    double absentDays;
    double attendancePct;
    double basic;
    double hra;
    double da;
    double allowance;
    double gross;
    double lopDeduction;            /* loss of pay for absent days     */
    double pf;
    double tax;
    double totalDeductions;
    double netSalary;
} Salary;

/* ------------------------------------------------------------------ */
/* Global data (arrays) and static counters                            */
/* ------------------------------------------------------------------ */
static Employee   employees[MAX_EMPLOYEES];
static Attendance attendanceRecords[MAX_ATTENDANCE];
static int        employeeCount   = 0;   /* static: number of employees   */
static int        attendanceCount = 0;   /* static: number of attendance records */

/* ------------------------------------------------------------------ */
/* Input helpers (fgets based, so bad input never breaks the program)  */
/* ------------------------------------------------------------------ */
static void readLine(const char *prompt, char *buf, size_t size)
{
    printf("%s", prompt);
    if (fgets(buf, (int)size, stdin) == NULL) {
        buf[0] = '\0';
        return;
    }
    buf[strcspn(buf, "\r\n")] = '\0';
}

static int readInt(const char *prompt, int min, int max)
{
    char line[64], *end;
    long v;
    for (;;) {
        readLine(prompt, line, sizeof line);
        v = strtol(line, &end, 10);
        if (end != line && *end == '\0' && v >= min && v <= max)
            return (int)v;
        printf("  Please enter a whole number between %d and %d.\n", min, max);
    }
}

static double readDouble(const char *prompt, double min)
{
    char line[64], *end;
    double v;
    for (;;) {
        readLine(prompt, line, sizeof line);
        v = strtod(line, &end);
        if (end != line && *end == '\0' && v >= min)
            return v;
        printf("  Please enter a number that is at least %.2f.\n", min);
    }
}

static int daysIn(int month, int year)
{
    static const int days[12] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    int leap = (year % 4 == 0 && year % 100 != 0) || (year % 400 == 0);
    return (month == 2 && leap) ? 29 : days[month - 1];
}

/* ------------------------------------------------------------------ */
/* File handling (file pointers)                                       */
/* ------------------------------------------------------------------ */
static void saveEmployees(void)
{
    FILE *fp = fopen(EMP_FILE, "wb");
    if (fp == NULL) { printf("Could not write %s\n", EMP_FILE); return; }
    fwrite(employees, sizeof(Employee), (size_t)employeeCount, fp);
    fclose(fp);
}

static void loadEmployees(void)
{
    FILE *fp = fopen(EMP_FILE, "rb");
    if (fp == NULL) return;                     /* first run: no file yet */
    employeeCount = (int)fread(employees, sizeof(Employee), MAX_EMPLOYEES, fp);
    fclose(fp);
}

static void saveAttendance(void)
{
    FILE *fp = fopen(ATT_FILE, "wb");
    if (fp == NULL) { printf("Could not write %s\n", ATT_FILE); return; }
    fwrite(attendanceRecords, sizeof(Attendance), (size_t)attendanceCount, fp);
    fclose(fp);
}

static void loadAttendance(void)
{
    FILE *fp = fopen(ATT_FILE, "rb");
    if (fp == NULL) return;
    attendanceCount = (int)fread(attendanceRecords, sizeof(Attendance), MAX_ATTENDANCE, fp);
    fclose(fp);
}

static void appendPayroll(const Salary *sal)    /* payroll.dat keeps every salary calculated */
{
    FILE *fp = fopen(PAYROLL_FILE, "ab");
    if (fp == NULL) return;
    fwrite(sal, sizeof(Salary), 1, fp);
    fclose(fp);
}

/* ------------------------------------------------------------------ */
/* Lookup helpers                                                      */
/* ------------------------------------------------------------------ */
static int findEmployee(int id)
{
    int i;
    for (i = 0; i < employeeCount; i++)
        if (employees[i].id == id) return i;
    return -1;
}

static int findAttendance(int empId, int month, int year)
{
    int i;
    for (i = 0; i < attendanceCount; i++)
        if (attendanceRecords[i].empId == empId &&
            attendanceRecords[i].month == month &&
            attendanceRecords[i].year  == year) return i;
    return -1;
}

/* ------------------------------------------------------------------ */
/* addEmployee(): stores a new employee in the array                   */
/* ------------------------------------------------------------------ */
void addEmployee(void)
{
    Employee *e;

    if (employeeCount >= MAX_EMPLOYEES) {
        printf("Employee list is full.\n");
        return;
    }
    e = &employees[employeeCount];              /* pointer to the next free slot */
    memset(e, 0, sizeof *e);
    e->id = 1001 + employeeCount;               /* automatic employee id */

    readLine("Name              : ", e->name, sizeof e->name);
    readLine("Department        : ", e->department, sizeof e->department);
    e->basicSalary = readDouble("Basic salary (Rs.): ", 1.0);

    e->paymentType = readInt("Payment method (1 = Bank account, 2 = UPI id): ", 1, 2);
    if (e->paymentType == 1)
        readLine("Bank account no.  : ", e->payment.bankAccount, sizeof e->payment.bankAccount);
    else
        readLine("UPI id            : ", e->payment.upiId, sizeof e->payment.upiId);

    employeeCount++;
    saveEmployees();
    printf("Employee added. Employee ID = %d\n", e->id);
}

/* ------------------------------------------------------------------ */
/* Attendance entry: one character per day                             */
/*   P = present, A = absent, H = half day, W = weekly off / holiday   */
/* ------------------------------------------------------------------ */
static void recordAttendance(void)
{
    int id, month, year, idx, days, i, ok;
    char line[64];
    Attendance *a;

    id = readInt("Employee ID: ", 1, 999999);
    if (findEmployee(id) < 0) { printf("No such employee.\n"); return; }
    month = readInt("Month (1-12): ", 1, 12);
    year  = readInt("Year        : ", 2000, 2100);
    days  = daysIn(month, year);

    printf("Enter %d characters, one per day (P=present, A=absent, H=half day, W=off/holiday).\n", days);
    printf("Type ALLP to mark every day present.\n");
    for (;;) {
        readLine("Attendance: ", line, sizeof line);
        for (i = 0; line[i]; i++) line[i] = (char)toupper((unsigned char)line[i]);
        if (strcmp(line, "ALLP") == 0) {
            memset(line, 'P', (size_t)days);
            line[days] = '\0';
        }
        ok = ((int)strlen(line) == days);
        for (i = 0; ok && i < days; i++)
            if (strchr("PAHW", line[i]) == NULL) ok = 0;
        if (ok) break;
        printf("  Need exactly %d characters using only P, A, H, W.\n", days);
    }

    idx = findAttendance(id, month, year);      /* overwrite if it already exists */
    if (idx < 0) {
        if (attendanceCount >= MAX_ATTENDANCE) { printf("Attendance table is full.\n"); return; }
        idx = attendanceCount++;
    }
    a = &attendanceRecords[idx];
    a->empId = id; a->month = month; a->year = year; a->daysInMonth = days;
    strcpy(a->status, line);
    saveAttendance();
    printf("Attendance saved.\n");
}

/* ------------------------------------------------------------------ */
/* calculateAttendance(): counts working / effective days              */
/* Returns attendance percentage. Uses register variables.             */
/* ------------------------------------------------------------------ */
double calculateAttendance(const Attendance *att, double *workingDays, double *effectiveDays)
{
    register int    i;
    register double working   = 0.0;
    register double effective = 0.0;

    for (i = 0; i < att->daysInMonth; i++) {
        switch (att->status[i]) {
            case 'P': working += 1.0; effective += 1.0; break;
            case 'H': working += 1.0; effective += 0.5; break;
            case 'A': working += 1.0;                   break;
            default:  break;                            /* 'W' is not a working day */
        }
    }
    *workingDays   = working;
    *effectiveDays = effective;
    return (working > 0.0) ? (effective * 100.0 / working) : 0.0;
}

/* ------------------------------------------------------------------ */
/* calculateSalary(): employee and attendance records come in through  */
/* pointers; the result is written back through the Salary pointer.    */
/* Local variables are explicitly "auto"; settings are "extern".       */
/* ------------------------------------------------------------------ */
void calculateSalary(const Employee *emp, const Attendance *att, Salary *sal)
{
    extern double HRA_PERCENT, DA_PERCENT, FIXED_ALLOWANCE;
    extern double PF_PERCENT, TAX_THRESHOLD, TAX_PERCENT;

    auto double working, effective, pct, absentDays;
    auto double basic, hra, da, allowance, gross;
    auto double lop, earned, pf, tax;

    pct        = calculateAttendance(att, &working, &effective);
    absentDays = working - effective;

    basic     = emp->basicSalary;
    hra       = basic * HRA_PERCENT / 100.0;
    da        = basic * DA_PERCENT  / 100.0;
    allowance = FIXED_ALLOWANCE;
    gross     = basic + hra + da + allowance;

    lop    = (working > 0.0) ? (gross / working) * absentDays : 0.0;   /* loss of pay */
    earned = gross - lop;
    pf     = basic * PF_PERCENT / 100.0;
    tax    = (earned > TAX_THRESHOLD) ? earned * TAX_PERCENT / 100.0 : 0.0;

    sal->empId           = emp->id;
    sal->month           = att->month;
    sal->year            = att->year;
    sal->workingDays     = working;
    sal->effectiveDays   = effective;
    sal->absentDays      = absentDays;
    sal->attendancePct   = pct;
    sal->basic           = basic;
    sal->hra             = hra;
    sal->da              = da;
    sal->allowance       = allowance;
    sal->gross           = gross;
    sal->lopDeduction    = lop;
    sal->pf              = pf;
    sal->tax             = tax;
    sal->totalDeductions = lop + pf + tax;
    sal->netSalary       = gross - sal->totalDeductions;
}

/* ------------------------------------------------------------------ */
/* generatePayslip(): prints one payslip to any stream (screen/file)   */
/* ------------------------------------------------------------------ */
void generatePayslip(const Employee *emp, const Salary *sal, FILE *out)
{
    fprintf(out, "\n==================================================\n");
    fprintf(out, "                 PAYSLIP  %02d/%d\n", sal->month, sal->year);
    fprintf(out, "==================================================\n");
    fprintf(out, "Employee ID   : %d\n", emp->id);
    fprintf(out, "Name          : %s\n", emp->name);
    fprintf(out, "Department    : %s\n", emp->department);
    if (emp->paymentType == 1)
        fprintf(out, "Paid to       : Bank A/C %s\n", emp->payment.bankAccount);
    else
        fprintf(out, "Paid to       : UPI %s\n", emp->payment.upiId);
    fprintf(out, "--------------------------------------------------\n");
    fprintf(out, "Working days  : %.1f\n", sal->workingDays);
    fprintf(out, "Days present  : %.1f   (Absent: %.1f)\n", sal->effectiveDays, sal->absentDays);
    fprintf(out, "Attendance    : %.1f%%\n", sal->attendancePct);
    fprintf(out, "--------------------------------------------------\n");
    fprintf(out, "EARNINGS\n");
    fprintf(out, "  Basic salary        : %12.2f\n", sal->basic);
    fprintf(out, "  HRA                 : %12.2f\n", sal->hra);
    fprintf(out, "  DA                  : %12.2f\n", sal->da);
    fprintf(out, "  Fixed allowance     : %12.2f\n", sal->allowance);
    fprintf(out, "  Gross salary        : %12.2f\n", sal->gross);
    fprintf(out, "DEDUCTIONS\n");
    fprintf(out, "  Loss of pay         : %12.2f\n", sal->lopDeduction);
    fprintf(out, "  Provident fund      : %12.2f\n", sal->pf);
    fprintf(out, "  Income tax          : %12.2f\n", sal->tax);
    fprintf(out, "  Total deductions    : %12.2f\n", sal->totalDeductions);
    fprintf(out, "--------------------------------------------------\n");
    fprintf(out, "NET SALARY (Rs.)      : %12.2f\n", sal->netSalary);
    fprintf(out, "==================================================\n");
}

static void payslipForEmployee(void)
{
    int id, month, year, ei, ai;
    Salary sal;
    FILE *fp;

    id    = readInt("Employee ID: ", 1, 999999);
    month = readInt("Month (1-12): ", 1, 12);
    year  = readInt("Year        : ", 2000, 2100);

    ei = findEmployee(id);
    if (ei < 0) { printf("No such employee.\n"); return; }
    ai = findAttendance(id, month, year);
    if (ai < 0) { printf("No attendance recorded for %02d/%d. Record it first.\n", month, year); return; }

    calculateSalary(&employees[ei], &attendanceRecords[ai], &sal);
    generatePayslip(&employees[ei], &sal, stdout);

    fp = fopen(PAYSLIP_FILE, "a");              /* keep a text copy */
    if (fp != NULL) {
        generatePayslip(&employees[ei], &sal, fp);
        fclose(fp);
        printf("Payslip also saved to %s\n", PAYSLIP_FILE);
    }
    appendPayroll(&sal);
}

/* ------------------------------------------------------------------ */
/* Monthly salary report for all employees                             */
/* ------------------------------------------------------------------ */
static void printReport(FILE *out, int month, int year)
{
    int i, ai, shown = 0;
    Salary sal;
    double totalGross = 0.0, totalDed = 0.0, totalNet = 0.0;

    fprintf(out, "\n=========================== MONTHLY SALARY REPORT %02d/%d ===========================\n", month, year);
    fprintf(out, "%-6s %-18s %-12s %6s %11s %11s %11s\n",
            "ID", "Name", "Department", "Att%", "Gross", "Deduct.", "Net");
    fprintf(out, "--------------------------------------------------------------------------------\n");

    for (i = 0; i < employeeCount; i++) {
        ai = findAttendance(employees[i].id, month, year);
        if (ai < 0) {
            fprintf(out, "%-6d %-18.18s %-12.12s  (no attendance recorded)\n",
                    employees[i].id, employees[i].name, employees[i].department);
            continue;
        }
        calculateSalary(&employees[i], &attendanceRecords[ai], &sal);
        fprintf(out, "%-6d %-18.18s %-12.12s %5.1f%% %11.2f %11.2f %11.2f\n",
                employees[i].id, employees[i].name, employees[i].department,
                sal.attendancePct, sal.gross, sal.totalDeductions, sal.netSalary);
        totalGross += sal.gross; totalDed += sal.totalDeductions; totalNet += sal.netSalary;
        shown++;
    }
    fprintf(out, "--------------------------------------------------------------------------------\n");
    fprintf(out, "%-6s %-18s %-12s %6s %11.2f %11.2f %11.2f\n", "", "TOTAL", "", "", totalGross, totalDed, totalNet);
    fprintf(out, "Employees paid: %d of %d\n", shown, employeeCount);
}

static void monthlyReport(void)
{
    int month, year;
    char name[64];
    FILE *fp;

    month = readInt("Month (1-12): ", 1, 12);
    year  = readInt("Year        : ", 2000, 2100);
    printReport(stdout, month, year);

    snprintf(name, sizeof name, "salary_report_%02d_%04d.txt", month, year);
    fp = fopen(name, "w");
    if (fp != NULL) {
        printReport(fp, month, year);
        fclose(fp);
        printf("Report saved to %s\n", name);
    }
}

static void listEmployees(void)
{
    int i;
    if (employeeCount == 0) { printf("No employees yet.\n"); return; }
    printf("\n%-6s %-20s %-14s %12s  %s\n", "ID", "Name", "Department", "Basic (Rs.)", "Payment");
    printf("------------------------------------------------------------------------\n");
    for (i = 0; i < employeeCount; i++) {
        printf("%-6d %-20.20s %-14.14s %12.2f  %s %s\n",
               employees[i].id, employees[i].name, employees[i].department, employees[i].basicSalary,
               employees[i].paymentType == 1 ? "Bank:" : "UPI:",
               employees[i].paymentType == 1 ? employees[i].payment.bankAccount
                                             : employees[i].payment.upiId);
    }
    printf("Total employees: %d\n", employeeCount);
}

/* ------------------------------------------------------------------ */
int main(void)
{
    int choice;

    loadEmployees();
    loadAttendance();
    printf("Employee Payroll and Attendance Management System\n");
    printf("(%d employee(s) and %d attendance record(s) loaded)\n", employeeCount, attendanceCount);

    do {
        printf("\n---------------- MENU ----------------\n");
        printf(" 1. Add employee\n");
        printf(" 2. Record monthly attendance\n");
        printf(" 3. Calculate salary and generate payslip\n");
        printf(" 4. Generate monthly salary report\n");
        printf(" 5. List employees\n");
        printf(" 0. Save and exit\n");
        choice = readInt("Choice: ", 0, 5);

        switch (choice) {
            case 1: addEmployee();        break;
            case 2: recordAttendance();   break;
            case 3: payslipForEmployee(); break;
            case 4: monthlyReport();      break;
            case 5: listEmployees();      break;
            default: break;
        }
    } while (choice != 0);

    saveEmployees();
    saveAttendance();
    printf("Data saved. Goodbye!\n");
    return 0;
}
