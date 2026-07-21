# Concurrent Memory Allocator (`cma`)

[![C++ Standard](https://img.shields.io/badge/C%2B%2B-17-blue.svg)](https://en.cppreference.com/w/cpp/compiler_support)
[![Build System](https://img.shields.io/badge/CMake-3.15%2B-brightgreen.svg)](https://cmake.org/)
[![License](https://img.shields.io/badge/License-MIT-yellow.svg)](LICENSE)

A high-performance, thread-safe memory allocator written in modern C++17. `cma` requests virtual memory pages directly from the operating system kernel (`VirtualAlloc` on Windows, `mmap` on POSIX systems) and manages a contiguous heap arena using a first-fit allocation strategy, dynamic block splitting, and immediate free-block coalescing.

Designed with **zero third-party dependencies**, strict scalar/SIMD alignment guarantees, and full compatibility with C++ Standard Library containers via `cma::stl_allocator<T>`.

---

## Technical Architecture

```mermaid
flowchart TD
    subgraph Client Application
        A[App Logic / Threads] -->|stl_allocator| B[cma::stl_allocator<T>]
        A -->|Direct Call| C[cma::ConcurrentAllocator]
        B -->|allocate / deallocate| C
    end

    subgraph Memory Management Engine
        C -->|std::lock_guard| D[Thread Safety Lock]
        D --> E{Free Block Search}
        E -->|First-Fit Match| F[Split Block]
        E -->|Fragmentation Found| G[Coalesce Contiguous Blocks]
        F --> H[Return 32-Byte Aligned Payload]
        G --> E
    end

    subgraph OS Kernel Layer
        C -->|Windows| I[VirtualAlloc / VirtualFree]
        C -->|POSIX| J[mmap / munmap]
    end
```

---

## Core Features

- **Direct OS Kernel Allocation**: Bypasses process C-runtime heaps by requesting dedicated virtual memory pages directly (`VirtualAlloc` on Windows, `mmap` on Linux/macOS).
- **First-Fit Search & Dynamic Splitting**: Minimizes internal fragmentation by carving out exact payload requirements and splitting excess space into new free blocks.
- **Immediate Contiguous Coalescing**: Automatically merges adjacent free blocks during `deallocate()` calls to mitigate external memory fragmentation.
- **SIMD & Scalar Alignment**: Enforces a default 32-byte alignment for all allocations, making returned memory payloads directly compatible with AVX2 and AVX-512 SIMD vector instructions.
- **Thread Safety**: Mutex-synchronized thread safety guarantees safe concurrent allocation and deallocation across multi-threaded applications.
- **STL Container Interoperability**: Provides `cma::stl_allocator<T>` adhering to the `std::allocator_traits` interface to back `std::vector`, `std::unordered_map`, `std::string`, etc.
- **Heap Visualizer**: Built-in memory map inspector (`dump_memory_map()`) for diagnostic debugging of block boundaries, payload utilization, and fragmentation state.

---

## Repository Structure

```text
concurrent-memory-allocator/
├── CMakeLists.txt              # Modern CMake build configuration (C++17)
├── LICENSE                     # MIT License
├── README.md                   # Technical documentation
├── include/
│   ├── ConcurrentAllocator.hpp # Core allocator header & block metadata structures
│   └── StlAllocator.hpp        # C++ STL-compliant allocator adapter
├── src/
│   └── ConcurrentAllocator.cpp # Core memory management & OS abstraction implementation
└── tests/
    ├── unit_tests.cpp          # Unit test suite (alignment, coalescing, STL, threads)
    └── benchmark.cpp           # Multi-threaded performance benchmark harness
```

---

## Building & Testing

### Prerequisites
- C++17 compatible compiler (GCC 8+, Clang 7+, MSVC 2019+)
- CMake 3.15 or higher

### Build Instructions

```bash
# Clone the repository
git clone https://github.com/your-username/concurrent-memory-allocator.git
cd concurrent-memory-allocator

# Configure build directory with CMake
cmake -B build -S . -DCMA_BUILD_TESTS=ON

# Build library and test executables
cmake --build build --config Release
```

### Running Unit Tests

```bash
# Run unit tests via CTest
ctest --test-dir build --output-on-failure

# Or execute test runner directly
./build/allocator_tests
```

### Running Performance Benchmarks

```bash
./build/allocator_benchmarks
```

---

## Code Examples

### 1. Basic Allocation & Deallocation

```cpp
#include "ConcurrentAllocator.hpp"
#include <iostream>

int main() {
    // Initialize 2 MB Virtual Memory Arena
    cma::ConcurrentAllocator heap(2 * 1024 * 1024);

    // Allocate aligned array of 100 integers
    int* numbers = static_cast<int*>(heap.allocate(sizeof(int) * 100));

    if (numbers) {
        numbers[0] = 42;
        numbers[99] = 999;
        std::cout << "Successfully allocated and populated array.\n";
    }

    // Release memory block back to heap arena
    heap.deallocate(numbers);
    return 0;
}
```

### 2. Using with Standard Library Containers (`std::vector`)

```cpp
#include "ConcurrentAllocator.hpp"
#include "StlAllocator.hpp"
#include <vector>
#include <iostream>

int main() {
    cma::ConcurrentAllocator heap(1024 * 1024); // 1 MB Arena
    cma::stl_allocator<double> alloc(heap);

    // Back std::vector with cma custom allocator
    std::vector<double, cma::stl_allocator<double>> vec(alloc);
    vec.reserve(500);

    for (int i = 0; i < 500; ++i) {
        vec.push_back(i * 1.5);
    }

    std::cout << "Vector size: " << vec.size() << ", Capacity: " << vec.capacity() << "\n";
    return 0;
}
```

### 3. Visualizing Heap Memory Layout

```cpp
#include "ConcurrentAllocator.hpp"

int main() {
    cma::ConcurrentAllocator heap(64 * 1024); // 64 KB

    void* p1 = heap.allocate(256);
    void* p2 = heap.allocate(512);

    // Dump human-readable memory block layout to std::cout
    heap.dump_memory_map();

    heap.deallocate(p1);
    heap.deallocate(p2);
    return 0;
}
```

---

## Block Header Metadata & Memory Overhead

Each allocated block in `cma` is prepended by a 32-byte metadata header structure (`cma::ConcurrentAllocator::BlockHeader`):

| Field | Type | Size | Description |
| :--- | :--- | :--- | :--- |
| `is_free` | `bool` | 1 byte (+7 pad) | Flag indicating if block is available for allocation |
| `size` | `std::size_t` | 8 bytes | Payload size in bytes |
| `next` | `BlockHeader*` | 8 bytes | Pointer to next contiguous block header in raw memory |
| `_unused` | `std::uintptr_t` | 8 bytes | Padding field ensuring 32-byte header size & SIMD alignment |

---

## License

This project is licensed under the MIT License - see the [LICENSE](LICENSE) file for details.
