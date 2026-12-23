// Data structures used by the portal (all written from scratch):
//   AVL tree        all appointment slots, key = (doctor, day, slot): conflict check, schedules (range query)
//   Hash tables     login (email -> account) and lookup by ID, O(1) on average
//   Queue           each doctor's new bookings, first come first served
//   Linked list     each patient's session history with the doctor's notes
//   Circular list   the gait cycle shown during a therapy session
// The benchmark compares Singly Linked List vs BST vs Hash Table (+ AVL tree) at N = 10k, 25k, 50k, 100k.
#include <graphics.h> // must be FIRST: it loads windows.h
#include <cmath>
#include <cstring>
#include "UI.h"
#include "AVL.h"
#include "HashTable.h"
#include "Queue.h"
#include "GaitCycle.h"
#include "../benchmarks/Benchmark.h"
#include "Chart.h"

// ======================= DATA =======================

Admin admin;
bool hasAdmin = false;
Doctor doctors[MAX_DOCTORS];
int doctorCount = 0; // doctor IDs 1 - 5
Patient patients[MAX_PATIENTS];
int patientCount = 0; // patient IDs 101 - 110
Review reviews[300];
int reviewCount = 0;

AVL clinic;                                           // every appointment slot
HashTable<string, int> doctorByEmail, patientByEmail; // email -> index in the array
HashTable<int, int> doctorById, patientById;          // ID -> index in the array
Queue<int> newBookings[MAX_DOCTORS + 1];              // newBookings[d] = keys booked for doctor d, not yet seen

string num(int n) {
    char buf[20];
    sprintf(buf, "%d", n);
    return buf;
}

Doctor* findDoctor(int id) {
    int* i = doctorById.find(id); // hash table lookup
    return i ? &doctors[*i] : NULL;
}

Patient* findPatient(int id) {
    int* i = patientById.find(id); // hash table lookup
    return i ? &patients[*i] : NULL;
}

string doctorName(int id) {
    Doctor* d = findDoctor(id);
    return d ? d->name : "?";
}

void addDoctor(const Doctor& d) {
    doctors[doctorCount] = d;
    doctorByEmail.insert(d.email, doctorCount);
    doctorById.insert(d.id, doctorCount);
    doctorCount++;
}

void addPatient(const Patient& p) {
    patients[patientCount] = p;
    patientByEmail.insert(p.email, patientCount);
    patientById.insert(p.id, patientCount);
    patientCount++;
}

void addHistory(Patient* p, int day, int slot, int doctor, const string& note) {
    Session* s = new Session; // add at the front of the linked list: O(1)
    s->day = day;
    s->slot = slot;
    s->doctor = doctor;
    s->note = note;
    s->next = p->history;
    p->history = s;
    p->sessions++;
}

// ======================= SAVE AND LOAD (text files in the data folder) =======================

void saveAppt(Appointment& a, void* f) {
    fprintf((FILE*)f, "%d|%d|%d|%d|%s|%d|%d|%s|%s|%s\n", a.doctor, a.day, a.slot, a.patientId, a.patient.c_str(),
            a.status, a.occurred ? 1 : 0, a.note.c_str(), a.reason.c_str(), a.cancelledBy.c_str());
}

void saveQueued(int& key, void* f) {
    fprintf((FILE*)f, "%d|%d\n", key / 100000, key);
}

// Saves everything. Called after every change, so nothing is lost.
void saveAll() {
    CreateDirectoryA((basePath + "data").c_str(), NULL);
    FILE* f = openFile("data/portal_admin.txt", "w");
    if (f) {
        if (hasAdmin)
            fprintf(f, "%s|%s|%s\n", admin.name.c_str(), admin.email.c_str(), admin.password.c_str());
        fclose(f);
    }
    f = openFile("data/portal_doctors.txt", "w");
    if (f) {
        for (int i = 0; i < doctorCount; i++) {
            Doctor& d = doctors[i];
            fprintf(f, "%d|%s|%s|%s|%s|%d|%d\n", d.id, d.name.c_str(), d.email.c_str(), d.password.c_str(),
                    d.specialty.c_str(), d.ratingSum, d.ratingCount);
        }
        fclose(f);
    }
    f = openFile("data/portal_patients.txt", "w");
    if (f) {
        for (int i = 0; i < patientCount; i++) {
            Patient& p = patients[i];
            fprintf(f, "%d|%d|%s|%s|%s|%s\n", p.id, p.age, p.name.c_str(), p.email.c_str(), p.password.c_str(), p.diagnosis.c_str());
        }
        fclose(f);
    }
    f = openFile("data/portal_sessions.txt", "w"); // each patient's linked list, oldest first
    if (f) {
        for (int i = 0; i < patientCount; i++) {
            Session* list[200];
            int n = 0;
            for (Session* s = patients[i].history; s && n < 200; s = s->next)
                list[n++] = s;
            for (int k = n - 1; k >= 0; k--)
                fprintf(f, "%d|%d|%d|%d|%s\n", patients[i].id, list[k]->day, list[k]->slot, list[k]->doctor, list[k]->note.c_str());
        }
        fclose(f);
    }
    f = openFile("data/portal_appointments.txt", "w");
    if (f) {
        clinic.forEach(saveAppt, f);
        fclose(f);
    }
    f = openFile("data/portal_reviews.txt", "w");
    if (f) {
        for (int i = 0; i < reviewCount; i++)
            fprintf(f, "%d|%d|%s|%d|%s\n", reviews[i].doctor, reviews[i].patientId, reviews[i].patient.c_str(),
                    reviews[i].rating, reviews[i].comment.c_str());
        fclose(f);
    }
    f = openFile("data/portal_queue.txt", "w");
    if (f) {
        for (int d = 1; d <= MAX_DOCTORS; d++)
            newBookings[d].forEach(saveQueued, f);
        fclose(f);
    }
}

// Splits "a|b|c" into parts. Empty parts are allowed. Returns how many parts.
int split(char* line, char* parts[], int max) {
    int n = 0;
    line[strcspn(line, "\r\n")] = 0;
    parts[n++] = line;
    for (char* p = line; *p && n < max; p++)
        if (*p == '|') {
            *p = 0;
            parts[n++] = p + 1;
        }
    return n;
}

// Reads one data file and calls handle() for every line
void readFile(const char* path, void (*handle)(char* x[], int n)) {
    FILE* f = openFile(path, "r");
    if (!f)
        return;
    char line[1024];
    char* x[12];
    while (fgets(line, sizeof(line), f)) {
        int n = split(line, x, 12);
        if (n >= 2)
            handle(x, n);
    }
    fclose(f);
}

void loadAdmin(char* x[], int n) {
    if (n < 3)
        return;
    admin.name = x[0];
    admin.email = x[1];
    admin.password = x[2];
    hasAdmin = true;
}
void loadDoctor(char* x[], int n) {
    if (n < 7 || doctorCount >= MAX_DOCTORS)
        return;
    Doctor d;
    d.id = atoi(x[0]);
    d.name = x[1];
    d.email = x[2];
    d.password = x[3];
    d.specialty = x[4];
    d.ratingSum = atoi(x[5]);
    d.ratingCount = atoi(x[6]);
    addDoctor(d);
}
void loadPatient(char* x[], int n) {
    if (n < 6 || patientCount >= MAX_PATIENTS)
        return;
    Patient p;
    p.id = atoi(x[0]);
    p.age = atoi(x[1]);
    p.name = x[2];
    p.email = x[3];
    p.password = x[4];
    p.diagnosis = x[5];
    p.history = NULL;
    p.sessions = 0;
    addPatient(p);
}
void loadSession(char* x[], int n) {
    Patient* p = (n >= 5) ? findPatient(atoi(x[0])) : NULL;
    if (p)
        addHistory(p, atoi(x[1]), atoi(x[2]), atoi(x[3]), x[4]);
}
void loadAppt(char* x[], int n) {
    if (n < 10)
        return;
    Appointment a;
    a.doctor = atoi(x[0]);
    a.day = atoi(x[1]);
    a.slot = atoi(x[2]);
    a.patientId = atoi(x[3]);
    a.patient = x[4];
    a.status = atoi(x[5]);
    a.occurred = atoi(x[6]) == 1;
    a.note = x[7];
    a.reason = x[8];
    a.cancelledBy = x[9];
    a.key = makeKey(a.doctor, a.day, a.slot);
    clinic.insert(a);
}
void loadReview(char* x[], int n) {
    if (n < 5 || reviewCount >= 300)
        return;
    Review& r = reviews[reviewCount++];
    r.doctor = atoi(x[0]);
    r.patientId = atoi(x[1]);
    r.patient = x[2];
    r.rating = atoi(x[3]);
    r.comment = x[4];
}
void loadQueued(char* x[], int n) {
    int d = atoi(x[0]);
    if (n >= 2 && d >= 1 && d <= MAX_DOCTORS)
        newBookings[d].enqueue(atoi(x[1]));
}

