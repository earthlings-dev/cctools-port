#ifndef LD64_STACK_ALLOCATOR_H
#define LD64_STACK_ALLOCATOR_H

#include <cstddef>
#include <cstdlib>
#include <new>
#include <type_traits>

// Small-buffer-optimized RAII container replacing the STACK_ALLOC_IF_SMALL macro.
// Design informed by LLVM SmallVector, Abseil InlinedVector, and Folly small_vector.
//
// If the requested count fits within InlineCount, uses an inline stack buffer.
// Otherwise, heap-allocates via malloc. The destructor frees heap memory automatically,
// fixing the memory leak present in the original macro.
//
// Usage:
//   StackAllocator<pint_t, 1024> cuStarts(countOfCUs);
//   cuStarts[0] = value;           // operator[] access
//   someFunction(cuStarts);        // implicit conversion to T*
//   T* ptr = cuStarts.data();      // explicit data() accessor

template <typename T, size_t InlineCount>
class StackAllocator {
    static_assert(std::is_trivially_destructible<T>::value,
                  "StackAllocator only supports trivially destructible types");
    static_assert(InlineCount > 0, "InlineCount must be positive");

    alignas(T) unsigned char inline_buffer_[InlineCount * sizeof(T)];
    T* data_;

public:
    explicit StackAllocator(size_t n) : data_(nullptr) {
        if (n <= InlineCount) {
            data_ = reinterpret_cast<T*>(inline_buffer_);
        } else {
            size_t alloc_size;
#if __has_builtin(__builtin_mul_overflow)
            if (__builtin_mul_overflow(n, sizeof(T), &alloc_size))
                throw std::bad_alloc();
#else
            alloc_size = n * sizeof(T);
            if (n != 0 && alloc_size / n != sizeof(T))
                throw std::bad_alloc();
#endif
            data_ = static_cast<T*>(std::malloc(alloc_size));
            if (!data_) throw std::bad_alloc();
        }
    }

    ~StackAllocator() {
        if (data_ != reinterpret_cast<T*>(inline_buffer_))
            std::free(data_);
    }

    StackAllocator(const StackAllocator&) = delete;
    StackAllocator& operator=(const StackAllocator&) = delete;
    StackAllocator(StackAllocator&&) = delete;
    StackAllocator& operator=(StackAllocator&&) = delete;

    T* data() noexcept { return data_; }
    T& operator[](size_t i) noexcept { return data_[i]; }
    const T& operator[](size_t i) const noexcept { return data_[i]; }
    operator T*() noexcept { return data_; }
    operator const T*() const noexcept { return data_; }
};

#endif // LD64_STACK_ALLOCATOR_H
