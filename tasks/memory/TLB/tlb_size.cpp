#include <chrono>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <iostream>
#include <vector>

// Measure average access time when touching one element per page
// across `num_pages` pages. When num_pages exceeds the TLB size,
// access time jumps because of TLB misses.

static const int PAGE_SIZE = 4096; // 4 KB — standard x86/ARM page
static const int TRIALS = 10;
static const int ACCESSES_PER_TRIAL = 1000000;

double measure(char* mem, int num_pages) {
    // Touch one byte per page in a stride pattern.
    // We iterate many times to amortise measurement overhead.
    volatile char sink = 0;

    // Warm-up pass
    for (int p = 0; p < num_pages; ++p)
        sink = mem[p * PAGE_SIZE];

    double best = 1e18;
    for (int t = 0; t < TRIALS; ++t) {
        auto start = std::chrono::high_resolution_clock::now();
        for (int i = 0; i < ACCESSES_PER_TRIAL; ++i) {
            sink = mem[(i % num_pages) * PAGE_SIZE];
        }
        auto end = std::chrono::high_resolution_clock::now();
        double ns = std::chrono::duration<double, std::nano>(end - start).count();
        double avg = ns / ACCESSES_PER_TRIAL;
        if (avg < best) best = avg;
    }
    return best;
}

int main() {
    // Test from 1 page up to 4096 pages (16 MB worth of pages)
    std::vector<int> page_counts;
    for (int p = 1; p <= 4096; p *= 2)
        page_counts.push_back(p);

    // Allocate enough memory for the largest test
    int max_pages = page_counts.back();
    size_t total = (size_t)max_pages * PAGE_SIZE;
    char* mem = (char*)malloc(total);
    if (!mem) {
        std::cerr << "malloc failed\n";
        return 1;
    }
    // Touch all pages so they are backed by physical memory
    memset(mem, 1, total);

    std::cout << "pages\tns/access\n";
    for (int np : page_counts) {
        double ns = measure(mem, np);
        std::cout << np << "\t" << ns << "\n";
    }

    free(mem);
    return 0;
}