Appointment makeSlot(int doctor, int day, int slot) {
    Appointment a;
    a.doctor = doctor;
    a.day = day;
    a.slot = slot;
    a.key = makeKey(doctor, day, slot);
    a.patientId = 0;
    a.patient = "";
    a.status = AVAILABLE;
    a.occurred = false;
    a.note = a.reason = a.cancelledBy = "";
    return a;
}

// First run: 2 demo doctors and 2 demo patients with a few slots (the admin account is NOT created:
// the first person to use Admin Sign Up becomes the admin).
void createDemoData() {
    Doctor d;
    d.id = 1;
    d.name = "Dr. Sara Khan";
    d.email = "sara@lynk.pk";
    d.password = "1234";
    d.specialty = "Physiotherapist";
    d.ratingSum = 5;
    d.ratingCount = 1;
    addDoctor(d);
    d.id = 2;
    d.name = "Dr. Tariq Ali";
    d.email = "tariq@lynk.pk";
    d.password = "1234";
    d.specialty = "Orthopedic";
    d.ratingSum = 0;
    d.ratingCount = 0;
    addDoctor(d);

    Patient p;
    p.id = 101;
    p.age = 32;
    p.name = "Ayesha";
    p.email = "ayesha@lynk.pk";
    p.password = "1234";
    p.diagnosis = "ACL rehab";
    p.history = NULL;
    p.sessions = 0;
    addPatient(p);
    p.id = 102;
    p.age = 58;
    p.name = "Bilal";
    p.email = "bilal@lynk.pk";
    p.password = "1234";
    p.diagnosis = "Post-stroke gait";
    addPatient(p);

    for (int day = 1; day <= 3; day++) // Dr. Sara: days 1-3, 9:00-12:00
        for (int s = 0; s < 6; s++)
            if (!clinic.find(makeKey(1, day, s)))
                clinic.insert(makeSlot(1, day, s));
    for (int s = 2; s < 8; s++) // Dr. Tariq: day 2
        if (!clinic.find(makeKey(2, 2, s)))
            clinic.insert(makeSlot(2, 2, s));

    Appointment* a = clinic.find(makeKey(1, 1, 2)); // a completed session with a note
    a->patientId = 101;
    a->patient = "Ayesha";
    a->status = COMPLETED;
    a->occurred = true;
    a->note = "Good knee flexion. Practise heel raises daily.";
    addHistory(findPatient(101), 1, 2, 1, a->note);
    a = clinic.find(makeKey(1, 2, 1)); // an upcoming booking
    a->patientId = 101;
    a->patient = "Ayesha";
    a->status = BOOKED;
    newBookings[1].enqueue(a->key);
    a = clinic.find(makeKey(2, 2, 3)); // a cancellation with a reason
    a->patientId = 102;
    a->patient = "Bilal";
    a->status = CANCELLED;
    a->reason = "Family emergency, will rebook next week";
    a->cancelledBy = "Patient";

    Review& r = reviews[reviewCount++];
    r.doctor = 1;
    r.patientId = 101;
    r.patient = "Ayesha";
    r.rating = 5;
    r.comment = "Very helpful and patient.";
    saveAll();
}

void loadAll() {
    FILE* t = openFile("data/portal_doctors.txt", "r");
    if (!t) {
        createDemoData();
        return;
    }
    fclose(t);
    readFile("data/portal_admin.txt", loadAdmin);
    readFile("data/portal_doctors.txt", loadDoctor);
    readFile("data/portal_patients.txt", loadPatient); // patients BEFORE sessions:
    readFile("data/portal_sessions.txt", loadSession); // sessions look patients up by ID
    readFile("data/portal_appointments.txt", loadAppt);
    readFile("data/portal_reviews.txt", loadReview);
    readFile("data/portal_queue.txt", loadQueued);
    if (doctorCount == 0 && patientCount == 0)
        createDemoData(); // files were empty or unreadable
}

// ======================= SHARED =======================

Appointment* list[3000]; // results of tree walks
int listN;

void collectAll(Appointment& a, void*) {
    if (listN < 3000)
        list[listN++] = &a;
}

// All appointments of one doctor, in time order (AVL range query over the doctor's keys)
int doctorAppointments(int doctor) {
    listN = clinic.range(makeKey(doctor, 0, 0), makeKey(doctor, 99, 99), list, 3000);
    if (listN > 3000)
        listN = 3000;
    return listN;
}

string toast = ""; // short message shown at the bottom after an action
bool toastGood = true;

void showHint(const string& normal) {
    if (toast != "") {
        box(0, H - 38, W, H, BG, -1);
        textCenter(W / 2, H - 28, toast, 1, toastGood ? ACCENT : REDC, BG);
        toast = "";
    } else
        hint(normal);
}

void say(const string& msg, bool good) {
    toast = msg;
    toastGood = good;
}

// Up / Down buttons for long lists
void scrollButtons(int x, int y) {
    button(x, y, "Up", false, 1072);
    button(x + 60, y, "Down", false, 1080);
}

// The leg of the exoskeleton, drawn from the joint angles (used in the live session)
void drawLeg(int hip, int knee, int ankle, int hx, int hy) {
    const double PI = 3.14159265;
    double thigh = (70 - hip) * PI / 180;
    int kx = hx + (int)(sin(thigh) * 95), ky = hy + (int)(cos(thigh) * 95);
    double shin = thigh - (knee - 70) * 0.8 * PI / 180;
    int ax = kx + (int)(sin(shin) * 95), ay = ky + (int)(cos(shin) * 95);
    double foot = (ankle - 70) * PI / 180;
    int tx = ax + (int)(cos(foot) * 40), ty = ay - (int)(sin(foot) * 40);
    setlinestyle(SOLID_LINE, 0, THICK_WIDTH);
    setcolor(ACCENT);
    line(hx, hy, kx, ky);
    setcolor(ACCENT2);
    line(kx, ky, ax, ay);
    setcolor(WARN);
    line(ax, ay, tx, ty);
    setlinestyle(SOLID_LINE, 0, NORM_WIDTH);
    setfillstyle(SOLID_FILL, BG2);
    setcolor(ACCENT);
    fillellipse(hx, hy, 8, 8);
    setcolor(ACCENT2);
    fillellipse(kx, ky, 7, 7);
    setcolor(WARN);
    fillellipse(ax, ay, 6, 6);
}

// ======================= LANDING PAGE: choose a role =======================

// Returns 1 = Admin, 2 = Doctor, 3 = Patient, 0 = quit
int landing() {
    while (true) {
        clearHot();
        setbkcolor(BG);
        cleardevice();
        topbar("", "");
        textCenter(W / 2, 85, "Welcome to LYNK", 4, TEXT1, BG);
        textCenter(W / 2, 140, "Rehabilitation Exoskeleton Portal  -  how do you want to continue?", 1, TEXT2, BG);

        const char* titles[3] = {"Admin", "Doctor", "Patient"};
        const char* line1[3] = {"Manage and visualise", "Set your schedule, run", "Book a doctor, follow"};
        const char* line2[3] = {"all records and reports", "sessions, write notes", "your progress, review"};
        int colors[3] = {ACCENT2, WARN, ACCENT};
        int dims[3] = {BLUE_DIM, WARN_DIM, TEAL_DIM};
        int used[3] = {hasAdmin ? 1 : 0, doctorCount, patientCount};
        int caps[3] = {MAX_ADMINS, MAX_DOCTORS, MAX_PATIENTS};
        for (int i = 0; i < 3; i++) {
            int x1 = 70 + i * 330, x2 = x1 + 300, y1 = 200, y2 = 540;
            box(x1, y1, x2, y2, BG2, EDGE);
            box(x1, y1, x2, y1 + 5, colors[i], -1); // coloured top edge
            setcolor(colors[i]);
            setfillstyle(SOLID_FILL, dims[i]);
            fillellipse(x1 + 150, y1 + 75, 38, 38);
            textCenter(x1 + 150, y1 + 60, string(1, titles[i][0]), 4, colors[i], dims[i]);
            textCenter(x1 + 150, y1 + 135, titles[i], 3, TEXT1, BG2);
            textCenter(x1 + 150, y1 + 190, line1[i], 1, TEXT2, BG2);
            textCenter(x1 + 150, y1 + 212, line2[i], 1, TEXT2, BG2);
            textCenter(x1 + 150, y1 + 250, "Accounts: " + num(used[i]) + " / " + num(caps[i]), 1, TEXT2, BG2);
            box(x1 + 30, y1 + 285, x2 - 30, y1 + 320, colors[i], -1);
            textCenter(x1 + 150, y1 + 293, "Continue", 1, BLACK, colors[i]);
            addHot(x1, y1, x2, y2, '1' + i); // the whole card is clickable
        }
        box(W / 2 - 60, H - 70, W / 2 + 60, H - 40, BG2, EDGE);
        textCenter(W / 2, H - 63, "Save & quit", 1, TEXT2, BG2);
        addHot(W / 2 - 60, H - 70, W / 2 + 60, H - 40, 'q');

        int c = waitKey();
        if (c == 'q' || c == 27)
            return 0;
        if (c >= '1' && c <= '3')
            return c - '0';
    }
}

