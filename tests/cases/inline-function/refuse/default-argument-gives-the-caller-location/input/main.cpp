#include <cstring>
#include <source_location>

static const char *where(std::source_location location = std::source_location::current()) {
    return location.function_name();
}

static const char *caller() { return where(); }

int main() {
    const char *name = /*|*/caller();
    return std::strstr(name, "caller") ? 0 : 1;
}
