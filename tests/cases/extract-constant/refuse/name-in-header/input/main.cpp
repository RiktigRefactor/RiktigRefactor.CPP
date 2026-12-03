#include "names.h"

int add(int v) {
    return v + /*[*/7/*]*/;
}

int main() { return add(1) == 8 && shared_name() == 1 ? 0 : 1; }