// ======================= LOGIN / SIGN UP for one role =======================

int loggedId = 0; // doctor ID or patient ID of whoever is logged in

// Returns true when the user is logged in
bool authPage(int role) {
    const char* roleName = role == 1 ? "Admin" : role == 2 ? "Doctor"
                                                           : "Patient";
    int color = role == 1 ? ACCENT2 : role == 2 ? WARN
                                                : ACCENT;
    bool signUp = false;
    string err = "";
    while (true) {
        int used = role == 1 ? (hasAdmin ? 1 : 0) : role == 2 ? doctorCount
                                                              : patientCount;
        int cap = role == 1 ? MAX_ADMINS : role == 2 ? MAX_DOCTORS
                                                     : MAX_PATIENTS;
        bool full = used >= cap;

        clearHot();
        setbkcolor(BG);
        cleardevice();
        topbar("", "");
        button(24, 72, "< Back", false, 27);
        int x1 = W / 2 - 240, x2 = W / 2 + 240, y1 = 70, y2 = 660;
        box(x1, y1, x2, y2, BG2, EDGE);
        box(x1, y1, x2, y1 + 5, color, -1);
        textCenter(W / 2, y1 + 25, string(roleName) + (signUp ? " Sign Up" : " Login"), 3, TEXT1, BG2);
        textCenter(W / 2, y1 + 65, "Accounts: " + num(used) + " / " + num(cap), 1, TEXT2, BG2);

        box(x1 + 20, 165, x2 - 20, 200, BG3, -1); // Login / Sign Up tabs
        box(signUp ? W / 2 : x1 + 24, 169, signUp ? x2 - 24 : W / 2, 196, color, -1);
        textCenter((x1 + W / 2) / 2, 173, "Login", 1, signUp ? TEXT2 : BLACK, signUp ? BG3 : color);
        textCenter((W / 2 + x2) / 2, 173, "Sign Up", 1, signUp ? BLACK : TEXT2, signUp ? color : BG3);
        addHot(x1 + 20, 165, W / 2, 200, 'l');
        addHot(W / 2, 165, x2 - 20, 200, 's');

        if (!signUp) {
            text(x1 + 30, 225, "EMAIL", 1, TEXT2, BG2);
            box(x1 + 30, 245, x2 - 30, 279, BG3, EDGE);
            text(x1 + 30, 300, "PASSWORD", 1, TEXT2, BG2);
            box(x1 + 30, 320, x2 - 30, 354, BG3, EDGE);
            box(x1 + 30, 380, x2 - 30, 415, color, -1);
            textCenter(W / 2, 388, "Login", 1, BLACK, color);
            addHot(x1 + 30, 245, x2 - 30, 415, 13);
            box(x1 + 30, 440, x2 - 30, 500, BG3, -1);
            string demo = role == 1 ? "No admin yet? Use Sign Up (only 1 allowed)." : role == 2 ? "Demo: sara@lynk.pk / 1234"
                                                                                                : "Demo: ayesha@lynk.pk / 1234";
            text(x1 + 42, 460, demo, 1, TEXT2, BG3);
        } else if (full) {
            box(x1 + 30, 230, x2 - 30, 300, RED_DIM, REDC);
            textCenter(W / 2, 245, "Sign-up limit reached", 2, REDC, RED_DIM);
            textCenter(W / 2, 273, "Only " + num(cap) + " " + roleName + " account(s) are allowed.", 1, TEXT1, RED_DIM);
        } else {
            text(x1 + 30, 230, "Fill in the form to create your account.", 1, TEXT2, BG2);
            box(x1 + 30, 265, x2 - 30, 300, color, -1);
            textCenter(W / 2, 273, "Create account", 1, BLACK, color);
            addHot(x1 + 30, 265, x2 - 30, 300, 13);
        }
        if (err != "")
            textCenter(W / 2, y2 - 40, err, 1, REDC, BG2);

        int c = waitKey();
        if (c == 27)
            return false;
        if (c == 'l') {
            signUp = false;
            err = "";
        }
        if (c == 's') {
            signUp = true;
            err = "";
        }
        if (c != 13)
            continue;
        err = "";

        int fx = x1 + 30, fw = x2 - x1 - 60;
        if (!signUp) { // ---------- login ----------
            string email = lowerCase(field("Email", fx, 225, fw, false, 40, false, BG2));
            if (email == "")
                continue;
            string pass = field("Password", fx, 300, fw, false, 20, true, BG2);
            if (pass == "")
                continue;
            if (role == 1 && hasAdmin && email == admin.email && pass == admin.password)
                return true;
            if (role == 2) {
                int* i = doctorByEmail.find(email); // hash table lookup
                if (i && doctors[*i].password == pass) {
                    loggedId = doctors[*i].id;
                    return true;
                }
            }
            if (role == 3) {
                int* i = patientByEmail.find(email); // hash table lookup
                if (i && patients[*i].password == pass) {
                    loggedId = patients[*i].id;
                    return true;
                }
            }
            err = "Wrong email or password.";
        } else if (!full) { // ---------- sign up ----------
            box(x1 + 10, 215, x2 - 10, y2 - 10, BG2, -1);
            string name = field("Full name", fx, 220, fw, false, 25, false, BG2);
            if (name == "")
                continue;
            string email = lowerCase(field("Email", fx, 290, fw, false, 40, false, BG2));
            if (email == "")
                continue;
            if (email.find('@') == string::npos) {
                err = "Please enter a valid email.";
                continue;
            }
            if (doctorByEmail.find(email) || patientByEmail.find(email) || (hasAdmin && admin.email == email)) {
                err = "This email is already registered.";
                continue;
            }
            if (role == 1) {
                string pass = field("Password (4+ characters)", fx, 360, fw, false, 20, true, BG2);
                if ((int)pass.size() < 4) {
                    err = "Password must have at least 4 characters.";
                    continue;
                }
                admin.name = name;
                admin.email = email;
                admin.password = pass;
                hasAdmin = true;
            } else if (role == 2) {
                string spec = field("Specialty", fx, 360, fw, false, 25, false, BG2);
                if (spec == "")
                    continue;
                string pass = field("Password (4+ characters)", fx, 430, fw, false, 20, true, BG2);
                if ((int)pass.size() < 4) {
                    err = "Password must have at least 4 characters.";
                    continue;
                }
                Doctor d;
                d.id = doctorCount + 1;
                d.name = name;
                d.email = email;
                d.password = pass;
                d.specialty = spec;
                d.ratingSum = 0;
                d.ratingCount = 0;
                addDoctor(d); // array + hash tables
                loggedId = d.id;
            } else {
                int age = numberField("Age", fx, 360, fw, 1, 110, BG2);
                if (age == 0)
                    continue;
                string diag = field("Diagnosis", fx, 430, fw, false, 30, false, BG2);
                if (diag == "")
                    continue;
                string pass = field("Password (4+ characters)", fx, 500, fw, false, 20, true, BG2);
                if ((int)pass.size() < 4) {
                    err = "Password must have at least 4 characters.";
                    continue;
                }
                Patient p;
                p.id = 101 + patientCount;
                p.age = age;
                p.name = name;
                p.email = email;
                p.password = pass;
                p.diagnosis = diag;
                p.history = NULL;
                p.sessions = 0;
                addPatient(p);
                loggedId = p.id;
            }
            saveAll();
            say("Account created. Welcome, " + name + "!", true);
            return true;
        }
    }
}

// ======================= BENCHMARK TAB (Admin) =======================

