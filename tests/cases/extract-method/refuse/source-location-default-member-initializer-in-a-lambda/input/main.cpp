#include <cstring>
#include <source_location>

struct Where {
    std::source_location location = std::source_location::current();
};

static bool namesMain(const char *name) { return std::strstr(name, "main") != nullptr; }

int main() {
    bool found = false;
    {
        /*[*/auto lambda = [] { return Where{}.location.function_name(); };
        found = namesMain(lambda());/*]*/
    }
    return found ? 0 : 1;
}
