#include <cstring>

#define TEXT(x) #x

int f(int a) { return a; }

int main() { return std::strcmp(TEXT(a + b /*[*//* x *//*]*/), "a + b") + f(0); }
