#include "util.h"

int other();

int main() {
    int sink = 0;
    record(sink, true);
    record(sink, false);
    return sink == 12 && other() == 11 ? 0 : 1;
}
