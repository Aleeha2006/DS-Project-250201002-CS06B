
#pragma once
#include <cstdlib>
#include <string>
using namespace std;

inline unsigned long hashOf(int key) {
    unsigned int h = (unsigned int)key * 2654435761u;
    h ^= h >> 16;
    return h;
}

inline unsigned long hashOf(const string& key) {      
    unsigned long h = 5381;
    for (int i = 0; i < (int)key.size(); i++) h = h * 33 + (unsigned char)key[i];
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
    long long steps;        
    long long collisions;    


    long long bytes() { return (long long)buckets * sizeof(Node*) + (long long)count * sizeof(Node); }

    HashTable(int bucketCount = 101) {        
        buckets = bucketCount;
        table = new Node*[buckets];
        for (int i = 0; i < buckets; i++) table[i] = NULL;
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
            while (table[i]) { Node* n = table[i]->next; delete table[i]; table[i] = n; }
        count = 0;
    }

    int bucketOf(const K& key) { return (int)(hashOf(key) % buckets); }

    void insert(const K& key, const V& value) {
        int b = bucketOf(key);
        for (Node* n = table[b]; n; n = n->next)
            if (n->key == key) { n->value = value; return; }
        if (table[b]) collisions++;
        Node* n = new Node;
        n->key = key;
        n->value = value;
        n->next = table[b];                   
        table[b] = n;
        count++;
    }

    V* find(const K& key) {
        for (Node* n = table[bucketOf(key)]; n; n = n->next) {
            steps++;
            if (n->key == key) return &n->value;
        }
        return NULL;
    }

    bool remove(const K& key) {
        Node** link = &table[bucketOf(key)];      
        while (*link) {
            steps++;
            if ((*link)->key == key) {
                Node* dead = *link;
                *link = dead->next;               
                delete dead;
                count--;
                return true;
            }
            link = &(*link)->next;
        }
        return false;
    }

    int size() { return count; }

private:
    HashTable(const HashTable&);                
    HashTable& operator=(const HashTable&);
};
