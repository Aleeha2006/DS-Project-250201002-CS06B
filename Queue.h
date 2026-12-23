// Queue.h - FIFO queue (linked list) for appointment requests waiting for the doctor
// The request that arrived first is reviewed first.   front -> [r1] -> [r2] -> [r3] <- back
// enqueue O(1)   dequeue O(1)
#pragma once
#include <cstdlib>

template <class T>
class Queue {
    struct Node {
        T value;
        Node* next;
    };
    Node* front;
    Node* back;
    int count;

public:
    Queue() {
        front = back = NULL;
        count = 0;
    }
    ~Queue() {
        while (!empty())
            dequeue();
    }

    void enqueue(const T& v) {
        Node* n = new Node;
        n->value = v;
        n->next = NULL;
        if (back)
            back->next = n;
        else
            front = n;
        back = n;
        count++;
    }

    T dequeue() { // check empty() first
        Node* n = front;
        T v = n->value;
        front = n->next;
        if (!front)
            back = NULL;
        delete n;
        count--;
        return v;
    }

    T& peek() {
        return front->value;
    }

    // Visits every item from front to back (used for saving)
    void forEach(void (*visit)(T&, void*), void* context) {
        for (Node* n = front; n; n = n->next)
            visit(n->value, context);
    }
    bool empty() {
        return front == NULL;
    }
    int size() {
        return count;
    }
};
