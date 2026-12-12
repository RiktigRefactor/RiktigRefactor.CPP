#include "base.h"
int Base::twice() {
    int r = /*[*/n * 2/*]*/;
    return r;
}
int other();
int main() { Base b; return b.twice() == 4 && other() == 1 ? 0 : 1; }
