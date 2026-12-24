#include <cstdio>

int get();

int main() { return std::puts("hi") >= 0 && get() == 5 ? 0 : 1; }
