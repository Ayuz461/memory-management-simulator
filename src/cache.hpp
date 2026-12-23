// One level of a set-associative cache with LRU eviction.
// L1 and L2 are two objects of this class; L2 is only asked when L1 misses.
#pragma once

#include <cstddef>
#include <list>
#include <vector>

class Cache {
    long lineSize, sets;
    std::size_t ways;
    std::vector<std::list<long>> data;        // each set: front = most recently used
public:
    long hits = 0, accesses = 0;

    Cache(long bytes, long line, long waysPerSet)
        : lineSize(line), sets(bytes / (line * waysPerSet)), ways(waysPerSet), data(sets) {}

    bool access(long address) {
        ++accesses;
        long line = address / lineSize;
        auto& set = data[line % sets];
        for (auto it = set.begin(); it != set.end(); ++it)
            if (*it == line) {
                set.splice(set.begin(), set, it);   // move to the front
                ++hits;
                return true;
            }
        if (set.size() == ways) set.pop_back();     // evict the least recently used
        set.push_front(line);
        return false;
    }

    double hitRate() const { return accesses ? double(hits) / accesses : 0; }
};
