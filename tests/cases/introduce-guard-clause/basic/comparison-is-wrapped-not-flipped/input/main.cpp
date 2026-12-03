#include <limits>

int visits = 0;
int hits = 0;

void run(double a, double b) {
    visits += 1;
    /*|*/if (a < b) {
        hits += 1;
        hits += 10;
    }
}

int main() {
    run(1.0, 2.0);
    run(2.0, 1.0);
    run(std::numeric_limits<double>::quiet_NaN(), 1.0);
    return visits == 3 && hits == 11 ? 0 : 1;
}
