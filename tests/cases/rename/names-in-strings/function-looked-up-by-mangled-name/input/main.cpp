#include <dlfcn.h>

int /*|*/add(int left, int right) { return left + right; }

int main() {
    auto *found = reinterpret_cast<int (*)(int, int)>(dlsym(RTLD_DEFAULT, "_Z3addii"));
    return found && found(2, 3) == 5 ? 0 : 1;
}
