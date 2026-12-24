#include <cstdlib>

int runs = 0;

void count() {
    /*|*/for (unsigned i = 2; i >= 0; --i) {
        if (++runs > 5) {
            std::exit(0);
        }
    }
}

int main() {
    count();
    return 1;
}
