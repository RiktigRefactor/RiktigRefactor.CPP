#include "counter.h"

int fromA();

int main() { return fromA() == 1 && next() == 1 ? 0 : 1; }
