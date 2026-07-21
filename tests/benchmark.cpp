#include "ConcurrentAllocator.hpp"

#include <chrono>
#include <iostream>
#include <vector>
#include <thread>
#include <cstdlib>
#include <iomanip>

constexpr int kNumThreads = 8;
constexpr int kIterationsPerThread = 500;
constexpr int kBatchSize = 50; // Working set size
constexpr std::size_t kAllocSize = 128; // 128 bytes per block

void benchmark_system_malloc() {
    std::vector<std::thread> threads;
    threads.reserve(kNumThreads);

    for (int t = 0; t < kNumThreads; ++t) {
        threads.emplace_back([]() {
            std::vector<void*> ptrs;
            ptrs.reserve(kBatchSize);

            for (int iter = 0; iter < kIterationsPerThread; ++iter) {
                for (int i = 0; i < kBatchSize; ++i) {
                    void* p = std::malloc(kAllocSize);
                    ptrs.push_back(p);
                }

                for (void* p : ptrs) {
                    std::free(p);
                }
                ptrs.clear();
            }
        });
    }

    for (auto& thread : threads) {
        thread.join();
    }
}

void benchmark_cma_allocator(cma::ConcurrentAllocator& allocator) {
    std::vector<std::thread> threads;
    threads.reserve(kNumThreads);

    for (int t = 0; t < kNumThreads; ++t) {
        threads.emplace_back([&allocator]() {
            std::vector<void*> ptrs;
            ptrs.reserve(kBatchSize);

            for (int iter = 0; iter < kIterationsPerThread; ++iter) {
                for (int i = 0; i < kBatchSize; ++i) {
                    void* p = allocator.allocate(kAllocSize);
                    if (p) {
                        ptrs.push_back(p);
                    }
                }

                for (void* p : ptrs) {
                    allocator.deallocate(p);
                }
                ptrs.clear();
            }
        });
    }

    for (auto& thread : threads) {
        thread.join();
    }
}

int main() {
    std::cout << "====================================================================\n";
    std::cout << "        cma::ConcurrentAllocator Performance Benchmark              \n";
    std::cout << "====================================================================\n";
    std::cout << " Configuration:\n";
    std::cout << "  - Threads: " << kNumThreads << "\n";
    std::cout << "  - Batch Working Set: " << kBatchSize << " blocks\n";
    std::cout << "  - Total Operations: " << (kNumThreads * kIterationsPerThread * kBatchSize * 2) << " (Alloc + Free)\n";
    std::cout << "  - Allocation Block Size: " << kAllocSize << " bytes\n";
    std::cout << "--------------------------------------------------------------------\n";

    // Benchmark system malloc
    auto start_sys = std::chrono::high_resolution_clock::now();
    benchmark_system_malloc();
    auto end_sys = std::chrono::high_resolution_clock::now();
    double duration_sys_ms = std::chrono::duration<double, std::milli>(end_sys - start_sys).count();

    // Benchmark cma allocator
    cma::ConcurrentAllocator allocator(kNumThreads * kBatchSize * (kAllocSize + 64) * 4);
    auto start_cma = std::chrono::high_resolution_clock::now();
    benchmark_cma_allocator(allocator);
    auto end_cma = std::chrono::high_resolution_clock::now();
    double duration_cma_ms = std::chrono::duration<double, std::milli>(end_cma - start_cma).count();

    double total_ops = kNumThreads * kIterationsPerThread * kBatchSize * 2.0;
    double sys_ops_sec = (total_ops / (duration_sys_ms / 1000.0));
    double cma_ops_sec = (total_ops / (duration_cma_ms / 1000.0));

    std::cout << std::fixed << std::setprecision(2);
    std::cout << "\n Benchmark Results:\n";
    std::cout << "  1. System malloc/free:     " << std::setw(8) << duration_sys_ms << " ms | "
              << std::setw(10) << sys_ops_sec << " ops/sec\n";
    std::cout << "  2. cma::ConcurrentAllocator: " << std::setw(8) << duration_cma_ms << " ms | "
              << std::setw(10) << cma_ops_sec << " ops/sec\n";
    std::cout << "====================================================================\n";

    return 0;
}
