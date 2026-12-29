#include <cstring>

#ifdef TEXTUAL
#define CHECK(x) std::strcmp(#x, "f( 4)")
#endif

int f(int a) { return a - 4; }
#ifndef TEXTUAL
int check(int a) { return a; }
#define CHECK check
#endif

int main() { return CHECK(f(/*[*//* x *//*]*/ 4)); }
