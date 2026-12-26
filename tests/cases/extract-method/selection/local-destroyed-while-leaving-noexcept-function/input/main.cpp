#include <cstdlib>
#include <exception>

bool destroyed = false;

struct Guard {
    ~Guard() { destroyed = true; }
};

void fail() { throw 1; }

void run() noexcept {
    /*[*/Guard guard;
    fail();/*]*/
}

int main() {
    std::set_terminate([] { std::_Exit(destroyed ? 1 : 0); });
    run();
}
