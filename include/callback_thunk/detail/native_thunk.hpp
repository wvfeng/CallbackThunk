#pragma once

#include <cstddef>
#include <cstdint>
#include <functional>
#include <type_traits>
#include <utility>

namespace callback_thunk::detail {

// The executable allocation and Windows headers stay in the native library.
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

template<class Signature>
class NativeThunk;

template<class R, class... Args>
class NativeThunk<R(Args...)> {
    // A hidden return buffer would shift the position of the context argument.
    static_assert(std::is_void_v<R> || std::is_reference_v<R> ||
                  (std::is_scalar_v<R> && !std::is_member_pointer_v<R>),
                  "Use StaticCallback or an output parameter for aggregate returns");
    using Target = std::function<R(Args...)>;
    using Func = R (*)(Args...);

public:
    explicit NativeThunk(const Target* context)
        : code_(sizeof...(Args), context, reinterpret_cast<std::uintptr_t>(&dispatch)) {}

    Func get() const noexcept { return reinterpret_cast<Func>(code_.entry()); }

private:
    // Appending the context preserves all incoming argument register positions.
    static R dispatch(Args... args, const Target* context)
    {
        return (*context)(std::forward<Args>(args)...);
    }

    Thunk code_;
};

} // namespace callback_thunk::detail
