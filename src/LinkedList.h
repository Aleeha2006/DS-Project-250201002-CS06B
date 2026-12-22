// LinkedList.h - DATA STRUCTURE 1 (baseline): unsorted singly linked list
// insert O(1)   find O(n)   remove O(n)   range O(n)
#pragma once
#include "Records.h"

class LinkedList {
    struct Node {
        Appointment data;
        Node* next;
    };
    Node* head;
    int count;

public:
    long long steps;         // nodes visited (to compare with the trees)

    // Memory used = number of nodes x size of one node (for the benchmark's RAM column)
    long long bytes() { return (long long)count * sizeof(Node); }

    LinkedList() { head = NULL; count = 0; steps = 0; }

    ~LinkedList() {
        while (head) { Node* n = head->next; delete head; head = n; }
    }

    // Add at the front - O(1)
    void insert(const Appointment& a) {
        Node* n = new Node;
        n->data = a;
        n->next = head;
        head = n;
        count++;
    }

    // Walk the list until the key is found - O(n)
    Appointment* find(int key) {
        for (Node* cur = head; cur; cur = cur->next) {
            steps++;
            if (cur->data.key == key) return &cur->data;
        }
        return NULL;
    }

    // Find the node, then link its previous node past it - O(n)
    bool remove(int key) {
        Node* prev = NULL;
        for (Node* cur = head; cur; prev = cur, cur = cur->next) {
            steps++;
            if (cur->data.key == key) {
                if (prev) prev->next = cur->next; else head = cur->next;
                delete cur;
                count--;
                return true;
            }
        }
        return false;
    }

    // Unsorted list: every node must be checked - O(n)
    int range(int lo, int hi, Appointment** out, int max) {
        int found = 0;
        for (Node* cur = head; cur; cur = cur->next) {
            steps++;
            if (cur->data.key >= lo && cur->data.key <= hi) {
                if (out && found < max) out[found] = &cur->data;
                found++;
            }
        }
        return found;
    }

    int size() { return count; }
    int height() { return -1; }
    const char* name() { return "LinkedList"; }
};
