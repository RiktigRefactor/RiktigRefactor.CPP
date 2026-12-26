#include <cstring>

static bool namesMain(const char *name) { return std::strstr(name, "main") != nullptr; }

int main() {
    bool found = false;
    {
        /*[*/auto lambda = [] { return __PRETTY_FUNCTION__; };
        found = namesMain(lambda());/*]*/
    }
    return found ? 0 : 1;
}
