#include <callback_thunk/callback.hpp>

#include <array>
#include <cstdlib>
#include <iostream>

struct Order {
    bool descending;

    int compare(const void* lhs, const void* rhs) const noexcept
    {
        const int a = *static_cast<const int*>(lhs);
        const int b = *static_cast<const int*>(rhs);
        const int result = (a > b) - (a < b);
        return descending ? -result : result;
    }
};

int main()
{
    std::array<int, 5> values{3, 1, 5, 4, 2};
    const Order order{true};
    callback_thunk::Callback compare(&order, &Order::compare);

    // qsort takes a plain function pointer without a context parameter.
    std::qsort(values.data(), values.size(), sizeof(int), compare.get());
    for (int value : values) {
        std::cout << value << ' ';
    }
    std::cout << '\n';
    return values == std::array<int, 5>{5, 4, 3, 2, 1} ? 0 : 1;
}