void drawBenchmarkTab(int k) {
    const char* sizeNames[4] = {"10,000", "25,000", "50,000", "100,000"};
    card(20, 115, W - 20, H - 45, "Benchmark - N = " + string(sizeNames[k]) + "  (time in ms, memory in MB)");
    int x = W - 470;
    x += button(x, 125, "[R] Run", true) + 10;
    x += button(x, 125, "[C] Charts", false) + 10;
    button(x, 125, "[E] Export data", false);
    if (!haveResults) {
        text(40, 200, "Not run yet. Press Run - it takes about 1 minute.", 2, TEXT2, BG2);
        text(40, 240, "It loads 10k, 25k, 50k and 100k appointments into each structure, in random and", 1, TEXT2, BG2);
        text(40, 262, "sorted order, then times searches, bookings, schedules and cancellations,", 1, TEXT2, BG2);
        text(40, 284, "and measures the peak memory of each structure.", 1, TEXT2, BG2);
        return;
    }
    button(40, 160, "<", false, 1075); // choose N
    text(80, 165, "N = " + string(sizeNames[k]), 2, ACCENT, BG2);
    button(260, 160, ">", false, 1077);

    const char* cols[8] = {"STRUCTURE", "LOAD", "SEARCH", "BOOK", "SCHEDULE", "CANCEL", "HEIGHT", "RAM MB"};
    int cx[8] = {40, 290, 400, 510, 620, 740, 850, 950};
    for (int c = 0; c < 8; c++)
        text(cx[c], 210, cols[c], 1, TEXT2, BG2);
    const char* names[4] = {"Linked List", "BST", "AVL", "Hash Table"};
    const char* orders[2] = {"random", "sorted"};
    int show[4] = {0, 1, 3, 2}; // rows: List, BST, Hash, then AVL
    for (int o = 0; o < 2; o++)
        for (int row = 0; row < 4; row++) {
            int s = show[row];
            int y = 242 + (o * 4 + row) * 33 + o * 12;
            setcolor(EDGE);
            line(40, y - 6, W - 40, y - 6);
            char cell[40];
            sprintf(cell, "%s (%s)", names[s], orders[o]);
            text(cx[0], y, cell, 1, s == 2 ? ACCENT : TEXT1, BG2);
            for (int op = 0; op < 5; op++) {
                double v = results[o][k][s][op];
                if (v < 0)
                    strcpy(cell, "-");
                else
                    sprintf(cell, v < 10 ? "%.3f" : "%.1f", v);
                text(cx[op + 1], y, cell, 1, TEXT1, BG2);
            }
            text(cx[6], y, heights[o][k][s] < 0 ? string("-") : num(heights[o][k][s]), 1, TEXT1, BG2);
            sprintf(cell, "%.2f", peakMB[o][k][s]);
            text(cx[7], y, cell, 1, TEXT1, BG2);
        }
    text(40, H - 80, "Saved in benchmarks/results.csv.   All 4 structures gave the same answers in every run.", 1, ACCENT, BG2);
}

const char* ADMIN_TABS[6] = {"Overview", "People", "Slots", "Sessions", "Reviews", "Benchmark"};

// 5 line charts: how each measurement grows from N = 10k to 100k
void showCharts() {
    const char* titles[5] = {"5,000 searches - random order", "Loading N appointments - SORTED order (BST worst case)",
                             "2,000 doctor-day schedules - random order", "Peak memory of each structure - random order",
                             "Tree height - random vs sorted order"};
    const char* units[5] = {"time (ms)", "time (ms)", "time (ms)", "memory (MB)", "height (levels)"};
    const char* structNames[4] = {"Linked List", "BST", "AVL", "Hash Table"};
    const char* heightNames[4] = {"BST random", "BST sorted", "AVL random", "AVL sorted"};
    int colors[4] = {REDC, WARN, ACCENT, ACCENT2};
    int order[5] = {0, 1, 0, 0, 0}, op[5] = {1, 0, 3, -1, -1};
    for (int p = 0; p < 5; p++) {
        double v[4][4];
        for (int l = 0; l < 4; l++)
            for (int k = 0; k < 4; k++) {
                if (p == 4)
                    v[l][k] = heights[l % 2][k][1 + l / 2]; // BST/AVL, random/sorted
                else if (p == 3)
                    v[l][k] = peakMB[0][k][l];
                else
                    v[l][k] = results[order[p]][k][l][op[p]];
            }
        page("Admin", admin.name, ADMIN_TABS, 6, 5);
        drawLineChart(20, 115, W - 20, H - 45, titles[p], units[p], v, 4,
                      p == 4 ? heightNames : structNames, colors, p != 3);
        int x = W - 330;
        x += button(x, 125, "[Enter] Next chart", true) + 10;
        button(x, 125, "[Esc] Back", false);
        hint("Chart " + num(p + 1) + " of 5");
        int c = waitKey();
        if (c == 27)
            return;
        if (c != 13)
            p--;
    }
}

// ======================= ADMIN PORTAL: manage and visualise =======================

struct Counts {
    int available, booked, completed, cancelled;
};

Counts countAll() {
    Counts c = {0, 0, 0, 0};
    listN = 0;
    clinic.forEach(collectAll, NULL); // in-order walk of the AVL tree
    for (int i = 0; i < listN; i++) {
        int s = list[i]->status;
        if (s == AVAILABLE)
            c.available++;
        else if (s == BOOKED)
            c.booked++;
        else if (s == COMPLETED)
            c.completed++;
        else
            c.cancelled++;
    }
    return c;
}

void statCard(int x, int y, int w, const string& label, const string& value, int color) {
    box(x, y, x + w, y + 85, BG2, EDGE);
    box(x, y, x + 4, y + 85, color, -1);
    text(x + 16, y + 12, upper(label), 1, TEXT2, BG2);
    text(x + 16, y + 38, value, 4, TEXT1, BG2);
}

void drawAdminOverview() {
    Counts c = countAll();
    int w = (W - 40 - 50) / 6;
    statCard(20, 115, w, "Doctors", num(doctorCount) + "/" + num(MAX_DOCTORS), WARN);
    statCard(20 + (w + 10), 115, w, "Patients", num(patientCount) + "/" + num(MAX_PATIENTS), ACCENT);
    statCard(20 + 2 * (w + 10), 115, w, "Free slots", num(c.available), ACCENT);
    statCard(20 + 3 * (w + 10), 115, w, "Booked", num(c.booked), ACCENT2);
    statCard(20 + 4 * (w + 10), 115, w, "Completed", num(c.completed), TEXT1);
    statCard(20 + 5 * (w + 10), 115, w, "Cancelled", num(c.cancelled), REDC);

    card(20, 215, 545, H - 45, "Appointments by status"); // bar chart
    int values[4] = {c.available, c.booked, c.completed, c.cancelled};
    int colors[4] = {ACCENT, ACCENT2, TEXT2, REDC};
    const char* names[4] = {"Free", "Booked", "Completed", "Cancelled"};
    int maxV = 1;
    for (int i = 0; i < 4; i++)
        if (values[i] > maxV)
            maxV = values[i];
    int base = H - 95;
    setcolor(EDGE);
    line(50, base, 515, base);
    for (int i = 0; i < 4; i++) {
        int x = 75 + i * 115, h = values[i] * 280 / maxV;
        box(x, base - h, x + 70, base, colors[i], -1);
        textCenter(x + 35, base - h - 22, num(values[i]), 1, TEXT1, BG2);
        textCenter(x + 35, base + 10, names[i], 1, TEXT2, BG2);
    }

    card(555, 215, W - 20, H - 45, "Doctors: average rating and booked load");
    for (int i = 0; i < doctorCount; i++) {
        Doctor& d = doctors[i];
        int y = 260 + i * 72;
        text(575, y, d.name, 2, TEXT1, BG2);
        text(575, y + 26, d.specialty, 1, TEXT2, BG2);
        int avg = d.ratingCount ? (d.ratingSum + d.ratingCount / 2) / d.ratingCount : 0;
        stars(800, y + 2, avg);
        char r[30];
        sprintf(r, "%.1f (%d)", d.ratingCount ? (double)d.ratingSum / d.ratingCount : 0.0, d.ratingCount);
        text(920, y + 2, r, 1, TEXT1, BG2);
        int n = doctorAppointments(d.id), booked = 0;
        for (int k = 0; k < n; k++)
            if (list[k]->status == BOOKED || list[k]->status == COMPLETED)
                booked++;
        box(800, y + 32, 1050, y + 40, BG3, -1);
        if (n > 0)
            box(800, y + 32, 800 + 250 * booked / n, y + 40, WARN, -1);
        text(800, y + 45, num(booked) + " of " + num(n) + " slots used", 1, TEXT2, BG2);
    }
    if (doctorCount == 0)
        text(575, 260, "No doctors yet.", 2, TEXT2, BG2);
}

