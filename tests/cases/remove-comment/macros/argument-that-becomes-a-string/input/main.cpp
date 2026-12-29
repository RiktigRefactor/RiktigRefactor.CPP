#include <cstring>

#define TEXT(x) #x

int f(int a) { return a; }

int main() { return std::strcmp(TEXT(a/*[*//**//*]*/b), "a b") + f(0); }
