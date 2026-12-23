struct Reset {
    int &target;
    ~Reset() { target = 99; }
};

int advance(int value) {
    Reset reset{value};
    return [](int &value) -> int {
        value += 2;
        if (value > 10) {
            return 10;
        }
        return value;
    }(value);
}

int main() { return advance(3) == 5 && advance(20) == 10 ? 0 : 1; }
