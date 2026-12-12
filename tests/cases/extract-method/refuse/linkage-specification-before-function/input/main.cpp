extern "C" int twice(int value) {
    int result = /*[*/value * 2/*]*/;
    return result;
}

int main() { return twice(21) == 42 ? 0 : 1; }
