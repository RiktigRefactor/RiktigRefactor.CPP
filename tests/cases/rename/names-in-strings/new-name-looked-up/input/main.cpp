#include <dlfcn.h>

int /*|*/counter = 5;

int main() {
    bool isPresent = dlsym(RTLD_DEFAULT, "optionalCounter") != nullptr;
    return !isPresent && counter == 5 ? 0 : 1;
}
