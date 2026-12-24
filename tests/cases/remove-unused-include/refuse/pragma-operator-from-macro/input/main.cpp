/*|*/#include "pack.h"

struct S {
    char c;
    int i;
};

int main() { return sizeof(S) == 5 ? 0 : 1; }
