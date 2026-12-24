#include <cstddef>
#include <iterator>

struct Ticket {
    using /*|*/gap = std::ptrdiff_t;
    int number = 0;
    Ticket &operator++() {
        ++number;
        return *this;
    }
    Ticket operator++(int) { return Ticket{number++}; }
};

int main() { return std::weakly_incrementable<Ticket> ? 1 : 0; }
