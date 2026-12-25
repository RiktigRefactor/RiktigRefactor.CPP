#include <dlfcn.h>

int main() {
    int total = 5;
    bool isPresent = dlsym(RTLD_DEFAULT, "counter") != nullptr;
    return !isPresent && total == 5 ? 0 : 1;
}
