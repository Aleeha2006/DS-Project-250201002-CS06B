// GaitCycle.h - the 4 walking phases of exoskeleton therapy, in a CIRCULAR linked list
//
//   HEEL RISE -> TOE OFF -> HEEL STRIKE -> FOOT FLAT --+
//       ^                                              |
//       +----------------------------------------------+
//
// The last phase points back to the first, so the walking loop never ends: next() keeps going round.
#pragma once
#include <cstdlib>

struct Phase {
    const char* name;
    int hip, knee, ankle; // target joint angles (degrees)
    Phase* next;
};

class GaitCycle {
    Phase* current;
    int count;

public:
    GaitCycle() {
        current = NULL;
        count = 0;
    }
    ~GaitCycle() {
        if (!current)
            return;
        Phase* start = current;
        Phase* p = start->next;
        while (p != start) {
            Phase* n = p->next;
            delete p;
            p = n;
        }
        delete start;
    }

    // Adds a phase at the end of the circle
    void add(const char* name, int hip, int knee, int ankle) {
        Phase* n = new Phase;
        n->name = name;
        n->hip = hip;
        n->knee = knee;
        n->ankle = ankle;
        if (!current) { // one phase points to itself
            n->next = n;
            current = n;
        } else {
            Phase* last = current;
            while (last->next != current)
                last = last->next;
            last->next = n;
            n->next = current;
        }
        count++;
    }

    Phase* now() {
        return current;
    }
    Phase* next() {
        current = current->next;
        return current;
    }
    int size() {
        return count;
    }
};

// Safe joint ranges of the exoskeleton (degrees)
const int HIP_MIN = 10, HIP_MAX = 70;
const int KNEE_MIN = 70, KNEE_MAX = 150;
const int ANKLE_MIN = 40, ANKLE_MAX = 100;
