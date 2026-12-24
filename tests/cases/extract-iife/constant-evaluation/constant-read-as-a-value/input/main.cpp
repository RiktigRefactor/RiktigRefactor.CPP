int scaled(int value) {
    const int factor = 3;
    int result = 0;
    /*[*/int product = value * factor;
    result = product + factor;/*]*/
    return result;
}

int main() { return scaled(2) == 9 ? 0 : 1; }
