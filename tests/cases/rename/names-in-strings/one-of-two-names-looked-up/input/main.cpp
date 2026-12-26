#include <dlfcn.h>

int /*|*/counter = 5;

int main(int count, char **) {
    return dlsym(RTLD_DEFAULT, count > 5 ? "unknownCounter" : "counter") == &counter ? 0 : 1;
}
