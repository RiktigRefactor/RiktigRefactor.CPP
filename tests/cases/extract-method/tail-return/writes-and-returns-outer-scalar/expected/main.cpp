struct Reset {
    int &target;
    ~Reset() { target = 99; }
};

static int extracted(int &value) {
    value += 2;
    if (value > 10) {
        return 10;
    }
    return value;
}

int advance(int value) {
    Reset reset{value};
    return extracted(value);
}

int main() { return advance(3) == 5 && advance(20) == 10 ? 0 : 1; }
