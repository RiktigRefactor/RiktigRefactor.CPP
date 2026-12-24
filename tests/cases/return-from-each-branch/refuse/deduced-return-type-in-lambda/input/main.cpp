int main() {
    auto half = [](bool c) {
        int r = 0;
        if (c) {
            /*|*/r = 2.5;
        } else {
            r = 7.5;
        }
        return r;
    };
    return half(true) * 2 == 4 ? 0 : 1;
}
