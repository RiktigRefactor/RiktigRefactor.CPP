#include <source_location>
#include <string_view>

struct Counters {};

struct Shop {
    static std::string_view /*|*/where() { return std::source_location::current().function_name(); }
};

int main() { return Shop::where().find("Shop::where") != std::string_view::npos ? 0 : 1; }
