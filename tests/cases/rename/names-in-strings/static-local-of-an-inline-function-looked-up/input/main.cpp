#include <dlfcn.h>

inline int &counted() {
    static int /*|*/counter = 5;
    return counter;
}

int main() { return dlsym(RTLD_DEFAULT, "_ZZ7countedvE7counter") == &counted() ? 0 : 1; }
