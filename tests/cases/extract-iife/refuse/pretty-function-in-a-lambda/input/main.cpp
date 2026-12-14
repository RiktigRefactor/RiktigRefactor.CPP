#include <cstring>

static bool namesOneLambda(const char *name) {
    const char *first = std::strstr(name, "operator()");
    return first != nullptr && std::strstr(first + 1, "operator()") == nullptr;
}

int main() {
    bool found = false;
    {
        /*[*/auto lambda = [] { return __PRETTY_FUNCTION__; };
        found = namesOneLambda(lambda());/*]*/
    }
    return found ? 0 : 1;
}
