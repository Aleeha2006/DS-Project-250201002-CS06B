#pragma once
#include <ctime>
#include "../src/LinkedList.h"
#include "../src/BST.h"
#include "../src/AVL.h"
#include "../src/HashTable.h"
#include "../data_scripts/Generator.h"
#ifndef _WIN32
#include <sys/time.h>
#endif

FILE* csv;

const int SIZES[4] = {10000, 25000, 50000, 100000};
const char* STRUCT_NAMES[4] = {"LinkedList", "BST", "AVL", "HashTable"};
const char* OP_NAMES[5] = {"load", "search", "book", "schedule", "cancel"};
double results[2][4][4][5];
double peakMB[2][4][4];
int heights[2][4][4];
bool haveResults = false;

double nowMs() {
#ifdef _WIN32
    LARGE_INTEGER freq, now;
    QueryPerformanceFrequency(&freq);
    QueryPerformanceCounter(&now);
    return 1000.0 * (double)now.QuadPart / (double)freq.QuadPart;
#else
    timeval tv;
    gettimeofday(&tv, NULL);
    return tv.tv_sec * 1000.0 + tv.tv_usec / 1000.0;
#endif
}

double toMB(long long b) {
    return b / (1024.0 * 1024.0);
}

class HashStore {
    HashTable<int, Appointment> table;
public:
    long long steps;

    HashStore() : table(100003) {
        steps = 0;
    }

    const char* name() {
        return "HashTable";
    }

    void insert(const Appointment& a) {
        table.insert(a.key, a);
    }

    Appointment* find(int key) {
        table.steps = 0;
        Appointment* r = table.find(key);
        steps += table.steps;
        return r;
    }

    bool remove(int key) {
        table.steps = 0;
        bool r = table.remove(key);
        steps += table.steps;
        return r;
    }

    int range(int lo, int hi, Appointment**, int) {
        int found = 0;
        for (int key = lo; key <= hi; key++)
            if (find(key)) found++;
        return found;
    }

    int size() {
        return table.size();
    }

    int height() {
        return -1;
    }

    long long bytes() {
        return table.bytes();
    }
};

template <class Structure>
long long test(Structure& s, Appointment* data, int n, int days, int o, int k, int id) {
    long long check = 0;
    double* r = results[o][k][id];
    long long peak = 0;

    double t = nowMs();
    for (int i = 0; i < n; i++)
        s.insert(data[i]);
    r[0] = nowMs() - t;
    if (s.bytes() > peak)
        peak = s.bytes();
    heights[o][k][id] = s.height();

    s.steps = 0;
    t = nowMs();
    for (int i = 0; i < 5000; i++) {
        int key;
        if (i % 2 == 0)
            key = data[(i * 37) % n].key;
        else
            key = makeKey(i % 200 + 1, i % days + 1, 20);
        if (s.find(key))
            check++;
    }
    r[1] = nowMs() - t;

    t = nowMs();
    for (int i = 0; i < 2000; i++) {
        Appointment a = data[0];
        a.doctor = i % 200 + 1;
        a.day = days + 1 + i / 3200;
        a.slot = (i / 200) % 16;
        a.key = makeKey(a.doctor, a.day, a.slot);
        if (!s.find(a.key)) {
            s.insert(a);
            check++;
        }
    }
    r[2] = nowMs() - t;
    if (s.bytes() > peak)
        peak = s.bytes();

    t = nowMs();
    for (int i = 0; i < 2000; i++) {
        int doctor = (i * 13) % 200 + 1;
        int day = (i * 7) % days + 1;
        check += s.range(makeKey(doctor, day, 0), makeKey(doctor, day, 99), NULL, 0);
    }
    r[3] = nowMs() - t;

    t = nowMs();
    for (int i = 0; i < 1000; i++)
        if (s.remove(data[(i * 7919) % n].key))
            check++;
    r[4] = nowMs() - t;

    peakMB[o][k][id] = toMB(peak);
    printf("  %-10s %9.2f %9.2f %9.2f %9.2f %9.2f %7d %8.2f\n", STRUCT_NAMES[id], r[0], r[1], r[2], r[3], r[4], heights[o][k][id], peakMB[o][k][id]);
    return check + s.size();
}

