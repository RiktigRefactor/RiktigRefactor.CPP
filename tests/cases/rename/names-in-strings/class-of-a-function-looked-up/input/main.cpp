#include <dlfcn.h>

struct /*|*/Clock {
    static int hours();
};

int Clock::hours() { return 24; }

int main() {
    auto *found = reinterpret_cast<int (*)()>(dlsym(RTLD_DEFAULT, "_ZN5Clock5hoursEv"));
    return found && found() == 24 ? 0 : 1;
}
