#include <cstring>

constexpr char greeting[] = "hello";

const char* greet() {
    return greeting;
}

int main() {
    return std::strcmp(greet(), "hello") == 0 ? 0 : 1;
}
