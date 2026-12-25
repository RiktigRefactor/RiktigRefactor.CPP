#include <dlfcn.h>

extern "C" int /*|*/calculate(int value) { return value * 2; }

int main() {
    auto *found = reinterpret_cast<int (*)(int)>(dlsym(RTLD_DEFAULT, "calculate"));
    return found && found(21) == 42 ? 0 : 1;
}
