// Benchmark.h - runs the SAME operations on every structure and measures them
// Structures: Singly Linked List, BST, Hash Table (registered) + AVL tree (added as the optimized tree)
// Sizes: N = 10k, 25k, 50k, 100k.  Orders: random and sorted.
// Per run (10,000 operations after loading N records):
//   5,000 searches  (half existing, half free slots)
//   2,000 bookings  (conflict check + insert)
//   2,000 doctor-day schedules (range query)
//   1,000 cancellations (remove)
// Measured: time in ms (microsecond timer) and peak RAM in MB used by each structure.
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

// Results kept in memory for the table and charts:
// [order 0=random 1=sorted][size 0=10k 1=25k 2=50k 3=100k][structure][operation]
// structures: 0 LinkedList, 1 BST, 2 AVL, 3 HashTable
// operations: 0 load, 1 search, 2 book, 3 schedule, 4 cancel   (-1 = cannot do it)
const int SIZES[4] = {10000, 25000, 50000, 100000};
const char* STRUCT_NAMES[4] = {"LinkedList", "BST", "AVL", "HashTable"};
const char* OP_NAMES[5] = {"load", "search", "book", "schedule", "cancel"};
double results[2][4][4][5];
double peakMB[2][4][4]; // peak memory of each structure during its run
int heights[2][4][4];   // tree height (-1 for list / hash table)
bool haveResults = false;

// Current time in milliseconds. Windows: QueryPerformanceCounter (counts in microseconds or
// better). clock() only counts whole milliseconds, so fast AVL runs would all show 0 or 1 ms.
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

// The hash table stores (key -> appointment). This small wrapper gives it the same
// functions as the list and the trees, so the SAME test() code can run on all four.
class HashStore {
    HashTable<int, Appointment> table;

public:
    long long steps;
    HashStore()
        : table(100003) {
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
    // A hash table has NO order, so it cannot walk "from lo to hi" like a tree.
    // It must try every possible key in the range one by one (here 100 keys per doctor-day).
    int range(int lo, int hi, Appointment**, int) {
        int found = 0;
        for (int key = lo; key <= hi; key++)
            if (find(key))
                found++;
        return found;
    }
    int size() {
        return table.size();
    }
    int height() { // not a tree
        return -1;
    }
    long long bytes() {
        return table.bytes();
    }
};

// Works for LinkedList, BST, HashStore and AVL because they all have the same functions.
// Returns a checksum so we can check that every structure gave the same answers.
template <class Structure>
long long test(Structure& s, Appointment* data, int n, int days, int o, int k, int id) {
    long long check = 0;
    double* r = results[o][k][id];
    long long peak = 0;

    double t = nowMs(); // 1. load all N records
    for (int i = 0; i < n; i++)
        s.insert(data[i]);
    r[0] = nowMs() - t;
    if (s.bytes() > peak)
        peak = s.bytes();
    heights[o][k][id] = s.height();

    s.steps = 0;
    t = nowMs(); // 2. searches
    for (int i = 0; i < 5000; i++) {
        int key = (i % 2 == 0) ? data[(i * 37) % n].key                  // existing appointment
                               : makeKey(i % 200 + 1, i % days + 1, 20); // slot 20 never exists
        if (s.find(key))
            check++;
    }
    r[1] = nowMs() - t;

    t = nowMs(); // 3. bookings
    for (int i = 0; i < 2000; i++) {
        Appointment a = data[0];
        a.doctor = i % 200 + 1;
        a.day = days + 1 + i / 3200;
        a.slot = (i / 200) % 16;
        a.key = makeKey(a.doctor, a.day, a.slot);
        if (!s.find(a.key)) { // book only if the slot is free
            s.insert(a);
            check++;
        }
    }
    r[2] = nowMs() - t;
    if (s.bytes() > peak)
        peak = s.bytes(); // biggest point: N + 2,000 bookings

    t = nowMs(); // 4. doctor's schedule for one day
    for (int i = 0; i < 2000; i++) {
        int doctor = (i * 13) % 200 + 1, day = (i * 7) % days + 1;
        check += s.range(makeKey(doctor, day, 0), makeKey(doctor, day, 99), NULL, 0);
    }
    r[3] = nowMs() - t;

    t = nowMs(); // 5. cancellations
    for (int i = 0; i < 1000; i++)
        if (s.remove(data[(i * 7919) % n].key))
            check++;
    r[4] = nowMs() - t;

    peakMB[o][k][id] = toMB(peak);
    printf("  %-10s %9.2f %9.2f %9.2f %9.2f %9.2f %7d %8.2f\n", STRUCT_NAMES[id],
           r[0], r[1], r[2], r[3], r[4], heights[o][k][id], peakMB[o][k][id]);
    return check + s.size();
}

// One CSV row per structure / order / N / operation
void saveCsv() {
    fprintf(csv, "structure,order,N,operation,time_ms,height,peak_ram_mb\n");
    for (int o = 0; o < 2; o++)
        for (int k = 0; k < 4; k++)
            for (int id = 0; id < 4; id++)
                for (int op = 0; op < 5; op++)
                    if (results[o][k][id][op] >= 0)
                        fprintf(csv, "%s,%s,%d,%s,%.3f,%d,%.3f\n", STRUCT_NAMES[id], o == 0 ? "random" : "sorted",
                                SIZES[k], OP_NAMES[op], results[o][k][id][op], heights[o][k][id], peakMB[o][k][id]);
}

// Returns true if all 4 structures gave the same answers in every run.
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

// Reads benchmarks/results.csv back, so the table and charts work without running again.
void loadResults() {
    FILE* f = openFile("benchmarks/results.csv", "r");
    if (!f)
        return;
    char line[200], name[30], order[20], op[20];
    int n, height, rows = 0;
    double time, mb;
    if (!fgets(line, sizeof(line), f)) { // skip the header
        fclose(f);
        return;
    }
    while (fgets(line, sizeof(line), f)) {
        if (sscanf(line, "%29[^,],%19[^,],%d,%19[^,],%lf,%d,%lf", name, order, &n, op, &time, &height, &mb) != 7)
            continue;
        int o = (string(order) == "sorted") ? 1 : 0, k = -1, id = -1, p = -1;
        for (int i = 0; i < 4; i++)
            if (SIZES[i] == n)
                k = i;
        for (int i = 0; i < 4; i++)
            if (string(name) == STRUCT_NAMES[i])
                id = i;
        for (int i = 0; i < 5; i++)
            if (string(op) == OP_NAMES[i])
                p = i;
        if (k < 0 || id < 0 || p < 0)
            continue;
        results[o][k][id][p] = time;
        heights[o][k][id] = height;
        peakMB[o][k][id] = mb;
        rows++;
    }
    fclose(f);
    haveResults = (rows == 160); // 2 orders x 4 sizes x 4 structures x 5 operations
}

// Saves N generated appointments as a sample input file (dataset for the GitHub repo)
bool exportDataset(int n) {
    FILE* f = openFile("data_scripts/sample_appointments_10k.csv", "w");
    if (!f)
        return false;
    Appointment* data = new Appointment[n];
    generate(data, n, false);
    fprintf(f, "key,doctor,day,slot,time,patient_id,status\n");
    for (int i = 0; i < n; i++)
        fprintf(f, "%d,%d,%d,%d,%s,%d,%s\n", data[i].key, data[i].doctor, data[i].day, data[i].slot,
                slotTime(data[i].slot).c_str(), data[i].patientId, statusName(data[i].status));
    delete[] data;
    fclose(f);
    return true;
}
