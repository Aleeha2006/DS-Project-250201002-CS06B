// Records.h - everything the LYNK portal stores
#pragma once
#include <cstdio>
#include <string>
using namespace std;

// Sign-up limits
const int MAX_ADMINS = 1, MAX_DOCTORS = 5, MAX_PATIENTS = 10;
const int MAX_DAYS = 30;

enum Status { AVAILABLE, BOOKED, COMPLETED, CANCELLED };

const char* statusName(int s) {
    const char* names[4] = {"Available", "Booked", "Completed", "Cancelled"};
    return names[s];
}

// A doctor's day has 16 half-hour slots: slot 0 = 9:00, slot 1 = 9:30 ... slot 15 = 16:30.
// A slot exists only after the doctor creates it (status AVAILABLE). A patient then books it.
struct Appointment {
    int key;             // unique number made from doctor + day + slot (see makeKey)
    int doctor;          // doctor ID 1 - 5
    int day;             // 1 - 30
    int slot;            // 0 - 15
    int patientId;       // 0 while the slot is free
    string patient;      // patient name
    int status;          // AVAILABLE, BOOKED, COMPLETED or CANCELLED
    bool occurred;       // did the session take place?
    string note;         // doctor's note after the session
    string reason;       // why it was cancelled
    string cancelledBy;  // "Doctor" or "Patient"
};

// One session in a patient's history. Each patient keeps a LINKED LIST of these (newest first).
struct Session {
    int day, slot, doctor;
    string note;
    Session* next;
};

struct Admin {
    string name, email, password;
};

struct Doctor {
    int id;
    string name, email, password, specialty;
    int ratingSum, ratingCount;
};

struct Patient {
    int id, age;
    string name, email, password, diagnosis;
    Session* history;    // head of the session linked list
    int sessions;
};

struct Review {
    int doctor, patientId, rating;
    string patient, comment;
};

// One number for each (doctor, day, slot). Example: doctor 2, day 12, slot 3 -> 201203
// Doctor comes first, so one doctor's appointments sit next to each other in sorted order,
// and a doctor's whole day is the range makeKey(d, day, 0) ... makeKey(d, day, 99).
int makeKey(int doctor, int day, int slot) {
    return doctor * 100000 + day * 100 + slot;
}

string slotTime(int slot) {
    int minutes = 9 * 60 + slot * 30;
    char buf[16];
    sprintf(buf, "%02d:%02d", minutes / 60, minutes % 60);
    return buf;
}

string lowerCase(string s) {
    for (int i = 0; i < (int)s.size(); i++)
        if (s[i] >= 'A' && s[i] <= 'Z') s[i] = s[i] - 'A' + 'a';
    return s;
}

// Files go in the project folder. main() sets basePath to "../" when it runs from inside src/.
string basePath = "";

FILE* openFile(const char* path, const char* mode) {
    return fopen((basePath + path).c_str(), mode);
}
