#include <callback_thunk/callback.hpp>

#include <array>
#include <atomic>
#include <memory>
#include <stdexcept>
#include <thread>
#include <type_traits>

using callback_thunk::StaticCallback;
using PairPool = StaticCallback<int(int), 2>;
PairPool make_cross_tu_callback();

#ifndef CALLBACK_THUNK_USE_NATIVE
static_assert(std::is_same_v<callback_thunk::Callback<int(int)>, StaticCallback<int(int), 64>>);
#endif

namespace {
void require(bool ok, const char* message)
{
    if (!ok) {
        throw std::runtime_error(message);
    }
}

struct Result {
    std::array<int, 8> values;
};
} // namespace

void test_slots()
{
    const auto first = make_cross_tu_callback();
    {
        PairPool second([fn = first.get()](int n) { return fn(n) + 1; });
        require(first.get() != second.get(), "duplicate entry points");
        require(second.get()(4) == 13, "nested call failed");

        bool exhausted = false;
        try {
            PairPool extra([](int n) { return n; });
        } catch (const std::length_error&) {
            exhausted = true;
        }
        require(exhausted, "cross-translation-unit capacity was not enforced");
        require(first.get()(4) == 12 && second.get()(4) == 13, "live slot was overwritten");

        StaticCallback<int(int), 1> other_pool([](int n) { return -n; });
        StaticCallback<int(), 2> other_signature([] { return 5; });
        require(other_pool.get()(3) == -3 && other_signature.get()() == 5, "pool isolation failed");
    }

    for (int i = 0; i < 100; ++i) {
        PairPool reused([i](int n) { return i + n; });
        require(reused.get()(4) == i + 4 && first.get()(4) == 12, "slot reuse failed");
    }

    StaticCallback<Result(int)> aggregate([](int n) { return Result{{n, n + 1}}; });
    require(aggregate.get()(42).values[1] == 43, "aggregate return failed");
}

void test_concurrent()
{
    constexpr std::size_t workers = 8;
    using F = StaticCallback<int(int), workers>;
    std::atomic<bool> failed{false};
    std::array<std::thread, workers> threads;
    std::array<std::unique_ptr<F>, workers> held;
    for (std::size_t i = 0; i < workers; ++i) {
        threads[i] = std::thread([&, i] {
            const int bias = static_cast<int>(i) * 1000;
            try {
                for (int n = 0; n < 500; ++n) {
                    F callback([bias](int x) { return bias + x; });
                    if (callback.get()(n) != bias + n) {
                        failed = true;
                    }
                }
                held[i] = std::make_unique<F>([bias](int x) { return x - bias; });
            } catch (...) {
                failed = true;
            }
        });
    }
    for (auto& thread : threads) {
        thread.join();
    }
    require(!failed, "concurrent registration failed");
    for (std::size_t i = 0; i < workers; ++i) {
        require(held[i]->get()(5) == 5 - static_cast<int>(i) * 1000, "wrong target after thread exit");
    }
}
