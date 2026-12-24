struct Chosen {
    int by;
    Chosen(int &&) : by(1) {}
    Chosen(const int &) : by(2) {}
};

Chosen choose(int value) {
    /*[*/++value;
    return value;/*]*/
}

int main() { return choose(3).by == 1 ? 0 : 1; }
