#include "base.h"
int probe() { return 1; }
struct Derived : Base {
    int run() { return probe(); }
};
int other() { Derived d; return d.run(); }
