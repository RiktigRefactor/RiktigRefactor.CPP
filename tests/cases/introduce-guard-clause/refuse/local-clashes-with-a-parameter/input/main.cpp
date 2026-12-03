int result = 0;

void run(int count, bool enabled) {
    result += count;
    /*|*/if (enabled) {
        int count = 100;
        result += count;
    }
}

int main() {
    run(1, true);
    return result == 101 ? 0 : 1;
}
