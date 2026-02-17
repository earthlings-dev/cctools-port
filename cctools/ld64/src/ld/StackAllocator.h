#ifndef LD64_STACK_ALLOCATOR_H
#define LD64_STACK_ALLOCATOR_H

#include <cstddef>
#include <cstdlib>
#include <new>
#include <type_traits>

// Small-buffer-optimized RAII container replacing the STACK_ALLOC_IF_SMALL macro.
// Design informed by LLVM SmallVector, Abseil InlinedVector, and Folly small_vector.
//
// If the requested count fits within InlineCount, uses a runtime-sized stack allocation;
// Otherwise, heap-allocates via malloc. The destructor frees heap memory automatically,
// fixing the memory leak present in the original macro.
//
// Usage:
//   StackAllocator<pint_t, 1024> cuStarts(countOfCUs);
//   cuStarts[0] = value;           // operator[] access
//   someFunction(cuStarts);        // implicit conversion to T*
//   T* ptr = cuStarts.data();      // explicit data() accessor

#ifndef __has_builtin
#define __has_builtin(x) 0
#endif

template <typename T, size_t InlineCount, size_t MaxStackBytes = static_cast<size_t>(-1)>
class StackAllocator {
    static_assert(std::is_trivially_destructible<T>::value,
                  "StackAllocator only supports trivially destructible types");
    static_assert(InlineCount > 0, "InlineCount must be positive");

    T* data_;
    bool ownsHeapMemory_;

    static constexpr size_t kMaxAllocaAlign = alignof(std::max_align_t);

    static void* allocateOnStack(size_t alloc_size) {
#if __has_builtin(__builtin_alloca)
        if (alignof(T) <= kMaxAllocaAlign)
            return __builtin_alloca(alloc_size);
#endif
        return nullptr;
    }

    static bool shouldUseStack(size_t n, size_t alloc_size) {
        return (n <= InlineCount) && (alloc_size <= MaxStackBytes);
    }

    static bool isInlinePathSafe() {
        return __has_builtin(__builtin_alloca);
    }
public:
    explicit StackAllocator(size_t n) : data_(nullptr), ownsHeapMemory_(false) {
        if (n == 0) n = 1;

        if (n <= InlineCount) {
            size_t alloc_size;
#if __has_builtin(__builtin_mul_overflow)
            if (__builtin_mul_overflow(n, sizeof(T), &alloc_size))
                throw std::bad_alloc();
#else
            alloc_size = n * sizeof(T);
            if (n != 0 && alloc_size / n != sizeof(T))
                throw std::bad_alloc();
#endif
            if (shouldUseStack(n, alloc_size) && isInlinePathSafe()) {
                void* inlineBuffer = allocateOnStack(alloc_size);
                if (inlineBuffer != nullptr) {
                    data_ = reinterpret_cast<T*>(inlineBuffer);
                    return;
                }
            }
            data_ = static_cast<T*>(std::malloc(alloc_size));
            if (!data_) throw std::bad_alloc();
            ownsHeapMemory_ = true;
        }
        else {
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
            ownsHeapMemory_ = true;
        }
    }

    ~StackAllocator() {
        if (ownsHeapMemory_)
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
