int main() {
    auto half = [](int value) {
        if (value % 2 == 0) {
            return value / 2;
        } else {
            /*[*/int odd = value;
            throw odd;/*]*/
        }
    };
    try {
        half(7);
    } catch (int odd) {
        return odd == 7 && half(6) == 3 ? 0 : 1;
    }
    return 1;
}
