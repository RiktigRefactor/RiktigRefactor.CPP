static int bump(int &value) { return ++value; }
#define NAME Changes
#include "counter.h"

int changes() { return Changes::twice(1); }
