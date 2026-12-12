int limit() { return 10; }

int clamp(int value) {
    int top = limit();
    int result = /*[*/value > top ? top : value/*]*/;
    return result;
}

int main() { return clamp(25) == 10 && clamp(5) == 5 ? 0 : 1; }
