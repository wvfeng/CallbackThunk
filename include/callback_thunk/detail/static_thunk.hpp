#pragma once

#include <array>
#include <atomic>
#include <cstddef>
#include <functional>
#include <stdexcept>
#include <utility>

namespace callback_thunk::detail {

inline constexpr std::size_t default_static_capacity = 64;

template<class Signature, std::size_t Capacity = default_static_capacity>
class StaticThunk;

// One table per (signature, capacity), shared across translation units.
// Each function's index identifies the context that a plain function pointer lacks.
template<class R, std::size_t Capacity, class... Args>
class StaticThunk<R(Args...), Capacity> {
    static_assert(Capacity > 0, "Static callbacks require at least one slot");
    using Target = std::function<R(Args...)>;
    using Func = R (*)(Args...);

    struct Slot {
        std::atomic<const Target*> target{nullptr};
    };
    inline static std::array<Slot, Capacity> slots_{};

    template<std::size_t Index>
    static R invoke(Args... args)
    {
        const auto* target = slots_[Index].target.load(std::memory_order_acquire);
        if (!target) {
            throw std::bad_function_call();
        }
        return (*target)(std::forward<Args>(args)...);
    }

    template<std::size_t... I>
    static constexpr auto make_entries(std::index_sequence<I...>)
    {
        return std::array<Func, Capacity>{&invoke<I>...};
    }
    inline static constexpr auto entries_ = make_entries(std::make_index_sequence<Capacity>{});

public:
    explicit StaticThunk(const Target* target)
    {
        for (std::size_t i = 0; i < Capacity; ++i) {
            const Target* empty = nullptr;
            if (slots_[i].target.compare_exchange_strong(empty, target,
                    std::memory_order_release, std::memory_order_relaxed)) {
                index_ = i;
                return;
            }
        }
        throw std::length_error("No free static callback slots for this signature and capacity");
    }

    ~StaticThunk()
    {
        // Slot allocation is synchronized. The caller must still drain active
        // calls before destruction; a raw pointer cannot carry a generation.
        slots_[index_].target.store(nullptr, std::memory_order_release);
    }

    StaticThunk(const StaticThunk&) = delete;
    StaticThunk& operator=(const StaticThunk&) = delete;

    Func get() const noexcept { return entries_[index_]; }

private:
    std::size_t index_;
};

} // namespace callback_thunk::detail
