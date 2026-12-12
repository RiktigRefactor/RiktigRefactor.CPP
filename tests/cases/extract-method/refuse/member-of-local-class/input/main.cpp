int main() {
    struct Doubler {
        int base = 21;
        int twice() const {
            return /*[*/base * 2/*]*/;
        }
    };
    Doubler doubler;
    return doubler.twice() == 42 ? 0 : 1;
}
