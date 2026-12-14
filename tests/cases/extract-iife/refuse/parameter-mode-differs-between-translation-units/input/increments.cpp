static void bump(int &total) { ++total; }

#include "tally.h"

int incrementedTotal() { return Tally().count(); }
