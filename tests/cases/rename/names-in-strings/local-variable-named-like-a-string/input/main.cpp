#include <dlfcn.h>

int main() {
    int /*|*/counter = 5;
    bool isPresent = dlsym(RTLD_DEFAULT, "counter") != nullptr;
    return !isPresent && counter == 5 ? 0 : 1;
}
