int main() {
    int line = 0;
    /*|*/for (int i = 0; i < 2; ++i) {
        line = __LINE__;
    }
    return line == 4 ? 0 : 1;
}
