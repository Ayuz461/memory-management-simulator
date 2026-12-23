// First Fit, Best Fit and Buddy System allocators over one simulated heap.
// No real memory is handed out: an "address" is an offset into the heap.
#pragma once

#include <algorithm>
#include <iterator>
#include <map>
#include <set>

const long HEAP = 1 << 20;    // 1 MB simulated heap
const long MIN_BLOCK = 16;    // smallest block, also the alignment

class Allocator {
public:
    virtual ~Allocator() = default;
    virtual long allocate(long size) = 0;     // returns an offset, or -1
    virtual bool release(long offset) = 0;    // false on an invalid or double free
    virtual long largestFree() const = 0;
    long reserved = 0;                        // bytes handed out, including rounding
    long steps = 0;                           // search steps: holes or free lists checked
};

// First Fit takes the first hole that is big enough.
// Best Fit checks every hole and takes the smallest one that is big enough.
class FitAllocator : public Allocator {
    bool best;
    std::map<long, long> freeBlocks;          // offset -> size, in address order
    std::map<long, long> used;                // offset -> size
public:
    explicit FitAllocator(bool bestFit) : best(bestFit) { freeBlocks[0] = HEAP; }

    long allocate(long size) override {
        if (size <= 0 || size > HEAP) return -1;
        size = (size + MIN_BLOCK - 1) / MIN_BLOCK * MIN_BLOCK;
        auto pick = freeBlocks.end();
        for (auto it = freeBlocks.begin(); it != freeBlocks.end(); ++it) {
            ++steps;
            if (it->second < size) continue;
            if (pick == freeBlocks.end() || it->second < pick->second) pick = it;
            if (!best) break;
        }
        if (pick == freeBlocks.end()) return -1;
        long offset = pick->first, left = pick->second - size;
        freeBlocks.erase(pick);
        if (left > 0) freeBlocks[offset + size] = left;
        used[offset] = size;
        reserved += size;
        return offset;
    }

    bool release(long offset) override {
        auto it = used.find(offset);
        if (it == used.end()) return false;
        long size = it->second;
        reserved -= size;
        used.erase(it);
        // merge with the hole after, then with the hole before
        auto next = freeBlocks.lower_bound(offset);
        if (next != freeBlocks.end() && offset + size == next->first) {
            size += next->second;
            next = freeBlocks.erase(next);
        }
        if (next != freeBlocks.begin()) {
            auto prev = std::prev(next);
            if (prev->first + prev->second == offset) {
                prev->second += size;
                return true;
            }
        }
        freeBlocks[offset] = size;
        return true;
    }

    long largestFree() const override {
        long largest = 0;
        for (auto& block : freeBlocks) largest = std::max(largest, block.second);
        return largest;
    }
};

// Buddy System: every block is a power of two, and buddy = offset XOR size.
class BuddyAllocator : public Allocator {
    std::map<long, std::set<long>> freeLists; // block size -> offsets
    std::map<long, long> used;                // offset -> block size
public:
    BuddyAllocator() {
        for (long s = MIN_BLOCK; s <= HEAP; s *= 2) freeLists[s];
        freeLists[HEAP].insert(0);
    }

    long allocate(long size) override {
        if (size <= 0 || size > HEAP) return -1;
        long need = MIN_BLOCK;
        while (need < size) need *= 2;
        long s = need;
        ++steps;
        while (s <= HEAP && freeLists[s].empty()) { s *= 2; ++steps; }
        if (s > HEAP) return -1;
        long offset = *freeLists[s].begin();
        freeLists[s].erase(freeLists[s].begin());
        while (s > need) {                    // split, keep the left half
            s /= 2;
            freeLists[s].insert(offset + s);
        }
        used[offset] = need;
        reserved += need;
        return offset;
    }

    bool release(long offset) override {
        auto it = used.find(offset);
        if (it == used.end()) return false;
        long s = it->second;
        reserved -= s;
        used.erase(it);
        while (s < HEAP) {                    // coalesce while the buddy is free
            long buddy = offset ^ s;
            if (!freeLists[s].erase(buddy)) break;
            offset = std::min(offset, buddy);
            s *= 2;
        }
        freeLists[s].insert(offset);
        return true;
    }

    long largestFree() const override {
        long largest = 0;
        for (auto& list : freeLists)
            if (!list.second.empty()) largest = list.first;
        return largest;
    }
};
