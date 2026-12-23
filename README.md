# Memory Management Simulator

A C++17 simulator that runs the same workload through three heap allocators (First Fit, Best Fit and Buddy System), and compares access patterns through a two-level (L1/L2) LRU cache.

## Results

**Allocators:** 100,000 operations on a 1 MB heap, averaged over 10 random workloads

| Allocator | Search steps per allocation | Internal fragmentation | External fragmentation |
|---|---|---|---|
| First Fit | 87.34 | 0.4% | 38.9% |
| Best Fit | 146.41 | 0.4% | 27.3% |
| Buddy System | 1.06 | 25.9% | 76.9% |

The Buddy System finds a block in about 80x fewer steps than First Fit. The cost is memory: rounding every request up to a power of two leaves about a quarter of the reserved space unused.

**Cache:** 32 KB L1, 256 KB L2, 1 MB array

| Access pattern | L1 hit rate | L2 hit rate | Average cycles |
|---|---|---|---|
| Sequential | 93.8% | 0.0% | 11.0 |
| Random | 3.1% | 22.6% | 90.6 |

Sequential access misses once per 64-byte line and then hits for the other 15 integers. Its L2 hit rate is zero because the array is larger than L2, so each line is evicted before the next pass reaches it.

## Run it

```
make run     # benchmark
make test    # 23 checks
```

Needs `make` and a C++17 compiler. The random generator is seeded, so the output is the same on every run.

## How it works

| File | Contents |
|---|---|
| `src/allocators.hpp` | First Fit and Best Fit search a list of holes. Buddy keeps one free list per block size, splits larger blocks, and merges a freed block with its buddy (`offset XOR size`). |
| `src/cache.hpp` | One set-associative cache level with LRU eviction. L2 is only checked when L1 misses. |
| `src/benchmark.cpp` | Generates the workloads and prints the tables above. |
| `tests/tests.cpp` | Splitting, merging, out of memory, double and invalid frees, LRU order, and a random test that live blocks never overlap. |

## How it is measured

- **Workload:** random allocations and frees of 16 to 4,096 bytes, with live data kept under 70% of the heap.
- **Search step:** one hole checked (First Fit, Best Fit) or one free list checked (Buddy).
- **Internal fragmentation:** 1 − requested bytes ÷ reserved bytes.
- **External fragmentation:** 1 − largest free block ÷ total free bytes.
- **Average cycles:** uses assumed costs of 4 (L1), 12 (L2) and 100 (memory) cycles.

## Limitations

- Search steps leave out the cost of splitting and merging blocks.
- The allocators and the cache are separate parts. The cache is tested with array accesses, not allocator addresses.
- The cache models reads only, so it has no write policy.
- Everything is single-threaded.

## Background

This is a rebuild of an earlier version of the project, written with AI assistance.
