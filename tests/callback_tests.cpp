#include <callback_thunk/callback.hpp>
#include <Delegate.hpp>

#include <iostream>
#include <memory>
#include <string_view>
#include <thread>

#ifdef CALLBACK_THUNK_USE_NATIVE
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#endif

void test_slots();
void test_concurrent();

// The same static pool must be visible to the tests in static_tests.cpp.
callback_thunk::StaticCallback<int(int), 2> make_cross_tu_callback()
{
    return callback_thunk::StaticCallback<int(int), 2>([](int n) { return n * 3; });
}

namespace {
using callback_thunk::Callback;

// Keep the checks active in Release builds.
#define CHECK(expr) do { if (!(expr)) { throw std::runtime_error(#expr); } } while (false)

struct Counter {
    int value;
    void increment() { ++value; }
    int add(int n) { return value += n; }
    int get() const noexcept { return value; }
};

struct Left {
    virtual int first() const { return 1; }
    int padding = 2;
};

struct Right {
    virtual int second() const { return 3; }
    int plus(int x) const { return factor + x; }
    int factor = 4;
};

struct Both : Left, Right {
    int second() const override { return factor + padding; }
};

void members()
{
    Counter counter{2};
    Delegate<void> increment(&counter, &Counter::increment);
    increment.ToFunc()();
    Delegate<int, int> add(&counter, &Counter::add);
    int (*raw)(int) = add;
    CHECK(raw(5) == 8);
    CHECK(add.get() == add.ToFunc());
    const Callback read(&counter, &Counter::get);
    CHECK(read.get()() == 8);

    const Both both;
    Callback virt(&both, &Right::second);
    CHECK(virt.get()() == 6);
    int (Both::*adjusted)(int) const = &Right::plus;
    Callback<int(int)> adjusted_this(&both, adjusted);
    CHECK(adjusted_this.get()(7) == 11);
}

void arguments()
{
    Callback<double(double)> one([](double a) { return a + 0.5; });
    Callback<double(int, double)> two([](int a, double b) { return a - b; });
    Callback<float(float, int, float)> three([](float a, int b, float c) { return a * b + c; });
    CHECK(one.get()(0.25) == 0.75);
    CHECK(two.get()(4, 1.5) == 2.5);
    CHECK(three.get()(1.5f, 2, 0.25f) == 3.25f);

    Callback<double(int, float, int, double)> four(
        [](int a, float b, int c, double d) { return a + b * c - d; });
    CHECK(four.get()(10, 1.5f, 4, 0.5) == 15.5);
    Callback<int(int, int, int, int, int)> five(
        [](int a, int b, int c, int d, int e) { return a * b + c * d - e; });
    CHECK(five.get()(1, 2, 3, 4, 5) == 9);
    Callback<double(double, int, float, double, double, int&, float, const int*)> eight(
        [](double a, int b, float c, double d, double e, int& f, float g, const int* h) {
            f += *h;
            return a * b - c + d * e + f - g;
        });
    int value = 7;
    const int delta = 3;
    CHECK(eight.get()(2.0, 4, 0.5f, 1.5, 5.0, value, 0.25f, &delta) == 24.75);
    CHECK(value == 10);

    Callback<int&(int&)> reference([](int& x) -> int& { return x; });
    reference.get()(value) = 23;
    CHECK(value == 23);
    Callback<int(std::unique_ptr<int>)> consume([](std::unique_ptr<int> p) { return *p; });
    CHECK(consume.get()(std::make_unique<int>(42)) == 42);
}

void lifetime()
{
    using F = Callback<int(int)>;
    static_assert(!std::is_copy_constructible_v<F> && !std::is_move_constructible_v<F>);
    static_assert(!std::is_convertible_v<F&&, F::Func>);
    static_assert(std::is_convertible_v<const F&, F::Func>);

    F a([bias = 3](int n) { return bias + n; });
    F b([bias = 9](int n) { return bias + n; });
    CHECK(a.get() != b.get());
    int result = 0;
    std::thread other([&result, fn = b.get()] { result = fn(5); });
    other.join();
    CHECK(result == 14);
    CHECK(a.get()(5) == 8);

    std::weak_ptr<int> observed;
    {
        auto owner = std::make_shared<int>(20);
        observed = owner;
        Delegate<int> callback([owner] { return *owner; });
        owner.reset();
        CHECK(callback.ToFunc()() == 20);
    }
    CHECK(observed.expired());
}

template<class F>
void expect_invalid(F construct)
{
    try {
        construct();
    } catch (const std::invalid_argument&) {
        return;
    }
    throw std::runtime_error("expected std::invalid_argument");
}

void errors()
{
    expect_invalid([] { Callback<void()> empty(std::function<void()>{}); });
    expect_invalid([] {
        Counter* object = nullptr;
        Callback<void()> callback(object, &Counter::increment);
    });
    expect_invalid([] {
        Counter object{};
        void (Counter::*method)() = nullptr;
        Callback<void()> callback(&object, method);
    });
}

struct Marker {};

template<std::size_t... I>
void check_frame(std::index_sequence<I...>)
{
    using F = Callback<void(decltype(I)...)>;
    F callback([](decltype(I)... args) {
        CHECK(((args == I) && ...));
        throw Marker{};
    });
#ifdef CALLBACK_THUNK_USE_NATIVE
    MEMORY_BASIC_INFORMATION memory{};
    CHECK(VirtualQuery(reinterpret_cast<void*>(callback.get()), &memory, sizeof(memory)));
    CHECK(memory.Protect == PAGE_EXECUTE_READ);
#endif
    try {
        callback.get()(I...);
    } catch (const Marker&) {
        return;
    }
    throw std::runtime_error("exception did not reach the caller");
}

void unwind()
{
    check_frame(std::make_index_sequence<3>{});  // leaf
    check_frame(std::make_index_sequence<4>{});  // first stack slot
    check_frame(std::make_index_sequence<14>{}); // small frame
    check_frame(std::make_index_sequence<15>{}); // large frame
    check_frame(std::make_index_sequence<32>{});
}

} // namespace

int main(int argc, char** argv)
{
    if (argc != 2) {
        return 2;
    }
    const std::pair<std::string_view, void (*)()> groups[] = {
        {"members", members}, {"arguments", arguments}, {"lifetime", lifetime},
        {"errors", errors}, {"unwind", unwind}, {"slots", test_slots},
        {"concurrent", test_concurrent}
    };
    for (const auto& [name, run] : groups) {
        if (name == argv[1]) {
            try {
                run();
                return 0;
            } catch (const std::exception& error) {
                std::cerr << name << ": " << error.what() << '\n';
                return 1;
            }
        }
    }
    return 2;
}
