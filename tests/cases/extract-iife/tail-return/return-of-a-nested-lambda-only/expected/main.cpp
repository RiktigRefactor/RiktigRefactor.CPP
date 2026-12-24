int result = 0;

void store(int value) {
    [](int value) {
        auto twice = [](int number) { return number * 2; };
        result = twice(value);
    }(value);
}

int main() {
    store(4);
    return result == 8 ? 0 : 1;
}
