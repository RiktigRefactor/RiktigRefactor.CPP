#include <functional>

struct Guard {
    std::function<int()> read;
    int *seen;
    ~Guard() { *seen = read(); }
};

int seen = 0;

int f(bool a) {
    int result = 0;
    Guard guard{[&result] { return result; }, &seen};
    if (a) {
        result = 1;
    } else {
        result = 2;
    }
    return /*|*/result;
}

int main() {
    int value = f(true);
    return value == 1 && seen == 1 ? 0 : 1;
}
