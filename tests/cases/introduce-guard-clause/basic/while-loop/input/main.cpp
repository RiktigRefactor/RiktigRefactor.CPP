int visits = 0;
int big = 0;

void run(const int *values, int count) {
    int index = 0;
    while (index < count) {
        int value = values[index++];
        visits += 1;
        /*|*/if (value > 10) {
            big += value;
        }
    }
}

int main() {
    int values[] = {5, 20, 1, 30};
    run(values, 4);
    return visits == 4 && big == 50 ? 0 : 1;
}
