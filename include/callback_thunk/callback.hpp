#pragma once

#include <cstddef>
#include <functional>
#include <stdexcept>
#include <utility>

#include <callback_thunk/detail/static_thunk.hpp>
#ifdef CALLBACK_THUNK_USE_NATIVE
#include <callback_thunk/detail/native_thunk.hpp>
#endif

namespace callback_thunk {
namespace detail {
#ifdef CALLBACK_THUNK_USE_NATIVE
template<class Signature>
using DefaultThunk = NativeThunk<Signature>;
#else
template<class Signature>
using DefaultThunk = StaticThunk<Signature>;
#endif
} // namespace detail

template<class Signature, class Backend = detail::DefaultThunk<Signature>>
class Callback;

// Owns a function pointer entry point. Bound objects are borrowed.
template<class R, class Backend, class... Args>
class Callback<R(Args...), Backend> {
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
        : callback_(std::move(callback)), thunk_(checked_context()) {}

    // Both backends store the address of callback_.
    Callback(const Callback&) = delete;
    Callback& operator=(const Callback&) = delete;
    Callback(Callback&&) = delete;
    Callback& operator=(Callback&&) = delete;

    [[nodiscard]] Func get() const & noexcept { return thunk_.get(); }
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

    CallbackType callback_;
    Backend thunk_;
};

// Select the portable backend explicitly, even in a native Windows build.
template<class Signature, std::size_t Capacity = detail::default_static_capacity>
using StaticCallback = Callback<Signature, detail::StaticThunk<Signature, Capacity>>;

template<class T, class C, class R, class... Args>
Callback(T*, R (C::*)(Args...)) -> Callback<R(Args...)>;

template<class T, class C, class R, class... Args>
Callback(T*, R (C::*)(Args...) const) -> Callback<R(Args...)>;

} // namespace callback_thunk
