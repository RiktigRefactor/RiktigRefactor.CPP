#include "text.h"

#if __cplusplus < 201103L
char last() { return text[1]; }
#else
char last();

int main() { return last() == '(' && text[0] == '"' ? 0 : 1; }
#endif
