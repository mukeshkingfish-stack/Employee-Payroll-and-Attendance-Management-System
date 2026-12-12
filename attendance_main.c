/* Merged: attendance (Part 3) + main (Part 5) */
#include "payroll.h"

Attendance attendanceRecords[MAX_ATTENDANCE];
int        attendanceCount = 0;

void saveAttendance(void)
{
    FILE *fp = fopen(ATT_FILE, "wb");
    if (fp == NULL) { printf("Could not write %s\n", ATT_FILE); return; }
    fwrite(attendanceRecords, sizeof(Attendance), (size_t)attendanceCount, fp);
    fclose(fp);
}

void loadAttendance(void)
{
    FILE *fp = fopen(ATT_FILE, "rb");
    if (fp == NULL) return;
    attendanceCount = (int)fread(attendanceRecords, sizeof(Attendance), MAX_ATTENDANCE, fp);
    fclose(fp);
}

int findAttendance(int empId, int month, int year)
{
    int i;
    for (i = 0; i < attendanceCount; i++)
        if (attendanceRecords[i].empId == empId &&
            attendanceRecords[i].month == month &&
            attendanceRecords[i].year  == year) return i;
    return -1;
}

void recordAttendance(void)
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
