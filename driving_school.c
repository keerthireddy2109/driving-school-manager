/*
 * Driving School Manager - PPS Hackathon (Transport and Safety)
 * Terminal program, styled like the sample output (coloured, mock date).
 *
 * 1) Enrol a learner in a course
 * 2) Book a daily practice slot (refuses same car + date + slot)
 * 3) Record fee payments
 * 4) Record test result and list who passed
 * 6) Set mock date (for demos)
 *
 * Compile: gcc driving_school.c -o driving_school
 * Run:     ./driving_school
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <time.h>

#define MAX_LEARNERS 200
#define MAX_BOOKINGS 2000
#define NUM_COURSES  3
#define NUM_CARS     3
#define NUM_SLOTS    6

#define LEARNER_FILE "learners.dat"
#define BOOKING_FILE "bookings.dat"

#define GRN "\033[92m"
#define BLU "\033[94m"
#define YEL "\033[93m"
#define RED "\033[91m"
#define RST "\033[0m"

enum TestStatus { PENDING = 0, PASS = 1, FAIL = 2 };

typedef struct {
    int    id;
    char   name[50];
    char   phone[11];
    int    course;
    double fee;
    double paid;
    int    test;
} Learner;

typedef struct {
    int  learnerId;
    int  car;
    char date[11];      /* DD-MM-YYYY */
    int  slot;
} Booking;

static const char *courseNames[NUM_COURSES] = {"Two-wheeler", "Basic car", "Advanced car"};
static const double courseFees[NUM_COURSES] = {3500, 6000, 9000};
static const char *slotTimes[NUM_SLOTS]     = {"06:00", "07:00", "08:00", "17:00", "18:00", "19:00"};

static Learner learners[MAX_LEARNERS];
static Booking bookings[MAX_BOOKINGS];
static int learnerCount = 0, bookingCount = 0;

static int mockSet = 0, mockD, mockM, mockY;

/* ---------- date helpers ---------- */

static void today(int *d, int *m, int *y) {
    if (mockSet) { *d = mockD; *m = mockM; *y = mockY; return; }
    time_t t = time(NULL);
    struct tm *tm = localtime(&t);
    *d = tm->tm_mday; *m = tm->tm_mon + 1; *y = tm->tm_year + 1900;
}

static void todayStr(char *out) {
    int d, m, y;
    today(&d, &m, &y);
    sprintf(out, "%02d-%02d-%04d", d, m, y);
}

