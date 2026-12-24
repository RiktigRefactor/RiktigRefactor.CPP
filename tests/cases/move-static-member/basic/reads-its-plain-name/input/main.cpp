#include <string_view>

struct Counters {};

struct Shop {
    static std::string_view /*|*/where() { return __func__; }
};

int main() { return Shop::where() == "where" ? 0 : 1; }
