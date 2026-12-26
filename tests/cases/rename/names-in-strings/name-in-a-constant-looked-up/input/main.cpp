#include <dlfcn.h>

int /*|*/counter = 5;

constexpr const char *SymbolName = "counter";

int main() { return dlsym(RTLD_DEFAULT, SymbolName) == &counter ? 0 : 1; }
