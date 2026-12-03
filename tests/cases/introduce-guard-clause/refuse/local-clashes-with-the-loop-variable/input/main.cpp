int result = 0;

void run(bool enabled) {
    for (int i = 0; i < 2; ++i) {
        result += i;
        /*|*/if (enabled) {
            int i = 10;
            result += i;
        }
    }
}

int main() {
    run(true);
    return result == 21 ? 0 : 1;
}
