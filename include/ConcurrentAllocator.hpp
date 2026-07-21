#pragma once

#include <cstddef>
#include <cstdint>
#include <iosfwd>
#include <mutex>

namespace cma {

/// Default memory alignment matching 32-byte SIMD (AVX2) alignment requirements.
inline constexpr std::size_t kDefaultAlignment = 32;

/**
 * @brief A high-performance, thread-safe memory allocator backed by OS virtual memory pages.
 *
 * ConcurrentAllocator manages a pre-allocated contiguous memory arena directly requested
 * from the operating system (using VirtualAlloc on Windows or mmap on POSIX). It utilizes a
 * first-fit block allocation strategy with dynamic block splitting and contiguous coalescing
 * to minimize memory fragmentation. Thread safety is guaranteed via mutex synchronization.
 */
class ConcurrentAllocator {
public:
    /**
     * @brief Header structure placed immediately before each payload block.
     */
    struct BlockHeader {
        bool is_free{true};
        std::size_t size{0};        // Payload size in bytes
        BlockHeader* next{nullptr};
        std::uintptr_t _unused{0};  // Pad header to 32 bytes for SIMD (AVX2) alignment
    };

    static constexpr std::size_t kHeaderSize = sizeof(BlockHeader);

    /**
     * @brief Constructs an allocator with a virtual memory arena of at least the specified size.
     * @param total_bytes Minimum size in bytes for the arena pool.
     */
    explicit ConcurrentAllocator(std::size_t total_bytes);

    /**
     * @brief Destructor. Releases the virtual memory region back to the operating system.
     */
    ~ConcurrentAllocator();

    // Non-copyable to prevent double-free of underlying OS arena.
    ConcurrentAllocator(const ConcurrentAllocator&) = delete;
    ConcurrentAllocator& operator=(const ConcurrentAllocator&) = delete;

    // Non-movable due to internal mutex pointer references.
    ConcurrentAllocator(ConcurrentAllocator&&) = delete;
    ConcurrentAllocator& operator=(ConcurrentAllocator&&) = delete;

    /**
     * @brief Allocates a contiguous block of aligned memory.
     * @param size Size in bytes of the requested allocation.
     * @param alignment Alignment boundary requirement (must be a power of two).
     * @return Pointer to allocated memory, or nullptr if allocation fails / arena is exhausted.
     */
    [[nodiscard]] void* allocate(std::size_t size, std::size_t alignment = kDefaultAlignment);

    /**
     * @brief Deallocates a previously allocated memory block and merges adjacent free blocks.
     * @param ptr Pointer previously returned by allocate(). If ptr is nullptr, no action is taken.
     */
    void deallocate(void* ptr) noexcept;

    /**
     * @brief Returns total size of the managed arena in bytes.
     */
    [[nodiscard]] std::size_t arena_size() const noexcept { return m_arena_size; }

    /**
     * @brief Dumps a visual representation of the current heap memory layout for debugging.
     * @param os Output stream to write memory map (defaults to std::cout).
     */
    void dump_memory_map(std::ostream& os) const;
    void dump_memory_map() const;

private:
    BlockHeader* find_free_block(std::size_t size);
    void split_block(BlockHeader* block, std::size_t requested_size);
    void coalesce();

    static constexpr std::size_t align_up(std::size_t size, std::size_t alignment) noexcept {
        return (size + (alignment - 1)) & ~(alignment - 1);
    }

    void* m_raw_arena{nullptr};
    std::size_t m_arena_size{0};
    BlockHeader* m_global_base{nullptr};
    mutable std::mutex m_mutex;
};

} // namespace cma