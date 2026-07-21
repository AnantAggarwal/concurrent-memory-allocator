#pragma once

#include "ConcurrentAllocator.hpp"
#include <cstddef>
#include <new>
#include <utility>

namespace cma {

/**
 * @brief STL-compatible allocator adapter for cma::ConcurrentAllocator.
 * Enables standard C++ containers (std::vector, std::unordered_map, etc.)
 * to utilize ConcurrentAllocator for custom memory management.
 */
template <typename T>
class stl_allocator {
public:
    using value_type = T;
    using size_type = std::size_t;
    using difference_type = std::ptrdiff_t;

    template <typename U>
    struct rebind {
        using other = stl_allocator<U>;
    };

    explicit stl_allocator(ConcurrentAllocator& allocator) noexcept
        : m_allocator(&allocator) {}

    template <typename U>
    stl_allocator(const stl_allocator<U>& other) noexcept
        : m_allocator(other.m_allocator) {}

    [[nodiscard]] T* allocate(std::size_t n) {
        if (n == 0) return nullptr;
        void* ptr = m_allocator->allocate(n * sizeof(T), alignof(T));
        if (!ptr) {
            throw std::bad_alloc();
        }
        return static_cast<T*>(ptr);
    }

    void deallocate(T* p, std::size_t) noexcept {
        m_allocator->deallocate(p);
    }

    template <typename U>
    bool operator==(const stl_allocator<U>& other) const noexcept {
        return m_allocator == other.m_allocator;
    }

    template <typename U>
    bool operator!=(const stl_allocator<U>& other) const noexcept {
        return !(*this == other);
    }

    [[nodiscard]] ConcurrentAllocator* allocator() const noexcept {
        return m_allocator;
    }

    template <typename U>
    friend class stl_allocator;

private:
    ConcurrentAllocator* m_allocator{nullptr};
};

} // namespace cma
