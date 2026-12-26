#include <dlfcn.h>

int /*|*/counter = 5;

int main() {
    auto *found = static_cast<int *>(dlsym(RTLD_DEFAULT, "counter"));
    return found == &counter ? 0 : 1;
}
