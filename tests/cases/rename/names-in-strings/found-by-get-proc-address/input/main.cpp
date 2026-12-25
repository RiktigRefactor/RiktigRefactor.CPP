#include <cstring>

int /*|*/counter = 5;

// Stands in for the function of Windows, so that the case runs everywhere.
extern "C" void *GetProcAddress(void *, const char *name) {
    return std::strcmp(name, "counter") == 0 ? &counter : nullptr;
}

int main() { return GetProcAddress(nullptr, "counter") == &counter ? 0 : 1; }