static int parseDate(const char *s, int *d, int *m, int *y) {
    if (strlen(s) != 10 || s[2] != '-' || s[5] != '-') return 0;
    for (int i = 0; i < 10; i++)
        if (i != 2 && i != 5 && !isdigit((unsigned char)s[i])) return 0;
    if (sscanf(s, "%2d-%2d-%4d", d, m, y) != 3) return 0;
    if (*y < 2000 || *y > 2100 || *m < 1 || *m > 12 || *d < 1) return 0;
    int dim[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    if (*m == 2 && ((*y % 4 == 0 && *y % 100 != 0) || *y % 400 == 0)) dim[1] = 29;
    return *d <= dim[*m - 1];
}

static int dateKey(int d, int m, int y) { return y * 10000 + m * 100 + d; }

/* ---------- input helpers ---------- */

static void readLine(const char *prompt, char *buf, int size) {
    printf("%s", prompt);
    if (fgets(buf, size, stdin) == NULL) { printf("\n"); exit(0); }
    size_t len = strlen(buf);
    if (len > 0 && buf[len - 1] == '\n') buf[len - 1] = '\0';
    else { int c; while ((c = getchar()) != '\n' && c != EOF) {} }
}

static int readInt(const char *prompt) {
    char buf[32], *end;
    readLine(prompt, buf, sizeof buf);
    if (buf[0] == '\0') return -1;
    long v = strtol(buf, &end, 10);
    if (*end != '\0' || v < 0 || v > 1000000) return -1;
    return (int)v;
}

static double readMoney(const char *prompt) {
    char buf[32], *end;
    readLine(prompt, buf, sizeof buf);
    if (buf[0] == '\0') return -1;
    double v = strtod(buf, &end);
    if (*end != '\0' || v <= 0 || v > 10000000) return -1;
    return v;
}

static int isValidName(const char *s) {
    int letters = 0;
    for (; *s; s++) {
        if (isalpha((unsigned char)*s)) letters++;
        else if (*s != ' ' && *s != '.' && *s != '\'') return 0;
    }
    return letters > 0;
}

static int isValidPhone(const char *s) {
    if (strlen(s) != 10) return 0;
    for (; *s; s++) if (!isdigit((unsigned char)*s)) return 0;
    return 1;
}

/* ---------- lookup / storage ---------- */

static Learner *findLearner(int id) {
    for (int i = 0; i < learnerCount; i++)
        if (learners[i].id == id) return &learners[i];
    return NULL;
}

static const char *testText(int t) { return t == PASS ? "Pass" : t == FAIL ? "Fail" : "Pending"; }

static void saveData(void) {
    FILE *f = fopen(LEARNER_FILE, "wb");
    if (f) { fwrite(&learnerCount, sizeof(int), 1, f);
             fwrite(learners, sizeof(Learner), learnerCount, f); fclose(f); }
    f = fopen(BOOKING_FILE, "wb");
    if (f) { fwrite(&bookingCount, sizeof(int), 1, f);
             fwrite(bookings, sizeof(Booking), bookingCount, f); fclose(f); }
}

static void loadData(void) {
    int n = 0;
    FILE *f = fopen(LEARNER_FILE, "rb");
    if (f) {
        if (fread(&n, sizeof(int), 1, f) == 1 && n >= 0 && n <= MAX_LEARNERS)
            learnerCount = (int)fread(learners, sizeof(Learner), n, f);
        fclose(f);
    }
    f = fopen(BOOKING_FILE, "rb");
    if (f) {
        n = 0;
        if (fread(&n, sizeof(int), 1, f) == 1 && n >= 0 && n <= MAX_BOOKINGS)
            bookingCount = (int)fread(bookings, sizeof(Booking), n, f);
        fclose(f);
    }
}

/* ---------- 1) Enrol learner ---------- */

static void enrolLearner(void) {
    char name[50], phone[11];

    if (learnerCount >= MAX_LEARNERS) { printf(RED "Learner list is full." RST "\n"); return; }

    readLine("Learner name: ", name, sizeof name);
    if (!isValidName(name)) { printf(RED "Invalid name." RST "\n"); return; }
    readLine("Phone (10 digits): ", phone, sizeof phone);
    if (!isValidPhone(phone)) { printf(RED "Phone must be exactly 10 digits." RST "\n"); return; }

    printf("Courses:  ");
    for (int i = 0; i < NUM_COURSES; i++)
        printf("%d. %s (Rs %.0f)%s", i + 1, courseNames[i], courseFees[i], i < NUM_COURSES - 1 ? "   " : "\n");
    int c = readInt("Course: ");
    if (c < 1 || c > NUM_COURSES) { printf(RED "Invalid course." RST "\n"); return; }

    Learner l;
    memset(&l, 0, sizeof l);
    l.id = (learnerCount == 0) ? 101 : learners[learnerCount - 1].id + 1;
    strcpy(l.name, name);
    strcpy(l.phone, phone);
    l.course = c - 1;
    l.fee = courseFees[c - 1];
    l.test = PENDING;
    learners[learnerCount++] = l;
    saveData();

    printf(GRN "Enrolled learner %d (%s) in %s.   [Rs %.0f]" RST "\n",
           l.id, l.name, courseNames[l.course], l.fee);
}

/* ---------- 2) Book practice slot ---------- */

static int slotTaken(int car, const char *date, int slot) {
    for (int i = 0; i < bookingCount; i++)
        if (bookings[i].car == car && bookings[i].slot == slot &&
            strcmp(bookings[i].date, date) == 0) return i + 1;
    return 0;
}

static void bookSlot(void) {
    char date[11];

    int id = readInt("Learner ID: ");
    Learner *l = findLearner(id);
    if (!l) { printf(RED "No learner with ID %d." RST "\n", id); return; }

    int car = readInt("Car (1-3): ");
    if (car < 1 || car > NUM_CARS) { printf(RED "Car must be 1 to %d." RST "\n", NUM_CARS); return; }

    char tstr[11];
    todayStr(tstr);
    char prompt[64];
    sprintf(prompt, "Date DD-MM-YYYY (Enter = %s): ", tstr);
    readLine(prompt, date, sizeof date);
    if (date[0] == '\0') strcpy(date, tstr);

    int d, m, y, td, tm_, ty;
    if (!parseDate(date, &d, &m, &y)) { printf(RED "Invalid date. Use DD-MM-YYYY." RST "\n"); return; }
    today(&td, &tm_, &ty);
    if (dateKey(d, m, y) < dateKey(td, tm_, ty)) {
        printf(RED "Cannot book a date in the past." RST "\n"); return;
    }

    printf("Slots for CAR-%d on %s:\n", car, date);
    for (int i = 0; i < NUM_SLOTS; i++) {
        if (slotTaken(car, date, i + 1))
            printf("  %d. %s  " RED "[TAKEN]" RST "\n", i + 1, slotTimes[i]);
        else
            printf("  %d. %s  " GRN "[free]" RST "\n", i + 1, slotTimes[i]);
    }
    int slot = readInt("Slot: ");
    if (slot < 1 || slot > NUM_SLOTS) { printf(RED "Invalid slot." RST "\n"); return; }
    if (bookingCount >= MAX_BOOKINGS) { printf(RED "Booking list is full." RST "\n"); return; }

    /* Level up: refuse two learners for the same car in the same slot */
    int hit = slotTaken(car, date, slot);
    if (hit) {
        printf(RED "REFUSED: CAR-%d is already booked at %s on %s by learner %d." RST "\n",
               car, slotTimes[slot - 1], date, bookings[hit - 1].learnerId);
        return;
    }
    for (int i = 0; i < bookingCount; i++) {
        if (bookings[i].learnerId == id && bookings[i].slot == slot &&
            strcmp(bookings[i].date, date) == 0) {
            printf(RED "REFUSED: %s already has CAR-%d at %s on %s." RST "\n",
                   l->name, bookings[i].car, slotTimes[slot - 1], date);
            return;
        }
    }

    Booking b;
    memset(&b, 0, sizeof b);
    b.learnerId = id; b.car = car; b.slot = slot;
    strcpy(b.date, date);
    bookings[bookingCount++] = b;
    saveData();
    printf(GRN "Booked %s: CAR-%d on %s at %s." RST "\n", l->name, car, date, slotTimes[slot - 1]);
}

/* ---------- 3) Record payment ---------- */

static void recordPayment(void) {
    int id = readInt("Learner ID: ");
    Learner *l = findLearner(id);
    if (!l) { printf(RED "No learner with ID %d." RST "\n", id); return; }

    double due = l->fee - l->paid;
    printf("%s | Fee Rs %.2f | Paid Rs %.2f | Pending Rs %.2f\n", l->name, l->fee, l->paid, due);
    if (due <= 0) { printf(GRN "Fee already fully paid." RST "\n"); return; }

    double amt = readMoney("Amount (Rs): ");
    if (amt < 0) { printf(RED "Enter a positive amount." RST "\n"); return; }
    if (amt > due + 0.001) { printf(RED "Amount exceeds pending balance of Rs %.2f." RST "\n", due); return; }

    l->paid += amt;
    saveData();
    printf(GRN "Received Rs %.2f from %s. Pending now Rs %.2f." RST "\n", amt, l->name, l->fee - l->paid);
}

/* ---------- 4) Test result and passed list ---------- */

static void listPassed(void) {
    char t[11];
    int passed = 0, tested = 0;
    todayStr(t);

    printf("\n" BLU "As of %s%s" RST "\n", t, mockSet ? " (mock date)" : "");
    printf(YEL "%-6s %-20s %-12s %-14s %-8s" RST "\n", "ID", "Learner", "Phone", "Course", "Test");
    printf("--------------------------------------------------------------\n");
    for (int i = 0; i < learnerCount; i++) {
        Learner *l = &learners[i];
        if (l->test != PENDING) tested++;
        if (l->test == PASS) {
            printf("%-6d %-20s %-12s %-14s %-8s\n", l->id, l->name, l->phone,
                   courseNames[l->course], testText(l->test));
            passed++;
        }
    }
    printf("--------------------------------------------------------------\n");
    printf(RED "Learners passed: %d    Tested: %d    Enrolled: %d" RST "\n", passed, tested, learnerCount);
}

static void recordTest(void) {
    int id = readInt("Learner ID (0 = just list passed): ");
    if (id < 0) { printf(RED "Invalid ID." RST "\n"); return; }

    if (id != 0) {
        Learner *l = findLearner(id);
        if (!l) { printf(RED "No learner with ID %d." RST "\n", id); return; }
        printf("%s | Current result: %s\n", l->name, testText(l->test));
        if (l->fee - l->paid > 0)
            printf(YEL "Note: Rs %.2f fee still pending." RST "\n", l->fee - l->paid);
        int r = readInt("Result (1 = Pass, 2 = Fail): ");
        if (r != PASS && r != FAIL) { printf(RED "Enter 1 or 2." RST "\n"); return; }
        l->test = r;
        saveData();
        printf(GRN "Result recorded: %s -> %s" RST "\n", l->name, testText(l->test));
    }
    listPassed();
}

/* ---------- 6) Mock date ---------- */

static void setMockDate(void) {
    char s[11];
    int d, m, y;
    readLine("Mock date DD-MM-YYYY (Enter = use real date): ", s, sizeof s);
    if (s[0] == '\0') { mockSet = 0; printf(YEL "Using real system date." RST "\n"); return; }
    if (!parseDate(s, &d, &m, &y)) { printf(RED "Invalid date." RST "\n"); return; }
    mockSet = 1; mockD = d; mockM = m; mockY = y;
    printf(YEL "Mock date set to %s" RST "\n", s);
}

/* ---------- 7) View all ---------- */

static void viewAll(void) {
    char t[11];
    double totalPending = 0;
    int withDues = 0;
    todayStr(t);

    printf("\n" BLU "As of %s%s" RST "\n", t, mockSet ? " (mock date)" : "");
    if (learnerCount == 0) { printf("No learners enrolled.\n"); return; }

    printf(YEL "%-6s %-18s %-12s %-13s %9s %9s %9s  %-8s" RST "\n",
           "ID", "Learner", "Phone", "Course", "Fee", "Paid", "Pending", "Test");
    printf("-----------------------------------------------------------------------------------------\n");
    for (int i = 0; i < learnerCount; i++) {
        Learner *l = &learners[i];
        double due = l->fee - l->paid;
        printf("%-6d %-18s %-12s %-13s %9.2f %9.2f %9.2f  %-8s\n", l->id, l->name, l->phone,
               courseNames[l->course], l->fee, l->paid, due, testText(l->test));
        if (due > 0) { totalPending += due; withDues++; }
    }
    printf("-----------------------------------------------------------------------------------------\n");
    printf(RED "Learners with dues: %d    TOTAL PENDING: Rs %.2f" RST "\n", withDues, totalPending);

    printf("\n" YEL "%-8s %-8s %-12s %-6s" RST "\n", "Learner", "Car", "Date", "Time");
    printf("-------------------------------------\n");
    if (bookingCount == 0) printf("No bookings yet.\n");
    for (int i = 0; i < bookingCount; i++)
        printf("%-8d CAR-%-4d %-12s %-6s\n", bookings[i].learnerId, bookings[i].car,
               bookings[i].date, slotTimes[bookings[i].slot - 1]);
}

/* ---------- main ---------- */

int main(void) {
#ifdef _WIN32
    system("");   /* enables ANSI colours on Windows 10+ terminals */
#endif
    loadData();

    for (;;) {
        char t[11];
        todayStr(t);
        printf("\n" BLU "=== Driving School Manager ===  (today: %s)" RST "\n", t);
        printf("1. Enrol learner   2. Book practice slot   3. Record fee payment\n");
        printf("4. Test result & passed list   5. Exit   6. Set mock date   7. View all\n");

        int choice = readInt("Choice: ");
        switch (choice) {
            case 1: enrolLearner();  break;
            case 2: bookSlot();      break;
            case 3: recordPayment(); break;
            case 4: recordTest();    break;
            case 5: saveData(); printf("Goodbye!\n"); return 0;
            case 6: setMockDate();   break;
            case 7: viewAll();       break;
            default: printf(RED "Invalid choice." RST "\n");
        }
    }
}