void drawAdminPeople() {
    card(20, 115, W - 20, 345, "Doctors (" + num(doctorCount) + " / " + num(MAX_DOCTORS) + ")");
    const char* dc[6] = {"ID", "NAME", "SPECIALTY", "EMAIL", "SLOTS", "RATING"};
    int dx[6] = {40, 90, 290, 480, 760, 880};
    for (int i = 0; i < 6; i++)
        text(dx[i], 150, dc[i], 1, TEXT2, BG2);
    for (int i = 0; i < doctorCount; i++) {
        Doctor& d = doctors[i];
        int y = 178 + i * 32;
        setcolor(EDGE);
        line(40, y - 7, W - 40, y - 7);
        text(dx[0], y, num(d.id), 1, TEXT1, BG2);
        text(dx[1], y, d.name, 1, TEXT1, BG2);
        text(dx[2], y, d.specialty, 1, TEXT1, BG2);
        text(dx[3], y, d.email, 1, TEXT2, BG2);
        text(dx[4], y, num(doctorAppointments(d.id)), 1, TEXT1, BG2);
        stars(dx[5], y, d.ratingCount ? (d.ratingSum + d.ratingCount / 2) / d.ratingCount : 0);
    }
    card(20, 355, W - 20, H - 45, "Patients (" + num(patientCount) + " / " + num(MAX_PATIENTS) + ")");
    const char* pc[6] = {"ID", "NAME", "AGE", "DIAGNOSIS", "EMAIL", "SESSIONS"};
    int px[6] = {40, 100, 260, 330, 560, 880};
    for (int i = 0; i < 6; i++)
        text(px[i], 388, pc[i], 1, TEXT2, BG2);
    for (int i = 0; i < patientCount; i++) {
        Patient& p = patients[i];
        int y = 412 + i * 23;
        text(px[0], y, num(p.id), 1, TEXT1, BG2);
        text(px[1], y, p.name, 1, TEXT1, BG2);
        text(px[2], y, num(p.age), 1, TEXT1, BG2);
        text(px[3], y, p.diagnosis, 1, TEXT1, BG2);
        text(px[4], y, p.email, 1, TEXT2, BG2);
        text(px[5], y, num(p.sessions), 1, TEXT1, BG2);
    }
}

void drawAdminSlots(int offset) {
    countAll(); // fills list[] in key order
    card(20, 115, 545, H - 45, "Available slots (created by doctors)");
    card(555, 115, W - 20, H - 45, "Booked slots (by patients)");
    scrollButtons(W - 150, 122);
    int a = 0, b = 0, shownA = 0, shownB = 0;
    for (int i = 0; i < listN; i++) {
        Appointment* x = list[i];
        string when = "Day " + num(x->day) + "  " + slotTime(x->slot);
        if (x->status == AVAILABLE) {
            if (a++ >= offset && shownA < 19) {
                int y = 160 + shownA++ * 24;
                text(40, y, when, 1, TEXT1, BG2);
                text(200, y, doctorName(x->doctor), 1, TEXT2, BG2);
            }
        } else if (x->status == BOOKED) {
            if (b++ >= offset && shownB < 19) {
                int y = 160 + shownB++ * 24;
                text(575, y, when, 1, TEXT1, BG2);
                text(735, y, doctorName(x->doctor), 1, TEXT2, BG2);
                text(900, y, x->patient, 1, ACCENT2, BG2);
            }
        }
    }
    if (a == 0)
        text(40, 160, "No free slots.", 1, TEXT2, BG2);
    if (b == 0)
        text(575, 160, "No booked slots.", 1, TEXT2, BG2);
}

void drawAdminSessions(int offset) {
    countAll();
    card(20, 115, W - 20, H - 45, "Sessions: did they happen? reasons and doctor's notes");
    scrollButtons(W - 150, 122);
    const char* cols[6] = {"WHEN", "DOCTOR", "PATIENT", "STATUS", "HAPPENED?", "REASON / DOCTOR'S NOTE"};
    int cx[6] = {40, 170, 330, 450, 560, 660};
    for (int i = 0; i < 6; i++)
        text(cx[i], 160, cols[i], 1, TEXT2, BG2);
    int k = 0, shown = 0;
    for (int i = 0; i < listN && shown < 17; i++) {
        Appointment* x = list[i];
        if (x->status == AVAILABLE)
            continue;
        if (k++ < offset)
            continue;
        int y = 188 + shown++ * 26;
        setcolor(EDGE);
        line(40, y - 6, W - 40, y - 6);
        text(cx[0], y, "Day " + num(x->day) + " " + slotTime(x->slot), 1, TEXT1, BG2);
        text(cx[1], y, doctorName(x->doctor), 1, TEXT1, BG2);
        text(cx[2], y, x->patient, 1, TEXT1, BG2);
        statusBadge(cx[3], y - 2, x->status);
        if (x->status == COMPLETED)
            badge(cx[4], y - 2, "Yes", ACCENT, TEAL_DIM);
        else if (x->status == CANCELLED)
            badge(cx[4], y - 2, "No", REDC, RED_DIM);
        else
            text(cx[4], y, "Upcoming", 1, TEXT2, BG2);
        if (x->status == CANCELLED)
            text(cx[5], y, fit(x->cancelledBy + ": " + x->reason, 50), 1, REDC, BG2);
        else if (x->status == COMPLETED)
            text(cx[5], y, fit("Note: " + x->note, 50), 1, ACCENT, BG2);
    }
    if (k == 0)
        text(40, 190, "No booked, completed or cancelled sessions yet.", 1, TEXT2, BG2);
}

void drawAdminReviews(int offset) {
    card(20, 115, W - 20, H - 45, "Patient reviews (" + num(reviewCount) + ")");
    scrollButtons(W - 150, 122);
    int shown = 0;
    for (int i = offset; i < reviewCount && shown < 8; i++) {
        Review& r = reviews[i];
        int y = 165 + shown++ * 58;
        box(40, y, W - 40, y + 50, BG3, -1);
        text(55, y + 6, r.patient + "  ->  " + doctorName(r.doctor), 1, TEXT1, BG3);
        stars(W - 170, y + 6, r.rating);
        text(55, y + 27, fit(r.comment, 110), 1, TEXT2, BG3);
    }
    if (reviewCount == 0)
        text(40, 170, "No reviews yet.", 2, TEXT2, BG2);
}

void adminPortal() {
    int tab = 0, offset = 0, sizeIndex = 3; // benchmark table starts at N = 100k
    while (true) {
        page("Admin", admin.name, ADMIN_TABS, 6, tab);
        if (tab == 0)
            drawAdminOverview();
        if (tab == 1)
            drawAdminPeople();
        if (tab == 2)
            drawAdminSlots(offset);
        if (tab == 3)
            drawAdminSessions(offset);
        if (tab == 4)
            drawAdminReviews(offset);
        if (tab == 5)
            drawBenchmarkTab(sizeIndex);
        showHint("Click a tab (or press its number)   |   Esc logs out");
        int c = waitKey();
        if (c == 27)
            return;
        if (c >= '1' && c <= '6') {
            tab = c - '1';
            offset = 0;
            continue;
        }
        if (c == 1072 && offset > 0)
            offset--;
        if (c == 1080)
            offset++;
        if (tab == 5 && c == 'r') {
            box(30, 170, W - 30, H - 55, BG2, -1);
            text(40, 220, "Running Linked List, BST, Hash Table and AVL at N = 10k ... 100k", 2, TEXT1, BG2);
            text(40, 260, "Please wait about 1 minute.", 2, ACCENT, BG2);
            CreateDirectoryA((basePath + "benchmarks").c_str(), NULL);
            runBenchmark();
        }
        if (tab == 5 && c == 'c' && haveResults)
            showCharts();
        if (tab == 5 && c == 1075 && sizeIndex > 0)
            sizeIndex--;
        if (tab == 5 && c == 1077 && sizeIndex < 3)
            sizeIndex++;
        if (tab == 5 && c == 'e') {
            CreateDirectoryA((basePath + "data_scripts").c_str(), NULL);
            if (exportDataset(10000))
                message("Dataset exported", "10,000 sample appointments saved to",
                        "data_scripts/sample_appointments_10k.csv", true);
            else
                message("Export failed", "Could not write the file.", "", false);
        }
    }
}

// ======================= DOCTOR PORTAL =======================

const char* DOCTOR_TABS[4] = {"Schedule", "Sessions", "My Patients", "Reviews"};

// Short gait-cycle animation of the exoskeleton (circular linked list of the 4 phases)
void gaitAnimation(Doctor* d, const string& patient) {
    GaitCycle gait;
    gait.add("HEEL RISE", 10, 150, 40);
    gait.add("TOE OFF", 10, 150, 100);
    gait.add("HEEL STRIKE", 10, 70, 100);
    gait.add("FOOT FLAT", 70, 70, 100);
    Phase* p = gait.now();
    for (int step = 0; step < 8; step++) { // 2 full cycles
        page("Doctor", d->name, DOCTOR_TABS, 4, 1);
        card(20, 115, W - 20, H - 45, "Live session: " + patient);
        drawLeg(p->hip, p->knee, p->ankle, 300, 200);
        text(560, 200, "Cycle " + num(step / 4 + 1) + " of 2", 1, TEXT2, BG2);
        text(560, 230, p->name, 4, ACCENT, BG2);
        text(560, 300, "Hip " + num(p->hip) + " deg", 2, ACCENT, BG2);
        text(560, 335, "Knee " + num(p->knee) + " deg", 2, ACCENT2, BG2);
        text(560, 370, "Ankle " + num(p->ankle) + " deg", 2, WARN, BG2);
        delay(700);
        p = gait.next(); // after FOOT FLAT comes HEEL RISE again
    }
}

