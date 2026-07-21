#include "ConcurrentAllocator.hpp"
#include "StlAllocator.hpp"

#include <cassert>
#include <iostream>
#include <vector>
#include <thread>
#include <string>
#include <numeric>

void test_basic_allocation() {
    std::cout << "[TEST] Running Basic Allocation & Deallocation...\n";
    cma::ConcurrentAllocator allocator(1024 * 1024); // 1 MB Pool

    int* p1 = static_cast<int*>(allocator.allocate(sizeof(int) * 100));
    assert(p1 != nullptr);
    for (int i = 0; i < 100; ++i) {
        p1[i] = i * 42;
    }
    for (int i = 0; i < 100; ++i) {
        assert(p1[i] == i * 42);
    }

    double* p2 = static_cast<double*>(allocator.allocate(sizeof(double) * 50));
    assert(p2 != nullptr);
    p2[0] = 3.14159;
    p2[49] = 2.71828;
    assert(p2[0] == 3.14159);
    assert(p2[49] == 2.71828);

    allocator.deallocate(p1);
    allocator.deallocate(p2);
    std::cout << " -> PASSED\n";
}

void test_alignment() {
    std::cout << "[TEST] Running Memory Alignment Verification...\n";
    cma::ConcurrentAllocator allocator(512 * 1024);

    void* ptr1 = allocator.allocate(13, 16); // 16-byte alignment
    void* ptr2 = allocator.allocate(77, 32); // 32-byte alignment

    assert(ptr1 != nullptr);
    assert(ptr2 != nullptr);
    assert(reinterpret_cast<std::uintptr_t>(ptr1) % 16 == 0);
    assert(reinterpret_cast<std::uintptr_t>(ptr2) % 32 == 0);

    allocator.deallocate(ptr1);
    allocator.deallocate(ptr2);
    std::cout << " -> PASSED\n";
}

void test_coalescing() {
    std::cout << "[TEST] Running Block Coalescing & Fragmentation Test...\n";
    cma::ConcurrentAllocator allocator(64 * 1024); // 64 KB

    void* a = allocator.allocate(1000);
    void* b = allocator.allocate(2000);
    void* c = allocator.allocate(3000);

    assert(a != nullptr && b != nullptr && c != nullptr);

    allocator.deallocate(b); // Free middle block
    allocator.deallocate(a); // Free first block (should coalesce a + b)
    allocator.deallocate(c); // Free third block (should coalesce a + b + c)

    // After deallocating all, allocation of 50000 bytes should succeed in the coalesced space
    void* big_block = allocator.allocate(50000);
    assert(big_block != nullptr);

    allocator.deallocate(big_block);
    std::cout << " -> PASSED\n";
}

void test_edge_cases() {
    std::cout << "[TEST] Running Edge Cases & Boundary Tests...\n";
    cma::ConcurrentAllocator allocator(16 * 1024); // 16 KB

    // 0-byte allocation should return nullptr safely
    void* zero_ptr = allocator.allocate(0);
    assert(zero_ptr == nullptr);

    // Deallocating nullptr should be a safe no-op
    allocator.deallocate(nullptr);

    // Over-allocation exceeding arena size should return nullptr safely
    void* huge_ptr = allocator.allocate(100 * 1024);
    assert(huge_ptr == nullptr);

    std::cout << " -> PASSED\n";
}

void test_stl_container() {
    std::cout << "[TEST] Running STL Container Interoperability Test...\n";
    cma::ConcurrentAllocator arena(1024 * 1024);
    cma::stl_allocator<int> alloc(arena);

    std::vector<int, cma::stl_allocator<int>> vec(alloc);
    vec.reserve(1000);

    for (int i = 0; i < 1000; ++i) {
        vec.push_back(i);
    }

    assert(vec.size() == 1000);
    int sum = std::accumulate(vec.begin(), vec.end(), 0);
    assert(sum == (999 * 1000) / 2);

    std::cout << " -> PASSED\n";
}

void worker_thread(cma::ConcurrentAllocator& allocator, int thread_id) {
    for (int iter = 0; iter < 100; ++iter) {
        std::size_t size = (thread_id + 1) * 32;
        int* data = static_cast<int*>(allocator.allocate(size));
        if (data) {
            data[0] = thread_id;
            data[(size / sizeof(int)) - 1] = iter;
            std::this_thread::yield();
            allocator.deallocate(data);
        }
    }
}

void test_multithreading() {
    std::cout << "[TEST] Running Multi-Threaded Stress Test (8 Concurrent Threads)...\n";
    cma::ConcurrentAllocator allocator(2 * 1024 * 1024); // 2 MB Pool

    constexpr int kThreadCount = 8;
    std::vector<std::thread> threads;
    threads.reserve(kThreadCount);

    for (int i = 0; i < kThreadCount; ++i) {
        threads.emplace_back(worker_thread, std::ref(allocator), i);
    }

    for (auto& t : threads) {
        t.join();
    }

    std::cout << " -> PASSED\n";
}

int main() {
    std::cout << "====================================================\n";
    std::cout << "      cma::ConcurrentAllocator Unit Test Suite      \n";
    std::cout << "====================================================\n";

    test_basic_allocation();
    test_alignment();
    test_coalescing();
    test_edge_cases();
    test_stl_container();
    test_multithreading();

    std::cout << "\n[SUCCESS] All unit tests completed cleanly!\n";
    return 0;
}
