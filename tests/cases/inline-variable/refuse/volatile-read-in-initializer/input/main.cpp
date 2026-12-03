volatile int sensor = 4;

int main() {
    int /*|*/reading = sensor;
    return reading == 4 ? 0 : 1;
}
