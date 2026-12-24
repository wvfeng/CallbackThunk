#pragma once

#include <cstddef>
#include <cstdint>
#include <functional>
#include <stdexcept>
#include <type_traits>
#include <utility>

namespace callback_thunk {
namespace detail {

// The implementation and Windows headers stay in the static library.
class Thunk {
public:
    Thunk(std::size_t arity, const void* context, std::uintptr_t target);
    ~Thunk();

    Thunk(const Thunk&) = delete;
    Thunk& operator=(const Thunk&) = delete;

    void* entry() const noexcept { return entry_; }

private:
    void* entry_;
};

} // namespace detail

template<class Signature>
class Callback;

// Owns a function pointer entry point. Bound objects are borrowed.
template<class R, class... Args>
class Callback<R(Args...)> {
    // A hidden return buffer would shift the position of the context argument.
    static_assert(std::is_void_v<R> || std::is_reference_v<R> ||
                  (std::is_scalar_v<R> && !std::is_member_pointer_v<R>),
                  "Use a scalar, reference or void return type, or pass an output parameter");

public:
    using Func = R (*)(Args...);
    using CallbackType = std::function<R(Args...)>;

    template<class T, class C>
    Callback(T* object, R (C::*method)(Args...))
        : Callback(bind(object, method)) {}

    template<class T, class C>
    Callback(T* object, R (C::*method)(Args...) const)
        : Callback(bind(object, method)) {}

    Callback(CallbackType callback)
        : callback_(std::move(callback)),
          thunk_(sizeof...(Args), checked_context(), reinterpret_cast<std::uintptr_t>(&dispatch)) {}

    // The generated entry contains the address of callback_.
    Callback(const Callback&) = delete;
    Callback& operator=(const Callback&) = delete;
    Callback(Callback&&) = delete;
    Callback& operator=(Callback&&) = delete;

    [[nodiscard]] Func get() const & noexcept { return reinterpret_cast<Func>(thunk_.entry()); }
    Func get() const && = delete;

    [[nodiscard]] Func ToFunc() const & noexcept { return get(); }
    Func ToFunc() const && = delete;
    operator Func() const & noexcept { return get(); }
    operator Func() const && = delete;

private:
    template<class T, class Method>
    static CallbackType bind(T* object, Method method)
    {
        if (!object || !method) {
            throw std::invalid_argument("Callback requires a non-null object and member function");
        }
        return [object, method](Args&&... args) -> R {
            return std::invoke(method, object, std::forward<Args>(args)...);
        };
    }

    const CallbackType* checked_context() const
    {
        if (!callback_) {
            throw std::invalid_argument("Callback requires a non-empty callable");
        }
        return &callback_;
    }

    // Appending the context preserves all incoming argument register positions.
    static R dispatch(Args... args, const CallbackType* context)
    {
        return (*context)(std::forward<Args>(args)...);
    }

    CallbackType callback_;
    detail::Thunk thunk_;
};

template<class T, class C, class R, class... Args>
Callback(T*, R (C::*)(Args...)) -> Callback<R(Args...)>;

template<class T, class C, class R, class... Args>
Callback(T*, R (C::*)(Args...) const) -> Callback<R(Args...)>;

} // namespace callback_thunk
