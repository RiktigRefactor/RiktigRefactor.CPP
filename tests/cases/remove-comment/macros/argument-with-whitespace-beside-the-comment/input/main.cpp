#include <cstring>

#define TEXT(x) #x

int f(int a) { return a; }

int main() { return std::strcmp(TEXT(f(/*[*//* x *//*]*/ 4)), "f( 4)") + f(0); }
