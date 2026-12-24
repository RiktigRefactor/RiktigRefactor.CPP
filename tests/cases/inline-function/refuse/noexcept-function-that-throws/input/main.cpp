#include <cstdlib>
#include <exception>

int fail(int code) { throw code; }

int twice(int number) noexcept { return fail(number) * 2; }

int compute(int value) {
    try {
        int doubled = /*|*/twice(value);
        return doubled;
    } catch (int) {
        return 1;
    }
}

int main() {
    std::set_terminate([] { std::_Exit(0); });
    return compute(4);
}
