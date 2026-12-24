#include <type_traits>

int calls = 0;

int counted(int value) {
    ++calls;
    return value;
}

static constexpr void extracted(int &value) {
    if (!std::is_constant_evaluated()) {
        value = counted(value);
    }
}

constexpr int twice(int value) {
    extracted(value);
    return value * 2;
}

int fixedValue = twice(4);

int main() {
    if (fixedValue != 8 || calls != 0) {
        return 1;
    }
    return twice(5) == 10 && calls == 1 ? 0 : 1;
}
