int visits = 0;
int total = 0;

void run(const int *values, int count) {
    for (int i = 0; i < count; ++i) {
        visits += 1;
        /*|*/if (values[i] >= 0) {
            if (values[i] == 99) {
                break;
            }
            total += values[i];
        }
    }
}

int main() {
    int values[] = {1, -1, 2, 99, 100};
    run(values, 5);
    return visits == 4 && total == 3 ? 0 : 1;
}
