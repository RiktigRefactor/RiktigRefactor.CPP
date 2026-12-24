#include <source_location>
#include <string_view>

std::string_view callerName(std::source_location from = std::source_location::current()) {
    return from.function_name();
}

struct Shop {
    int guests = 3;
    std::string_view /*|*/where() { return guests ? callerName() : ""; }
};

int main() {
    Shop shop;
    return shop.where().find("where()") != std::string_view::npos ? 0 : 1;
}