void saveCsv() {
    fprintf(csv, "structure,order,N,operation,time_ms,height,peak_ram_mb\n");
    for (int o = 0; o < 2; o++)
        for (int k = 0; k < 4; k++)
            for (int id = 0; id < 4; id++)
                for (int op = 0; op < 5; op++)
                    if (results[o][k][id][op] >= 0)
                        fprintf(csv, "%s,%s,%d,%s,%.3f,%d,%.3f\n", STRUCT_NAMES[id], o == 0 ? "random" : "sorted", SIZES[k], OP_NAMES[op], results[o][k][id][op], heights[o][k][id], peakMB[o][k][id]);
}

bool runBenchmark() {
    csv = openFile("benchmarks/results.csv", "w");
    if (!csv)
        return false;
    bool allSame = true;
    for (int o = 0; o < 2; o++) {
        for (int k = 0; k < 4; k++) {
            int n = SIZES[k];
            Appointment* data = new Appointment[n];
            int days = generate(data, n, o == 1);
            printf("\n[%s order] N = %d   (times in ms, memory in MB)\n", o == 0 ? "random" : "sorted", n);
            printf("  %-10s %9s %9s %9s %9s %9s %7s %8s\n", "Structure", "Load", "Search", "Book", "Schedule", "Cancel", "Height", "RAM MB");

            long long c1, c2, c3, c4;
            {
                LinkedList s;
                c1 = test(s, data, n, days, o, k, 0);
            }
            {
                BST s;
                c2 = test(s, data, n, days, o, k, 1);
            }
            {
                HashStore s;
                c3 = test(s, data, n, days, o, k, 3);
            }
            {
                AVL s;
                c4 = test(s, data, n, days, o, k, 2);
            }

            bool same = (c1 == c2 && c2 == c3 && c3 == c4);
            printf("  Same results from all 4 structures: %s\n", same ? "YES" : "NO");
            if (!same)
                allSame = false;
            delete[] data;
        }
    }
    saveCsv();
    fclose(csv);
    haveResults = true;
    printf("\nAll checks passed: %s\nResults saved to benchmarks/results.csv\n", allSame ? "YES" : "NO");
    return allSame;
}

void loadResults() {
    FILE* f = openFile("benchmarks/results.csv", "r");
    if (!f)
        return;
    char line[200], name[30], order[20], op[20];
    int n, height, rows = 0;
    double time, mb;
    if (!fgets(line, sizeof(line), f)) {
        fclose(f);
        return;
    }
    while (fgets(line, sizeof(line), f)) {
        if (sscanf(line, "%29[^,],%19[^,],%d,%19[^,],%lf,%d,%lf", name, order, &n, op, &time, &height, &mb) != 7)
            continue;
        int o = (string(order) == "sorted") ? 1 : 0;
        int k = -1;
        int id = -1;
        int p = -1;
        for (int i = 0; i < 4; i++)
            if (SIZES[i] == n) k = i;
        for (int i = 0; i < 4; i++)
            if (string(name) == STRUCT_NAMES[i]) id = i;
        for (int i = 0; i < 5; i++)
            if (string(op) == OP_NAMES[i]) p = i;
        if (k < 0 || id < 0 || p < 0)
            continue;
        results[o][k][id][p] = time;
        heights[o][k][id] = height;
        peakMB[o][k][id] = mb;
        rows++;
    }
    fclose(f);
    haveResults = (rows == 160);
}

bool exportDataset(int n) {
    FILE* f = openFile("data_scripts/sample_appointments_10k.csv", "w");
    if (!f)
        return false;
    Appointment* data = new Appointment[n];
    generate(data, n, false);
    fprintf(f, "key,doctor,day,slot,time,patient_id,status\n");
    for (int i = 0; i < n; i++)
        fprintf(f, "%d,%d,%d,%d,%s,%d,%s\n", data[i].key, data[i].doctor, data[i].day, data[i].slot, slotTime(data[i].slot).c_str(), data[i].patientId, statusName(data[i].status));
    delete[] data;
    fclose(f);
    return true;
}
