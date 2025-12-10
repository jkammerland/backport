#pragma once

#include <cassert>
#include <functional>
#include <memory>
#include <type_traits>
#include <utility>

namespace backport {

// The feature test macro __cpp_lib_move_only_function is specifically designed to detect the availability of the std::move_only_function
// feature in the standard library, which was introduced in C++23. The value 202110L represents the date when the feature was added to the
// standard (October 2021).
#if defined(__cpp_lib_move_only_function) && __cpp_lib_move_only_function >= 202110L && !defined(MOVE_ONLY_FUNCTION_CUSTOM_IMPL)

// Use std::move_only_function if available
template <typename Signature> using move_only_function = std::move_only_function<Signature>;

#else

    // Custom implementation for pre-C++23

// Primary template
template <typename Signature> class move_only_function;

// Helper for invoking with void vs non-void return types
template <typename R, typename F, typename... Args> R invoke_and_return(F &&f, Args &&...args) {
    if constexpr (std::is_void_v<R>) {
        std::invoke(std::forward<F>(f), std::forward<Args>(args)...);
    } else {
        return std::invoke(std::forward<F>(f), std::forward<Args>(args)...);
    }
}

// Specialization for any function signature R(Args...)
template <typename R, typename... Args> class move_only_function<R(Args...)> {
  private:
    // SOO buffer size - typically 2-3 pointers worth of space
    // Chosen to fit common callables: function pointers, small lambdas, reference_wrapper
    static constexpr std::size_t buffer_size = sizeof(void*) * 3;
    static constexpr std::size_t buffer_align = alignof(std::max_align_t);
    
    // Type-erased interface for callable objects
    struct callable_base {
        virtual R invoke(Args...) = 0;
        virtual void move_to(void* dst) = 0;  // Move construct into destination
        virtual void destroy() noexcept = 0;  // Destroy the callable
        virtual ~callable_base() = default;
    };

    // Implementation for heap-allocated callables
    template <typename Callable> struct heap_callable_impl : callable_base {
        Callable func;

        template <typename F> explicit heap_callable_impl(F &&f) : func(std::forward<F>(f)) {}

        R invoke(Args... args) override { 
            return invoke_and_return<R>(func, std::forward<Args>(args)...); 
        }
        
        void move_to(void* dst) override {
            // Transfer pointer ownership without copying the underlying object.
            // Caller must treat the destination as a plain pointer slot (not inline storage).
            *reinterpret_cast<heap_callable_impl**>(dst) = this;
        }
        
        void destroy() noexcept override {
            delete this;
        }
    };
    
    // Implementation for inline-stored callables  
    template <typename Callable> struct inline_callable_impl : callable_base {
        Callable func;

        template <typename F> explicit inline_callable_impl(F &&f) : func(std::forward<F>(f)) {}

        R invoke(Args... args) override { 
            return invoke_and_return<R>(func, std::forward<Args>(args)...); 
        }
        
        void move_to(void* dst) override {
            // Move construct into the destination buffer
            new (dst) inline_callable_impl(std::move(*this));
        }
        
        void destroy() noexcept override {
            // Explicitly destroy the callable
            this->~inline_callable_impl();
        }
    };

    // Storage for the callable - either inline buffer or heap pointer
    struct storage_t {
        alignas(buffer_align) std::byte buffer[buffer_size];
    } storage{};
    
    // Pointer to the vtable - nullptr means empty
    // Points to storage.buffer for inline objects, or heap for large objects  
    callable_base* callable = nullptr;

    // Flag tracking whether the callable currently lives in the inline buffer
    bool inline_storage = false;
    
    // Helper to check if object is stored inline
    bool is_inline() const noexcept { return inline_storage; }
    
    // Helper to determine if a type can use SOO
    template <typename Callable>
    static constexpr bool can_use_soo() {
        return sizeof(inline_callable_impl<Callable>) <= buffer_size &&
               alignof(inline_callable_impl<Callable>) <= buffer_align &&
               std::is_nothrow_move_constructible_v<Callable>;
    }
    
    // Clean up current callable
    void reset() noexcept {
        if (callable) {
            if (inline_storage) {
                callable->destroy();
            } else {
                delete callable;
            }
            callable = nullptr;
            inline_storage = false;
        }
    }

  public:
    move_only_function() noexcept = default;

    move_only_function(std::nullptr_t) noexcept : move_only_function() {}

    move_only_function(move_only_function &&other) noexcept : storage{} {
        inline_storage = other.inline_storage;
        if (other.callable) {
            if (other.inline_storage) {
                // Move inline object to our buffer
                other.callable->move_to(storage.buffer);
                callable = reinterpret_cast<callable_base*>(storage.buffer);
                other.callable->destroy();
            } else {
                // Transfer heap pointer ownership
                callable = other.callable;
            }
            other.callable = nullptr;
            other.inline_storage = false;
        }
    }

    move_only_function(const move_only_function &) = delete;

    template <typename F>
    move_only_function(F &&f)
        requires(!std::is_same_v<std::decay_t<F>, move_only_function> && std::is_invocable_r_v<R, F, Args...>)
    {
        static_assert(buffer_size == sizeof(void*) * 3, "buffer_size sanity");
        using decayed_type = std::decay_t<F>;
        constexpr bool can_inline = can_use_soo<decayed_type>();

        // Oversized callables must never be placed in the inline buffer.
        if constexpr (sizeof(decayed_type) > buffer_size) {
            static_assert(!can_inline, "Inline buffer too small for callable");
        }

        // Treat null function pointers as empty targets.
        if constexpr (std::is_pointer_v<decayed_type> && std::is_function_v<std::remove_pointer_t<decayed_type>>) {
            if (f == nullptr) {
                callable = nullptr;
                inline_storage = false;
                return;
            }
        }
        
        if constexpr (can_inline) {
            // Use small object optimization - construct directly in buffer
            auto* ptr = new (storage.buffer) inline_callable_impl<decayed_type>(std::forward<F>(f));
            callable = ptr;
            inline_storage = true;
        } else {
            // Allocate on heap for large objects
            callable = new heap_callable_impl<decayed_type>(std::forward<F>(f));
            inline_storage = false;
        }
    }

    // Destructor
    ~move_only_function() noexcept {
        reset();
    }

    move_only_function &operator=(move_only_function &&other) noexcept {
        if (this != &other) {
            reset();  // Clean up current state
            
            if (other.callable) {
                inline_storage = other.inline_storage;
                if (other.inline_storage) {
                    // Move inline object to our buffer
                    other.callable->move_to(storage.buffer);
                    callable = reinterpret_cast<callable_base*>(storage.buffer);
                    // Clear the source
                    other.callable->destroy();
                    other.callable = nullptr;
                } else {
                    // Transfer heap pointer ownership
                    callable = other.callable;
                    other.callable = nullptr;
                }
            } else {
                inline_storage = false;
            }
        }
        return *this;
    }

    move_only_function &operator=(const move_only_function &) = delete;

    // Assignment from nullptr
    move_only_function &operator=(std::nullptr_t) noexcept {
        reset();
        return *this;
    }

    template <typename F>
    move_only_function &operator=(F &&f)
        requires(!std::is_same_v<std::decay_t<F>, move_only_function> && std::is_invocable_r_v<R, F, Args...>)
    {
        // Use move-and-swap idiom for exception safety
        move_only_function tmp(std::forward<F>(f));
        swap(tmp);
        return *this;
    }

    R operator()(Args... args) const {
        if (!callable) {
            throw std::bad_function_call{};
        }
        return callable->invoke(std::forward<Args>(args)...);
    }

    explicit operator bool() const noexcept { return callable != nullptr; }

    // Non-standard helper for introspection/testing: true if callable lives in the inline buffer.
    bool uses_inline_storage() const noexcept { return is_inline(); }

    // Member swap
    void swap(move_only_function &other) noexcept {
        if (this == &other) return;

        // Both heap-stored: swap pointers and flags
        if (!inline_storage && !other.inline_storage) {
            std::swap(callable, other.callable);
            return;
        }

        // Fallback: use move-temporaries to handle inline storage safely
        move_only_function tmp = std::move(other);
        other = std::move(*this);
        *this = std::move(tmp);
    }
};

// Non-member swap
template <typename Signature> void swap(move_only_function<Signature> &lhs, move_only_function<Signature> &rhs) noexcept { lhs.swap(rhs); }

#endif

} // namespace backport
