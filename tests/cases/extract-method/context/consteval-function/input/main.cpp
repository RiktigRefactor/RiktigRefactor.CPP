consteval int scaled(int value) {
    int result = /*[*/value * 3/*]*/;
    return result + 1;
}

int main() { return scaled(2) == 7 ? 0 : 1; }
