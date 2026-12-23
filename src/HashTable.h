// HashTable.h - hash table with separate chaining, written from scratch
// Keys can be numbers (IDs) or text (emails).
// LYNK uses it for login (email -> account) and to find a doctor or patient by ID in O(1) on average.
// The benchmark also compares it with the trees: fastest for exact lookups, but it has NO order,
// so it cannot answer range queries like "a doctor's whole day".
#pragma once
#include <cstdlib>
#include <string>
using namespace std;

// Numbers: Knuth's multiplicative hash. Using the key itself would be bad here: appointment
// keys look like doctor x 100000 + day x 100 + slot, so "key % buckets" puts most of them
// into the same few thousand buckets (long chains = slow). Multiplying by a big odd number
// and mixing the high bits spreads them evenly over all buckets.
inline unsigned long hashOf(int key) {
    unsigned int h = (unsigned int)key * 2654435761u;
    h ^= h >> 16;
    return h;
}

inline unsigned long hashOf(const string& key) { // djb2: h = h * 33 + character
    unsigned long h = 5381;
    for (int i = 0; i < (int)key.size(); i++)
        h = h * 33 + (unsigned char)key[i];
    return h;
}

template <class K, class V>
class HashTable {
    struct Node {
        K key;
        V value;
        Node* next;
    };
    Node** table;
    int buckets;
    int count;

public:
    long long steps;      // nodes checked (benchmark counter)
    long long collisions; // inserts that landed in a bucket that was not empty

    // Memory used = the bucket array + every node in the chains
    long long bytes() {
        return (long long)buckets * sizeof(Node*) + (long long)count * sizeof(Node);
    }

    HashTable(int bucketCount = 101) { // a prime number of buckets spreads keys evenly
        buckets = bucketCount;
        table = new Node*[buckets];
        for (int i = 0; i < buckets; i++)
            table[i] = NULL;
        count = 0;
        steps = 0;
        collisions = 0;
    }
    ~HashTable() {
        clear();
        delete[] table;
    }

    void clear() {
        for (int i = 0; i < buckets; i++)
            while (table[i]) {
                Node* n = table[i]->next;
                delete table[i];
                table[i] = n;
            }
        count = 0;
    }

    int bucketOf(const K& key) {
        return (int)(hashOf(key) % buckets);
    }

    // Adds the key, or replaces its value if it is already there
    void insert(const K& key, const V& value) {
        int b = bucketOf(key);
        for (Node* n = table[b]; n; n = n->next)
            if (n->key == key) {
                n->value = value;
                return;
            }
        if (table[b])
            collisions++;
        Node* n = new Node;
        n->key = key;
        n->value = value;
        n->next = table[b]; // add at the front of the chain
        table[b] = n;
        count++;
    }

    V* find(const K& key) {
        for (Node* n = table[bucketOf(key)]; n; n = n->next) {
            steps++;
            if (n->key == key)
                return &n->value;
        }
        return NULL;
    }

    // Removes the key from its chain. Returns false if it was not there.
    bool remove(const K& key) {
        Node** link = &table[bucketOf(key)]; // the pointer that points at the current node
        while (*link) {
            steps++;
            if ((*link)->key == key) {
                Node* dead = *link;
                *link = dead->next; // unlink it from the chain
                delete dead;
                count--;
                return true;
            }
            link = &(*link)->next;
        }
        return false;
    }

    int size() {
        return count;
    }

private:
    HashTable(const HashTable&); // no copying
    HashTable& operator=(const HashTable&);
};
