#include "counter.h"

int fromA();

int main() { return fromA() == 1 && Local::next() == 1 ? 0 : 1; }