// What a doctor can do with one appointment they clicked
void doctorAction(Doctor* d, Appointment* a) {
    string when = "Day " + num(a->day) + " at " + slotTime(a->slot);
    if (a->status == AVAILABLE) {
        if (confirm("Free slot", "Remove the free slot on " + when + "?")) {
            clinic.remove(a->key); // AVL delete
            saveAll();
            say("Slot removed.", true);
        }
        return;
    }
    if (a->status == COMPLETED || a->status == CANCELLED) {
        message(statusName(a->status), a->patient + "  -  " + when,
                a->status == COMPLETED ? "Note: " + a->note : a->cancelledBy + ": " + a->reason, a->status == COMPLETED);
        return;
    }
    dialog("Booked appointment", 160); // BOOKED: run the session or cancel it
    text(dlgX + 20, dlgY + 50, a->patient + "  -  " + when, 2, TEXT1, BG2);
    button(dlgX + 20, dlgY + 105, "[R] Run session", true);
    button(dlgX + 190, dlgY + 105, "[C] Cancel with reason", false);
    button(dlgX + 410, dlgY + 105, "[Esc] Close", false);
    int c = 0;
    while (c != 'r' && c != 'c' && c != 27)
        c = waitKey();
    if (c == 'r') {
        if (!confirm("Run session", "Did the session take place?")) {
            string reason = askText("Why did it not take place?", "Reason (required)", 5, 60);
            if (reason == "")
                return;
            a->status = CANCELLED;
            a->occurred = false;
            a->reason = reason;
            a->cancelledBy = "Doctor";
            saveAll();
            say("Recorded: session did not take place.", true);
            return;
        }
        gaitAnimation(d, a->patient);
        string note = askText("Session note for " + a->patient, "Doctor's note (the patient will see it)", 5, 70);
        if (note == "")
            return;
        a->status = COMPLETED;
        a->occurred = true;
        a->note = note;
        Patient* p = findPatient(a->patientId); // hash table lookup
        if (p)
            addHistory(p, a->day, a->slot, d->id, note); // into the patient's linked list
        saveAll();
        say("Session saved. " + a->patient + " can now see your note.", true);
    } else if (c == 'c') {
        string reason = askText("Cancel appointment", "Reason for cancelling (required)", 5, 60);
        if (reason == "")
            return;
        a->status = CANCELLED;
        a->occurred = false;
        a->reason = reason;
        a->cancelledBy = "Doctor";
        saveAll();
        say("Appointment cancelled. The reason is saved.", true);
    }
}

void drawDoctorSchedule(Doctor* d, int day) {
    card(20, 115, 790, H - 45, "My schedule");
    button(40, 150, "<", false, 1075);
    text(90, 150, "Day " + num(day), 3, TEXT1, BG2);
    button(210, 150, ">", false, 1077);
    button(470, 150, "[A] Add slots for this day", true);
    Appointment* day16[16];
    int n = clinic.range(makeKey(d->id, day, 0), makeKey(d->id, day, 99), day16, 16); // AVL range query
    Appointment* bySlot[16];
    for (int s = 0; s < 16; s++)
        bySlot[s] = NULL;
    for (int i = 0; i < n && i < 16; i++)
        bySlot[day16[i]->slot] = day16[i];
    for (int s = 0; s < 16; s++) { // 4 x 4 clickable grid
        int x = 40 + (s % 4) * 185, y = 200 + (s / 4) * 108;
        Appointment* a = bySlot[s];
        int fill = BG3, edge = EDGE, fg = TEXT2;
        string state = "+ add slot";
        if (a) {
            if (a->status == AVAILABLE) {
                fill = TEAL_DIM;
                edge = ACCENT;
                fg = ACCENT;
                state = "Free";
            }
            if (a->status == BOOKED) {
                fill = BLUE_DIM;
                edge = ACCENT2;
                fg = ACCENT2;
                state = a->patient;
            }
            if (a->status == COMPLETED) {
                fill = BG3;
                edge = TEXT2;
                fg = TEXT1;
                state = "Done: " + a->patient;
            }
            if (a->status == CANCELLED) {
                fill = RED_DIM;
                edge = REDC;
                fg = REDC;
                state = "Cancelled";
            }
        }
        box(x, y, x + 175, y + 98, fill, edge);
        text(x + 12, y + 10, slotTime(s), 2, TEXT1, fill);
        text(x + 12, y + 45, fit(state, 18), 1, fg, fill);
        if (a)
            text(x + 12, y + 68, statusName(a->status), 1, TEXT2, fill);
        addHot(x, y, x + 175, y + 98, 2000 + s);
    }

    card(800, 115, W - 20, H - 45, "New bookings (queue)");
    Queue<int>& q = newBookings[d->id];
    while (!q.empty()) {                        // drop bookings that were already
        Appointment* f = clinic.find(q.peek()); // completed or cancelled
        if (f && f->status == BOOKED)
            break;
        q.dequeue();
    }
    text(820, 155, num(q.size()), 4, TEXT1, BG2);
    text(880, 172, "waiting", 1, TEXT2, BG2);
    if (!q.empty()) {
        Appointment* a = clinic.find(q.peek());
        if (a) {
            text(820, 220, "FIRST IN LINE", 1, TEXT2, BG2);
            text(820, 242, a->patient, 2, ACCENT2, BG2);
            text(820, 272, "Day " + num(a->day) + "  " + slotTime(a->slot), 1, TEXT1, BG2);
        }
        button(820, 305, "[M] Mark as seen", true);
    }
    text(820, 370, "COLOURS", 1, TEXT2, BG2);
    badge(820, 395, "Free", ACCENT, TEAL_DIM);
    badge(890, 395, "Booked", ACCENT2, BLUE_DIM);
    badge(820, 425, "Done", TEXT1, EDGE);
    badge(890, 425, "Cancelled", REDC, RED_DIM);
    text(820, 470, "Click an empty box to", 1, TEXT2, BG2);
    text(820, 490, "create a slot. Click a", 1, TEXT2, BG2);
    text(820, 510, "booked one to run the", 1, TEXT2, BG2);
    text(820, 530, "session or cancel it.", 1, TEXT2, BG2);
}

void drawDoctorSessions(Doctor* d, int offset) {
    int n = doctorAppointments(d->id);
    card(20, 115, W - 20, H - 45, "My appointments with patients  (click a booked one to run or cancel it)");
    scrollButtons(W - 150, 122);
    const char* cols[5] = {"WHEN", "PATIENT", "STATUS", "HAPPENED?", "NOTE / REASON"};
    int cx[5] = {40, 200, 380, 490, 590};
    for (int i = 0; i < 5; i++)
        text(cx[i], 160, cols[i], 1, TEXT2, BG2);
    int k = 0, shown = 0;
    for (int i = 0; i < n && shown < 16; i++) {
        Appointment* a = list[i];
        if (a->status == AVAILABLE)
            continue;
        if (k++ < offset)
            continue;
        int y = 188 + shown * 28;
        setcolor(EDGE);
        line(40, y - 7, W - 40, y - 7);
        if (a->status == BOOKED)
            box(30, y - 6, W - 30, y + 20, BG3, -1);
        int bg = a->status == BOOKED ? BG3 : BG2;
        text(cx[0], y, "Day " + num(a->day) + "  " + slotTime(a->slot), 1, TEXT1, bg);
        text(cx[1], y, a->patient, 1, TEXT1, bg);
        statusBadge(cx[2], y - 2, a->status);
        text(cx[3], y, a->status == COMPLETED ? "Yes" : a->status == CANCELLED ? "No"
                                                                               : "-",
             1, TEXT1, bg);
        if (a->status == COMPLETED)
            text(cx[4], y, fit(a->note, 55), 1, ACCENT, bg);
        if (a->status == CANCELLED)
            text(cx[4], y, fit(a->cancelledBy + ": " + a->reason, 55), 1, REDC, bg);
        addHot(30, y - 6, W - 30, y + 20, 3000 + i);
        shown++;
    }
    if (k == 0)
        text(40, 190, "No patient appointments yet.", 2, TEXT2, BG2);
}

