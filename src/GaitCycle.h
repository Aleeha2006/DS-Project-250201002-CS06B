
#pragma once
#include <cstdlib>

struct Phase {
    const char* name;
    int hip, knee, ankle;     
    Phase* next;
};

class GaitCycle {
    Phase* current;
    int count;

public:
    GaitCycle() { current = NULL; count = 0; }
    ~GaitCycle() {
        if (!current) return;
        Phase* start = current;
        Phase* p = start->next;
        while (p != start) { Phase* n = p->next; delete p; p = n; }
        delete start;
    }

    void add(const char* name, int hip, int knee, int ankle) {
        Phase* n = new Phase;
        n->name = name; n->hip = hip; n->knee = knee; n->ankle = ankle;
        if (!current) { n->next = n; current = n; }   
        else {
            Phase* last = current;
            while (last->next != current) last = last->next;
            last->next = n;
            n->next = current;
        }
        count++;
    }

    Phase* now() { return current; }
    Phase* next() { current = current->next; return current; }
    int size() { return count; }
};

const int HIP_MIN = 10, HIP_MAX = 70;
const int KNEE_MIN = 70, KNEE_MAX = 150;
const int ANKLE_MIN = 40, ANKLE_MAX = 100;
