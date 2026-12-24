static int bump(int value) { return value + 1; }
#define NAME Copies
#include "counter.h"

int copies() { return Copies::twice(1); }
