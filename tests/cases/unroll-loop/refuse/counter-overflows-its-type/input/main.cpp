#include <cstdlib>

int runs = 0;

void count() {
    /*|*/for (short i = 32766; i <= 32767; ++i) {
        if (++runs > 5) {
            std::exit(0);
        }
    }
}

int main() {
    count();
    return 1;
}
