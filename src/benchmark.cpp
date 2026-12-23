// Runs the same random workload through all three allocators, then compares
// sequential and random access through an L1/L2 cache.
// Only raw mt19937 output is used, so every compiler prints the same numbers.

#include <cstdio>
#include <map>
#include <memory>
#include <random>
#include <string>
#include <utility>
#include <vector>

#include "allocators.hpp"
#include "cache.hpp"

const int OPS = 100000;             // allocate/free operations per run
const int SEEDS = 10;               // runs to average over
const double TARGET_LOAD = 0.70;    // live requested bytes stay under 70% of the heap

struct Op { bool alloc; int id; long size; };

std::vector<Op> makeWorkload(int seed) {
    std::mt19937 rng(seed);
    std::vector<Op> ops;
    std::vector<std::pair<int, long>> live;   // id, requested size
    long liveBytes = 0;
    for (int id = 0; (int)ops.size() < OPS;) {
        long size = 16 + long(rng() % 4081);  // 16 to 4096 bytes
        bool room = liveBytes + size <= TARGET_LOAD * HEAP;
        if (live.empty() || (room && rng() % 100 < 60)) {
            ops.push_back({true, id, size});
            live.push_back({id++, size});
            liveBytes += size;
        } else {
            std::size_t k = rng() % live.size();
            ops.push_back({false, live[k].first, 0});
            liveBytes -= live[k].second;
            live[k] = live.back();
            live.pop_back();
        }
    }
    return ops;
}

struct Result { double failed = 0, internal = 0, external = 0, steps = 0; };

Result simulate(Allocator& a, const std::vector<Op>& ops) {
    std::map<int, std::pair<long, long>> where;   // id -> offset, requested size
    long requested = 0, allocs = 0, fails = 0, samples = 0;
    Result r;
    for (std::size_t i = 0; i < ops.size(); ++i) {
        const Op& op = ops[i];
        if (op.alloc) {
            ++allocs;
            long offset = a.allocate(op.size);
            if (offset < 0) ++fails;
            else { where[op.id] = {offset, op.size}; requested += op.size; }
        } else if (auto it = where.find(op.id); it != where.end()) {
            a.release(it->second.first);
            requested -= it->second.second;
            where.erase(it);
        }
        if (i > ops.size() / 10 && i % 100 == 0) {   // skip the warm-up
            long freeBytes = HEAP - a.reserved;
            r.internal += 1.0 - double(requested) / a.reserved;
            if (freeBytes > 0) r.external += 1.0 - double(a.largestFree()) / freeBytes;
            ++samples;
        }
    }
    r.failed = 100.0 * fails / allocs;
    r.internal *= 100.0 / samples;
    r.external *= 100.0 / samples;
    r.steps = double(a.steps) / allocs;
    return r;
}

void benchmarkAllocators() {
    std::printf("Allocators: %d operations x %d seeds, 1 MB heap, 16-4096 byte requests\n",
                OPS, SEEDS);
    std::printf("%-10s %12s %12s %12s %10s\n", "", "steps/alloc", "internal %", "external %",
                "failed %");
    for (std::string name : {"First Fit", "Best Fit", "Buddy"}) {
        Result t;
        for (int seed = 1; seed <= SEEDS; ++seed) {
            std::unique_ptr<Allocator> a;
            if (name == "Buddy") a = std::make_unique<BuddyAllocator>();
            else a = std::make_unique<FitAllocator>(name == "Best Fit");
            Result r = simulate(*a, makeWorkload(seed));
            t.failed += r.failed;
            t.internal += r.internal;
            t.external += r.external;
            t.steps += r.steps;
        }
        std::printf("%-10s %12.2f %12.1f %12.1f %10.3f\n", name.c_str(), t.steps / SEEDS,
                    t.internal / SEEDS, t.external / SEEDS, t.failed / SEEDS);
    }
}

void benchmarkCache() {
    const long L1_TIME = 4, L2_TIME = 12, MEMORY_TIME = 100;  // assumed cycles, not measured
    const long ARRAY = 1 << 20, ACCESSES = 1000000;           // 1 MB array of 4-byte ints
    std::printf("\nCache: 32 KB L1, 256 KB L2, 8-way, 64-byte lines, LRU, 1 MB array\n");
    std::printf("%-12s %8s %8s %12s\n", "", "L1 hit %", "L2 hit %", "avg cycles");
    for (bool random : {false, true}) {
        Cache l1(32 * 1024, 64, 8), l2(256 * 1024, 64, 8);
        std::mt19937 rng(1);
        for (long i = 0; i < ACCESSES; ++i) {
            long index = random ? long(rng() % (ARRAY / 4)) : i % (ARRAY / 4);
            if (!l1.access(index * 4)) l2.access(index * 4);
        }
        double average =
            L1_TIME + (1 - l1.hitRate()) * (L2_TIME + (1 - l2.hitRate()) * MEMORY_TIME);
        std::printf("%-12s %8.1f %8.1f %12.1f\n", random ? "Random" : "Sequential",
                    100 * l1.hitRate(), 100 * l2.hitRate(), average);
    }
}

int main() {
    benchmarkAllocators();
    benchmarkCache();
}
