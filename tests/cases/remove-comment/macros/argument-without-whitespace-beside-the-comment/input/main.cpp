#include <cstring>

#define TEXT(x) #x

int f(int a) { return a; }

int main() { return std::strcmp(TEXT(f(4/*[*//* x *//*]*/)), "f(4 )") + f(0); }
