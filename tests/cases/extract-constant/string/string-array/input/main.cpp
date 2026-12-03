#include <cstring>

const char* greet() {
    return /*[*/"hello"/*]*/;
}

int main() {
    return std::strcmp(greet(), "hello") == 0 ? 0 : 1;
}
