// Plain checks, no test framework. Exits with an error on the first failure.

#include <cstdio>
#include <cstdlib>
#include <iterator>
#include <map>
#include <random>

#include "../src/allocators.hpp"
#include "../src/cache.hpp"

int checksRun = 0;

void check(bool ok, const char* name) {
    ++checksRun;
    if (!ok) { std::printf("FAILED: %s\n", name); std::exit(1); }
}

void testBuddy() {
    BuddyAllocator b;
    long a1 = b.allocate(100);
    check(b.reserved == 128, "buddy rounds 100 up to 128");
    long a2 = b.allocate(128);
    check((a1 ^ 128) == a2, "splitting produces two buddies");
    check(b.release(a1) && b.release(a2), "buddy accepts valid frees");
    check(b.largestFree() == HEAP, "buddy coalesces back to the full heap");
    check(!b.release(a1), "buddy rejects a double free");
    check(!b.release(12345), "buddy rejects an invalid free");
    check(b.allocate(HEAP + 1) == -1, "buddy reports out of memory");
}

void testFit(bool best) {
    FitAllocator f(best);
    long p = f.allocate(1024), q = f.allocate(64);
    long r = f.allocate(256), s = f.allocate(64);
    f.release(p);
    f.release(r);                             // holes: 1024, 256 and the rest of the heap
    long t = f.allocate(200);
    check(t == (best ? r : p), "first/best fit choose the expected hole");
    f.release(q);
    f.release(s);
    f.release(t);
    check(f.largestFree() == HEAP, "fit coalesces back to the full heap");
    check(!f.release(q), "fit rejects a double free");
    check(f.allocate(HEAP + 1) == -1, "fit reports out of memory");
}

// Random allocate/free calls: live blocks must never overlap or leave the heap,
// and freeing everything must give back one full-size block.
void testRandom(Allocator& a) {
    std::mt19937 rng(7);
    std::map<long, long> live;                // offset -> requested size
    bool safe = true;
    for (int i = 0; i < 20000; ++i) {
        if (live.empty() || rng() % 100 < 55) {
            long size = 1 + long(rng() % 4096);
            long offset = a.allocate(size);
            if (offset < 0) continue;         // heap is full, which is allowed
            auto next = live.lower_bound(offset);
            if (offset + size > HEAP) safe = false;
            if (next != live.end() && offset + size > next->first) safe = false;
            if (next != live.begin()) {
                auto prev = std::prev(next);
                if (prev->first + prev->second > offset) safe = false;
            }
            live[offset] = size;
        } else {
            auto victim = std::next(live.begin(), rng() % live.size());
            if (!a.release(victim->first)) safe = false;
            live.erase(victim);
        }
    }
    check(safe, "live blocks never overlap or leave the heap");
    for (auto& block : live) a.release(block.first);
    check(a.reserved == 0 && a.largestFree() == HEAP, "freeing everything restores the heap");
}

void testCache() {
    Cache c(128, 64, 2);                      // one set, two ways
    c.access(0);
    c.access(64);
    c.access(0);                              // line 1 is now the least recently used
    c.access(128);                            // so this evicts line 1
    check(c.access(0), "LRU keeps the recently used line");
    check(!c.access(64), "LRU evicts the least recently used line");
}

int main() {
    testBuddy();
    testFit(false);
    testFit(true);
    FitAllocator first(false), best(true);
    BuddyAllocator buddy;
    testRandom(first);
    testRandom(best);
    testRandom(buddy);
    testCache();
    std::printf("All %d checks passed\n", checksRun);
}
