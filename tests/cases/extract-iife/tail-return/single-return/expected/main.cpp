int next(int value) {
    return [](int value) -> int {
        return value + 1;
    }(value);
}

int main() { return next(4) == 5 ? 0 : 1; }
