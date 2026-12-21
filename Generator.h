// Generator.h - makes N fake appointments (same seed = same data every time)
#pragma once
#include <cstdlib>
#include "../src/Records.h"

const int PATIENTS = 5000;

// sorted = true  -> appointments come in key order (doctor 1 first, then doctor 2 ...)
// sorted = false -> same appointments, shuffled into random order
// Returns how many days were used. (Benchmark data: 200 doctors, every appointment BOOKED.)
int generate(Appointment* data, int n, bool sorted) {
    srand(42);
    int days = (n + 3199) / 3200;              // 200 doctors x 16 slots = 3200 per day
    int i = 0;
    for (int d = 1; d <= 200 && i < n; d++)
        for (int day = 1; day <= days && i < n; day++)
            for (int s = 0; s < 16 && i < n; s++) {
                data[i].doctor = d;
                data[i].day = day;
                data[i].slot = s;
                data[i].key = makeKey(d, day, s);
                data[i].patientId = rand() % PATIENTS + 1;
                char name[20];
                sprintf(name, "Patient %d", data[i].patientId);
                data[i].patient = name;
                data[i].status = BOOKED;
                data[i].occurred = false;
                data[i].note = data[i].reason = data[i].cancelledBy = "";
                i++;
            }
    if (!sorted) {                             // Fisher-Yates shuffle
        for (int k = n - 1; k > 0; k--) {
            int j = (int)(((long long)rand() * 32768 + rand()) % (k + 1));
            Appointment t = data[k]; data[k] = data[j]; data[j] = t;
        }
    }
    return days;
}
