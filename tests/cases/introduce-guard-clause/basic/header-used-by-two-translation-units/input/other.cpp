#include "util.h"

int other() {
    int sink = 0;
    record(sink, true);
    return sink;
}