void drawDoctorPatients(Doctor* d) {
    int n = doctorAppointments(d->id);
    card(20, 115, W - 20, H - 45, "My patients  (updates after every session)");
    const char* cols[7] = {"PATIENT", "DIAGNOSIS", "BOOKED", "DONE", "CANCELLED", "LAST", "LATEST NOTE"};
    int cx[7] = {40, 170, 360, 450, 520, 630, 720};
    for (int i = 0; i < 7; i++)
        text(cx[i], 160, cols[i], 1, TEXT2, BG2);
    int row = 0;
    for (int p = 0; p < patientCount; p++) {
        int booked = 0, done = 0, cancelled = 0, lastDay = 0;
        string note = "-";
        for (int i = 0; i < n; i++) {
            Appointment* a = list[i];
            if (a->patientId != patients[p].id)
                continue;
            if (a->status == BOOKED)
                booked++;
            if (a->status == CANCELLED)
                cancelled++;
            if (a->status == COMPLETED) { // list is in time order
                done++;
                lastDay = a->day;
                note = a->note;
            }
        }
        if (booked + done + cancelled == 0)
            continue; // not this doctor's patient
        int y = 192 + row++ * 34;
        setcolor(EDGE);
        line(40, y - 9, W - 40, y - 9);
        text(cx[0], y, patients[p].name, 1, TEXT1, BG2);
        text(cx[1], y, fit(patients[p].diagnosis, 22), 1, TEXT2, BG2);
        text(cx[2], y, num(booked), 1, ACCENT2, BG2);
        text(cx[3], y, num(done), 1, ACCENT, BG2);
        text(cx[4], y, num(cancelled), 1, REDC, BG2);
        text(cx[5], y, lastDay ? "Day " + num(lastDay) : string("-"), 1, TEXT1, BG2);
        text(cx[6], y, fit(note, 40), 1, TEXT1, BG2);
    }
    if (row == 0)
        text(40, 195, "No patients have booked with you yet.", 2, TEXT2, BG2);
}

void drawDoctorReviews(Doctor* d) {
    card(20, 115, 400, H - 45, "My rating");
    double avg = d->ratingCount ? (double)d->ratingSum / d->ratingCount : 0;
    char buf[20];
    sprintf(buf, "%.1f", avg);
    text(40, 160, buf, 4, TEXT1, BG2);
    stars(140, 175, (int)(avg + 0.5));
    text(40, 215, num(d->ratingCount) + " review(s)", 1, TEXT2, BG2);
    card(410, 115, W - 20, H - 45, "What my patients say");
    int shown = 0;
    for (int i = reviewCount - 1; i >= 0 && shown < 8; i--) {
        if (reviews[i].doctor != d->id)
            continue;
        int y = 160 + shown++ * 58;
        box(430, y, W - 40, y + 50, BG3, -1);
        text(445, y + 6, reviews[i].patient, 1, TEXT1, BG3);
        stars(W - 170, y + 6, reviews[i].rating);
        text(445, y + 27, fit(reviews[i].comment, 75), 1, TEXT2, BG3);
    }
    if (shown == 0)
        text(430, 160, "No reviews yet.", 2, TEXT2, BG2);
}

void doctorPortal(Doctor* d) {
    int tab = 0, day = 1, offset = 0;
    while (true) {
        page("Doctor", d->name, DOCTOR_TABS, 4, tab);
        if (tab == 0)
            drawDoctorSchedule(d, day);
        if (tab == 1)
            drawDoctorSessions(d, offset);
        if (tab == 2)
            drawDoctorPatients(d);
        if (tab == 3)
            drawDoctorReviews(d);
        showHint("Click a tab (or press its number)   |   Esc logs out");
        int c = waitKey();
        if (c == 27)
            return;
        if (c >= '1' && c <= '4') {
            tab = c - '1';
            offset = 0;
            continue;
        }
        if (tab == 0) {
            if (c == 1075 && day > 1)
                day--; // < previous day
            if (c == 1077 && day < MAX_DAYS)
                day++; // > next day
            if (c == 'm' && !newBookings[d->id].empty())
                newBookings[d->id].dequeue();
            if (c == 'a') { // create several slots at once
                dialog("Add slots for day " + num(day), 180);
                int from = numberField("From slot (0 = 9:00)", dlgX + 20, dlgY + 45, 240, 0, 15, BG2);
                if (from < 0)
                    continue;
                int to = numberField("To slot (15 = 16:30)", dlgX + 290, dlgY + 45, 240, from, 15, BG2);
                if (to < from)
                    continue;
                int made = 0;
                for (int s = from; s <= to; s++)
                    if (!clinic.find(makeKey(d->id, day, s))) {
                        clinic.insert(makeSlot(d->id, day, s));
                        made++;
                    }
                saveAll();
                say(num(made) + " slot(s) created on day " + num(day) + ".", true);
            }
            if (c >= 2000 && c < 2016) {
                int s = c - 2000;
                Appointment* a = clinic.find(makeKey(d->id, day, s)); // AVL search (conflict check)
                if (!a) {
                    clinic.insert(makeSlot(d->id, day, s));
                    saveAll();
                    say("Slot created: day " + num(day) + " at " + slotTime(s) + ".", true);
                } else
                    doctorAction(d, a);
            }
        }
        if (tab == 1) {
            if (c == 1072 && offset > 0)
                offset--;
            if (c == 1080)
                offset++;
            if (c >= 3000 && c < 6000) {
                doctorAppointments(d->id);
                if (c - 3000 < listN)
                    doctorAction(d, list[c - 3000]);
            }
        }
    }
}

// ======================= PATIENT PORTAL =======================

const char* PATIENT_TABS[4] = {"Book", "My Appointments", "My Progress", "Review"};

void drawPatientBook(int chosen) {
    card(20, 115, 440, H - 45, "1. Choose your doctor");
    for (int i = 0; i < doctorCount; i++) {
        Doctor& d = doctors[i];
        int y = 155 + i * 95;
        bool on = (d.id == chosen);
        int n = doctorAppointments(d.id), free = 0;
        for (int k = 0; k < n; k++)
            if (list[k]->status == AVAILABLE)
                free++;
        box(40, y, 420, y + 85, on ? TEAL_DIM : BG3, on ? ACCENT : BG3);
        text(55, y + 10, d.name, 2, on ? ACCENT : TEXT1, on ? TEAL_DIM : BG3);
        text(55, y + 38, d.specialty, 1, TEXT2, on ? TEAL_DIM : BG3);
        stars(55, y + 60, d.ratingCount ? (d.ratingSum + d.ratingCount / 2) / d.ratingCount : 0);
        text(300, y + 60, num(free) + " free slots", 1, free ? ACCENT : TEXT2, on ? TEAL_DIM : BG3);
        addHot(40, y, 420, y + 85, 4000 + d.id);
    }
    if (doctorCount == 0)
        text(40, 160, "No doctors have signed up yet.", 1, TEXT2, BG2);

    card(450, 115, W - 20, H - 45, "2. Click a free slot to book it");
    if (!chosen) {
        text(470, 160, "Choose a doctor on the left first.", 2, TEXT2, BG2);
        return;
    }
    int n = doctorAppointments(chosen), shown = 0;
    for (int i = 0; i < n && shown < 18; i++) {
        Appointment* a = list[i];
        if (a->status != AVAILABLE)
            continue;
        int x = 470 + (shown % 3) * 205, y = 160 + (shown / 3) * 75;
        box(x, y, x + 190, y + 62, TEAL_DIM, ACCENT);
        text(x + 12, y + 8, "Day " + num(a->day), 2, TEXT1, TEAL_DIM);
        text(x + 12, y + 36, slotTime(a->slot), 1, ACCENT, TEAL_DIM);
        addHot(x, y, x + 190, y + 62, 3000 + i);
        shown++;
    }
    if (shown == 0)
        text(470, 160, doctorName(chosen) + " has no free slots right now.", 1, TEXT2, BG2);
}

// One patient's appointments, collected from the AVL tree
int myAppointments(Patient* p, Appointment* out[], int max) {
    listN = 0;
    clinic.forEach(collectAll, NULL);
    int n = 0;
    for (int i = 0; i < listN && n < max; i++)
        if (list[i]->patientId == p->id && list[i]->status != AVAILABLE)
            out[n++] = list[i];
    return n;
}

void drawPatientAppointments(Patient* p) {
    Appointment* mine[16];
    int n = myAppointments(p, mine, 16);
    card(20, 115, W - 20, H - 45, "My appointments  (click a booked one to cancel it)");
    const char* cols[5] = {"WHEN", "DOCTOR", "STATUS", "HAPPENED?", "DOCTOR'S NOTE / REASON"};
    int cx[5] = {40, 200, 400, 510, 610};
    for (int i = 0; i < 5; i++)
        text(cx[i], 160, cols[i], 1, TEXT2, BG2);
    for (int i = 0; i < n; i++) {
        Appointment* a = mine[i];
        int y = 188 + i * 28;
        int bg = a->status == BOOKED ? BG3 : BG2;
        if (a->status == BOOKED)
            box(30, y - 6, W - 30, y + 20, BG3, -1);
        setcolor(EDGE);
        line(40, y - 7, W - 40, y - 7);
        text(cx[0], y, "Day " + num(a->day) + "  " + slotTime(a->slot), 1, TEXT1, bg);
        text(cx[1], y, doctorName(a->doctor), 1, TEXT1, bg);
        statusBadge(cx[2], y - 2, a->status);
        text(cx[3], y, a->status == COMPLETED ? "Yes" : a->status == CANCELLED ? "No"
                                                                               : "-",
             1, TEXT1, bg);
        if (a->status == COMPLETED)
            text(cx[4], y, fit(a->note, 52), 1, ACCENT, bg);
        if (a->status == CANCELLED)
            text(cx[4], y, fit(a->cancelledBy + ": " + a->reason, 52), 1, REDC, bg);
        addHot(30, y - 6, W - 30, y + 20, 3000 + i);
    }
    if (n == 0)
        text(40, 190, "No appointments yet. Book one in the Book tab.", 2, TEXT2, BG2);
}

