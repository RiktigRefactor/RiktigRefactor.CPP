#define _GNU_SOURCE
#include <dlfcn.h>

int /*|*/hours(void) { return 24; }

int main(void) {
    int (*found)(void) = (int (*)(void))dlsym(RTLD_DEFAULT, "hours");
    return found && found() == hours() ? 0 : 1;
}
