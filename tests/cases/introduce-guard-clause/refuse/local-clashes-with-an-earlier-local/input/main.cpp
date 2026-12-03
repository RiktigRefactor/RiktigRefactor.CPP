int result = 0;

void run(bool enabled) {
    int amount = 1;
    result += amount;
    /*|*/if (enabled) {
        int amount = 10;
        result += amount;
    }
}

int main() {
    run(true);
    return result == 11 ? 0 : 1;
}
