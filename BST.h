// BST.h - DATA STRUCTURE 2: binary search tree
// average O(log n), worst O(n) when keys arrive sorted (the tree becomes a chain).
// Everything uses LOOPS, not recursion: a 100,000-node chain would crash recursion.
#pragma once
#include "Records.h"

class BST {
    struct Node {
        Appointment data;
        Node* left;
        Node* right;
    };
    Node* root;
    int count;

public:
    long long steps;

    // Memory used = number of nodes x size of one node (for the benchmark's RAM column)
    long long bytes() {
        return (long long)count * sizeof(Node);
    }

    BST() {
        root = NULL;
        count = 0;
        steps = 0;
    }

    ~BST() {
        // Delete with a manual stack (no recursion)
        Node** stack = new Node*[count + 1];
        int top = 0;
        if (root)
            stack[top++] = root;
        while (top > 0) {
            Node* n = stack[--top];
            if (n->left)
                stack[top++] = n->left;
            if (n->right)
                stack[top++] = n->right;
            delete n;
        }
        delete[] stack;
    }

    // Go left if smaller, right if bigger, until an empty spot
    void insert(const Appointment& a) {
        Node* node = new Node;
        node->data = a;
        node->left = node->right = NULL;
        count++;
        if (!root) {
            root = node;
            return;
        }
        Node* cur = root;
        while (true) {
            steps++;
            if (a.key < cur->data.key) {
                if (!cur->left) {
                    cur->left = node;
                    return;
                }
                cur = cur->left;
            } else {
                if (!cur->right) {
                    cur->right = node;
                    return;
                }
                cur = cur->right;
            }
        }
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
        Node* parent = NULL;
        Node* cur = root;
        while (cur && cur->data.key != key) { // 1. find the node
            steps++;
            parent = cur;
            cur = (key < cur->data.key) ? cur->left : cur->right;
        }
        if (!cur)
            return false;
        if (cur->left && cur->right) { // 2. two children:
            Node* sp = cur;            //    copy the smallest node of the
            Node* s = cur->right;      //    right subtree here, delete that one
            while (s->left) {
                steps++;
                sp = s;
                s = s->left;
            }
            cur->data = s->data;
            parent = sp;
            cur = s;
        }
        Node* child = cur->left ? cur->left : cur->right; // 3. now 0 or 1 child
        if (!parent)
            root = child;
        else if (parent->left == cur)
            parent->left = child;
        else
            parent->right = child;
        delete cur;
        count--;
        return true;
    }

    // In-order walk with a manual stack, skipping parts outside [lo, hi]
    int range(int lo, int hi, Appointment** out, int max) {
        Node** stack = new Node*[count + 1];
        int top = 0, found = 0;
        Node* cur = root;
        while (cur || top > 0) {
            while (cur) {
                steps++;
                if (cur->data.key < lo)
                    cur = cur->right; // left side is too small
                else {
                    stack[top++] = cur;
                    cur = cur->left;
                }
            }
            if (top == 0)
                break;
            Node* n = stack[--top];
            if (n->data.key > hi)
                break; // everything after is bigger
            if (out && found < max)
                out[found] = &n->data;
            found++;
            cur = n->right;
        }
        delete[] stack;
        return found;
    }

    // Height = number of levels, counted level by level with an array (no recursion)
    int height() {
        if (!root)
            return 0;
        Node** level = new Node*[count + 1];
        Node** next = new Node*[count + 1];
        int n = 0, levels = 0;
        level[n++] = root;
        while (n > 0) {
            levels++;
            int m = 0;
            for (int i = 0; i < n; i++) {
                if (level[i]->left)
                    next[m++] = level[i]->left;
                if (level[i]->right)
                    next[m++] = level[i]->right;
            }
            Node** t = level;
            level = next;
            next = t;
            n = m;
        }
        delete[] level;
        delete[] next;
        return levels;
    }

    int size() {
        return count;
    }
    const char* name() {
        return "BST";
    }
};
