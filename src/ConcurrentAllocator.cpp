#include "ConcurrentAllocator.hpp"

#include <iostream>
#include <iomanip>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#else
#include <sys/mman.h>
#include <unistd.h>
#endif

namespace cma {

ConcurrentAllocator::ConcurrentAllocator(std::size_t total_bytes) {
    if (total_bytes == 0) {
        total_bytes = 1024 * 1024; // Default to 1 MB if 0 requested
    }

    // Align total requested memory size up to standard alignment boundary
    m_arena_size = align_up(total_bytes, kDefaultAlignment);

    std::size_t allocation_size = m_arena_size + kHeaderSize;

#ifdef _WIN32
    m_raw_arena = VirtualAlloc(
        nullptr,
        allocation_size,
        MEM_RESERVE | MEM_COMMIT,
        PAGE_READWRITE
    );
#else
    m_raw_arena = mmap(
        nullptr,
        allocation_size,
        PROT_READ | PROT_WRITE,
        MAP_PRIVATE | MAP_ANONYMOUS,
        -1,
        0
    );
    if (m_raw_arena == MAP_FAILED) {
        m_raw_arena = nullptr;
    }
#endif

    if (!m_raw_arena) {
        std::cerr << "[cma::ConcurrentAllocator] Fatal Error: Virtual memory allocation failed.\n";
        m_global_base = nullptr;
        m_arena_size = 0;
        return;
    }

    // Initialize root memory block header
    m_global_base = static_cast<BlockHeader*>(m_raw_arena);
    m_global_base->is_free = true;
    m_global_base->size = m_arena_size;
    m_global_base->next = nullptr;
}

ConcurrentAllocator::~ConcurrentAllocator() {
    if (m_raw_arena) {
#ifdef _WIN32
        VirtualFree(m_raw_arena, 0, MEM_RELEASE);
#else
        std::size_t allocation_size = m_arena_size + kHeaderSize;
        munmap(m_raw_arena, allocation_size);
#endif
        m_raw_arena = nullptr;
        m_global_base = nullptr;
        m_arena_size = 0;
    }
}

ConcurrentAllocator::BlockHeader* ConcurrentAllocator::find_free_block(std::size_t size) {
    BlockHeader* current = m_global_base;

    // First-Fit search traversal across memory blocks
    while (current != nullptr) {
        if (current->is_free && current->size >= size) {
            return current;
        }
        current = current->next;
    }
    return nullptr;
}

void ConcurrentAllocator::split_block(BlockHeader* block, std::size_t requested_size) {
    if (!block) return;

    // Split block if excess capacity can accommodate a new BlockHeader + minimal alignment payload
    if (block->size >= requested_size + kHeaderSize + kDefaultAlignment) {
        auto current_addr = reinterpret_cast<std::uintptr_t>(block);
        auto new_block_addr = current_addr + kHeaderSize + requested_size;

        auto* new_block = reinterpret_cast<BlockHeader*>(new_block_addr);
        new_block->size = block->size - requested_size - kHeaderSize;
        new_block->is_free = true;
        new_block->next = block->next;

        block->size = requested_size;
        block->next = new_block;
    }
}

void ConcurrentAllocator::coalesce() {
    BlockHeader* current = m_global_base;

    // Scan contiguous memory block chain and merge adjacent free blocks
    while (current != nullptr && current->next != nullptr) {
        if (current->is_free && current->next->is_free) {
            current->size += kHeaderSize + current->next->size;
            current->next = current->next->next;
            // Retain current pointer to merge consecutive free blocks
        } else {
            current = current->next;
        }
    }
}

void* ConcurrentAllocator::allocate(std::size_t size, std::size_t alignment) {
    if (size == 0) {
        return nullptr;
    }

    if (alignment < kDefaultAlignment) {
        alignment = kDefaultAlignment;
    }

    std::size_t aligned_size = align_up(size, alignment);

    std::lock_guard<std::mutex> lock(m_mutex);

    if (!m_global_base) {
        return nullptr;
    }

    BlockHeader* block = find_free_block(aligned_size);

    if (!block) {
        // Perform defragmentation pass and search again
        coalesce();
        block = find_free_block(aligned_size);

        if (!block) {
            return nullptr; // Arena exhausted
        }
    }

    split_block(block, aligned_size);
    block->is_free = false;

    // Return payload memory address immediately following BlockHeader
    return static_cast<void*>(block + 1);
}

void ConcurrentAllocator::deallocate(void* ptr) noexcept {
    if (!ptr) {
        return;
    }

    std::lock_guard<std::mutex> lock(m_mutex);

    // Reconstruct block header pointer via pointer arithmetic
    auto* block = static_cast<BlockHeader*>(ptr) - 1;

    // Basic validity check: ensure block lies within managed virtual arena bounds
    auto arena_start = reinterpret_cast<std::uintptr_t>(m_raw_arena);
    auto arena_end = arena_start + m_arena_size + kHeaderSize;
    auto block_addr = reinterpret_cast<std::uintptr_t>(block);

    if (block_addr < arena_start || block_addr >= arena_end) {
        std::cerr << "[cma::ConcurrentAllocator] Warning: Invalid pointer passed to deallocate().\n";
        return;
    }

    block->is_free = true;

    // Immediate contiguous block coalescing to reduce external fragmentation
    coalesce();
}

void ConcurrentAllocator::dump_memory_map() const {
    dump_memory_map(std::cout);
}

void ConcurrentAllocator::dump_memory_map(std::ostream& os) const {
    std::lock_guard<std::mutex> lock(m_mutex);

    os << "\n============================== CMA HEAP MEMORY MAP ==============================\n";
    os << " Arena Base: " << m_raw_arena << " | Total Managed Size: " << m_arena_size << " bytes\n";
    os << "---------------------------------------------------------------------------------\n";

    const BlockHeader* current = m_global_base;
    std::size_t index = 0;
    std::size_t total_free = 0;
    std::size_t total_allocated = 0;

    while (current != nullptr) {
        os << " Block [" << std::setw(3) << index++ << "]"
           << " | Addr: 0x" << std::hex << reinterpret_cast<std::uintptr_t>(current) << std::dec
           << " | Payload: " << std::setw(7) << current->size << " bytes"
           << " | Status: " << (current->is_free ? "FREE     " : "ALLOCATED")
           << " | Next: " << current->next << "\n";

        if (current->is_free) {
            total_free += current->size;
        } else {
            total_allocated += current->size;
        }
        current = current->next;
    }

    os << "---------------------------------------------------------------------------------\n";
    os << " Summary: Allocated Payload = " << total_allocated << " bytes | Free Payload = " << total_free << " bytes\n";
    os << "=================================================================================\n\n";
}

} // namespace cma