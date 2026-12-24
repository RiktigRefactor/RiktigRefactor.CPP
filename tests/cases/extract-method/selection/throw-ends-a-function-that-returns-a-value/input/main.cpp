int half(int value) {
    if (value % 2 == 0) {
        return value / 2;
    }
    /*[*/throw value;/*]*/
}

int main() {
    try {
        half(7);
    } catch (int odd) {
        return odd == 7 && half(6) == 3 ? 0 : 1;
    }
    return 1;
}