void drawPatientProgress(Patient* p) {
    Appointment* mine[60];
    int n = myAppointments(p, mine, 60), upcoming = 0, cancelled = 0;
    for (int i = 0; i < n; i++) {
        if (mine[i]->status == BOOKED)
            upcoming++;
        if (mine[i]->status == CANCELLED)
            cancelled++;
    }
    int w = (W - 40 - 30) / 4;
    statCard(20, 115, w, "Sessions done", num(p->sessions), ACCENT);
    statCard(20 + (w + 10), 115, w, "Upcoming", num(upcoming), ACCENT2);
    statCard(20 + 2 * (w + 10), 115, w, "Cancelled", num(cancelled), REDC);
    statCard(20 + 3 * (w + 10), 115, w, "Diagnosis", "", WARN);
    text(20 + 3 * (w + 10) + 16, 160, fit(p->diagnosis, 26), 2, TEXT1, BG2);

    card(20, 215, W - 20, H - 45, "My session history and doctor's notes (newest first)");
    int i = 0;
    for (Session* s = p->history; s && i < 6; s = s->next, i++) { // walk the linked list
        int y = 255 + i * 65;
        setcolor(ACCENT);
        setfillstyle(SOLID_FILL, ACCENT);
        fillellipse(50, y + 12, 6, 6); // timeline dot
        if (s->next && i < 5) {
            setcolor(EDGE);
            line(50, y + 20, 50, y + 65);
        }
        text(70, y, "Session " + num(p->sessions - i) + "  -  Day " + num(s->day) + " at " + slotTime(s->slot) + "  -  " + doctorName(s->doctor), 1, TEXT1, BG2);
        text(70, y + 24, fit(s->note, 110), 1, ACCENT, BG2);
    }
    if (!p->history)
        text(40, 255, "No sessions yet - your doctor's notes will appear here.", 2, TEXT2, BG2);
}

void drawPatientReview(Patient* p, int chosen, int rating) {
    card(20, 115, 440, H - 45, "1. Choose a doctor you have seen");
    Appointment* mine[60];
    int n = myAppointments(p, mine, 60), shown = 0;
    for (int i = 0; i < doctorCount; i++) {
        bool seen = false;
        for (int k = 0; k < n; k++)
            if (mine[k]->doctor == doctors[i].id && mine[k]->status == COMPLETED)
                seen = true;
        if (!seen)
            continue;
        int y = 155 + shown++ * 70;
        bool on = (doctors[i].id == chosen);
        box(40, y, 420, y + 60, on ? TEAL_DIM : BG3, on ? ACCENT : BG3);
        text(55, y + 10, doctors[i].name, 2, on ? ACCENT : TEXT1, on ? TEAL_DIM : BG3);
        text(55, y + 36, doctors[i].specialty, 1, TEXT2, on ? TEAL_DIM : BG3);
        addHot(40, y, 420, y + 60, 4000 + doctors[i].id);
    }
    if (shown == 0)
        text(40, 160, "You can review a doctor after a completed session.", 1, TEXT2, BG2);

    card(450, 115, W - 20, H - 45, "2. Your rating and comment");
    if (!chosen) {
        text(470, 160, "Choose a doctor on the left first.", 2, TEXT2, BG2);
        return;
    }
    text(470, 160, "Click the stars:", 1, TEXT2, BG2);
    for (int s = 1; s <= 5; s++) { // big clickable stars
        int x = 470 + (s - 1) * 55;
        box(x, 185, x + 48, 233, s <= rating ? WARN_DIM : BG3, s <= rating ? WARN : EDGE);
        textCenter(x + 24, 195, num(s), 2, s <= rating ? WARN : TEXT2, s <= rating ? WARN_DIM : BG3);
        addHot(x, 185, x + 48, 233, 5000 + s);
    }
    if (rating)
        stars(780, 200, rating);
    button(470, 260, "[W] Write comment and submit", true);

    text(470, 330, "MY EARLIER REVIEWS", 1, TEXT2, BG2);
    int k = 0;
    for (int i = reviewCount - 1; i >= 0 && k < 5; i--) {
        if (reviews[i].patientId != p->id)
            continue;
        int y = 355 + k++ * 50;
        text(470, y, doctorName(reviews[i].doctor), 1, TEXT1, BG2);
        stars(700, y, reviews[i].rating);
        text(470, y + 22, fit(reviews[i].comment, 70), 1, TEXT2, BG2);
    }
}

void patientPortal(Patient* p) {
    int tab = 0, chosenDoctor = 0, rating = 0;
    while (true) {
        page("Patient", p->name, PATIENT_TABS, 4, tab);
        if (tab == 0)
            drawPatientBook(chosenDoctor);
        if (tab == 1)
            drawPatientAppointments(p);
        if (tab == 2)
            drawPatientProgress(p);
        if (tab == 3)
            drawPatientReview(p, chosenDoctor, rating);
        showHint("Click a tab (or press its number)   |   Esc logs out");
        int c = waitKey();
        if (c == 27)
            return;
        if (c >= '1' && c <= '4') {
            tab = c - '1';
            chosenDoctor = 0;
            rating = 0;
            continue;
        }
        if (c >= 4000 && c < 5000) {
            chosenDoctor = c - 4000;
            continue;
        }

        if (tab == 0 && c >= 3000 && c < 4000 && chosenDoctor) { // book a free slot
            doctorAppointments(chosenDoctor);
            if (c - 3000 >= listN)
                continue;
            Appointment* a = list[c - 3000];
            if (a->status != AVAILABLE) {
                say("Sorry, that slot was just taken.", false);
                continue;
            }
            if (!confirm("Book appointment", "Book " + doctorName(a->doctor) + " on day " + num(a->day) + " at " + slotTime(a->slot) + "?"))
                continue;
            a->status = BOOKED;
            a->patientId = p->id;
            a->patient = p->name;
            newBookings[a->doctor].enqueue(a->key); // tell the doctor (queue)
            saveAll();
            say("Booked! See it in My Appointments.", true);
        }
        if (tab == 1 && c >= 3000 && c < 4000) { // cancel a booking
            Appointment* mine[16];
            int n = myAppointments(p, mine, 16);
            if (c - 3000 >= n)
                continue;
            Appointment* a = mine[c - 3000];
            if (a->status == COMPLETED) {
                message("Doctor's note", doctorName(a->doctor) + "  -  Day " + num(a->day), a->note, true);
                continue;
            }
            if (a->status != BOOKED)
                continue;
            string reason = askText("Cancel appointment", "Reason for cancelling (required)", 5, 60);
            if (reason == "")
                continue;
            a->status = CANCELLED;
            a->occurred = false;
            a->reason = reason;
            a->cancelledBy = "Patient";
            saveAll();
            say("Appointment cancelled. Your reason is saved.", true);
        }
        if (tab == 3 && c >= 5000 && c <= 5005)
            rating = c - 5000;
        if (tab == 3 && c == 'w' && chosenDoctor) {
            if (rating == 0) {
                say("Please click the stars first.", false);
                continue;
            }
            string comment = askText("Review " + doctorName(chosenDoctor), "Your comment", 3, 80);
            if (comment == "" || reviewCount >= 300)
                continue;
            Review& r = reviews[reviewCount++];
            r.doctor = chosenDoctor;
            r.patientId = p->id;
            r.patient = p->name;
            r.rating = rating;
            r.comment = comment;
            Doctor* d = findDoctor(chosenDoctor);
            if (d) {
                d->ratingSum += rating;
                d->ratingCount++;
            }
            saveAll();
            say("Thank you! Your review was sent.", true);
            rating = 0;
        }
    }
}

// ======================= MAIN =======================

int main() {
    initwindow(W, H, "LYNK - Rehabilitation Portal");
    FILE* t = fopen("../README.md", "r"); // running from inside src/? then keep
    if (t) {                              // data in the project folder
        fclose(t);
        basePath = "../";
    }
    loadAll();
    loadResults(); // old benchmark results, if saved

    while (true) {
        int role = landing();
        if (role == 0)
            break;
        if (!authPage(role))
            continue;
        if (role == 1)
            adminPortal();
        if (role == 2) {
            Doctor* d = findDoctor(loggedId);
            if (d)
                doctorPortal(d);
        }
        if (role == 3) {
            Patient* p = findPatient(loggedId);
            if (p)
                patientPortal(p);
        }
    }
    saveAll();
    closegraph();
    return 0;
}
