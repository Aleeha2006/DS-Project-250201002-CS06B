// AVL.h - DATA STRUCTURE 3 (optimized): self-balancing AVL tree
// Rule: at every node, height(left) and height(right) differ by at most 1.
// If an insert/remove breaks the rule, a rotation fixes it.
// insert / find / remove O(log n)   range O(log n + k)   - even when keys arrive sorted.
#pragma once
#include "Records.h"

class AVL {
    struct Node {
        Appointment data;
        int height; // leaf = 1
        Node* left;
        Node* right;
    };
    Node* root;
    int count;

    int h(Node* n) {
        return n ? n->height : 0;
    }
    void update(Node* n) {
        int hl = h(n->left), hr = h(n->right);
        n->height = 1 + (hl > hr ? hl : hr);
    }

    // Right rotation: the left child x moves up and y becomes its right child
    Node* rotateRight(Node* y) {
        Node* x = y->left;
        y->left = x->right;
        x->right = y;
        update(y);
        update(x);
        rotations++;
        return x;
    }
    // Left rotation: the right child y moves up and x becomes its left child
    Node* rotateLeft(Node* x) {
        Node* y = x->right;
        x->right = y->left;
        y->left = x;
        update(x);
        update(y);
        rotations++;
        return y;
    }

    // Fix the 4 cases: LL, LR, RR, RL
    Node* balance(Node* n) {
        update(n);
        int bf = h(n->left) - h(n->right);
        if (bf > 1) {                                 // left too tall
            if (h(n->left->left) < h(n->left->right)) // LR
                n->left = rotateLeft(n->left);
            return rotateRight(n); // LL
        }
        if (bf < -1) {                                  // right too tall
            if (h(n->right->right) < h(n->right->left)) // RL
                n->right = rotateRight(n->right);
            return rotateLeft(n); // RR
        }
        return n;
    }

    Node* insertAt(Node* n, const Appointment& a) {
        if (!n) { // empty spot: new leaf
            Node* leaf = new Node;
            leaf->data = a;
            leaf->height = 1;
            leaf->left = leaf->right = NULL;
            return leaf;
        }
        steps++;
        if (a.key < n->data.key)
            n->left = insertAt(n->left, a);
        else
            n->right = insertAt(n->right, a);
        return balance(n);
    }

    Node* removeAt(Node* n, int key, bool& removed) {
        if (!n)
            return NULL;
        steps++;
        if (key < n->data.key)
            n->left = removeAt(n->left, key, removed);
        else if (key > n->data.key)
            n->right = removeAt(n->right, key, removed);
        else {
            removed = true;
            if (!n->left || !n->right) { // 0 or 1 child
                Node* child = n->left ? n->left : n->right;
                delete n;
                return child;
            }
            Node* s = n->right; // 2 children: copy the smallest
            while (s->left)
                s = s->left;   // of the right subtree, then
            n->data = s->data; // remove that one instead
            n->right = removeAt(n->right, s->data.key, removed);
        }
        return balance(n);
    }

    void rangeAt(Node* n, int lo, int hi, Appointment** out, int max, int& found) {
        if (!n)
            return;
        steps++;
        if (lo < n->data.key)
            rangeAt(n->left, lo, hi, out, max, found); // left may have keys >= lo
        if (n->data.key >= lo && n->data.key <= hi) {
            if (out && found < max)
                out[found] = &n->data;
            found++;
        }
        if (hi > n->data.key)
            rangeAt(n->right, lo, hi, out, max, found); // right may have keys <= hi
    }

    void forEachAt(Node* n, void (*visit)(Appointment&, void*), void* context) {
        if (!n)
            return;
        forEachAt(n->left, visit, context); // in-order: smallest key first
        visit(n->data, context);
        forEachAt(n->right, visit, context);
    }

    void destroy(Node* n) {
        if (!n)
            return;
        destroy(n->left);
        destroy(n->right);
        delete n;
    }

public:
    long long steps, rotations;

    // Memory used = number of nodes x size of one node (for the benchmark's RAM column)
    long long bytes() {
        return (long long)count * sizeof(Node);
    }

    AVL() {
        root = NULL;
        count = 0;
        steps = 0;
        rotations = 0;
    }
    ~AVL() {
        destroy(root);
    }

    void insert(const Appointment& a) {
        root = insertAt(root, a);
        count++;
    }

    Appointment* find(int key) {
        Node* cur = root;
        while (cur) {
            steps++;
            if (key == cur->data.key)
                return &cur->data;
            cur = (key < cur->data.key) ? cur->left : cur->right;
        }
        return NULL;
    }

    bool remove(int key) {
        bool removed = false;
        root = removeAt(root, key, removed);
        if (removed)
            count--;
        return removed;
    }

    int range(int lo, int hi, Appointment** out, int max) {
        int found = 0;
        rangeAt(root, lo, hi, out, max, found);
        return found;
    }

    // Calls visit() for every appointment, in key order (used for saving and "my appointments")
    void forEach(void (*visit)(Appointment&, void*), void* context) {
        forEachAt(root, visit, context);
    }

    int size() {
        return count;
    }
    int height() {
        return h(root);
    }
    const char* name() {
        return "AVL";
    }
};
