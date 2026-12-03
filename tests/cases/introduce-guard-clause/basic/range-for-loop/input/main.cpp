#include <vector>

int visits = 0;
int big = 0;

void run(const std::vector<int> &values) {
    for (int value : values) {
        visits += 1;
        /*|*/if (value > 10) {
            big += value;
        }
    }
}

int main() {
    run({5, 20, 1, 30});
    return visits == 4 && big == 50 ? 0 : 1;
}
