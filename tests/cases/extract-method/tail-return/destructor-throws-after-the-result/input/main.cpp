struct Text {
    int size;
    ~Text() { size = 0; }
};

struct Failing {
    bool fails;
    ~Failing() noexcept(false) {
        if (fails) {
            throw 1;
        }
    }
};

Text make(bool fails) {
    Text outer{1};
    /*[*/Failing failing{fails};
    return Text{outer.size + 1};/*]*/
}

int main() {
    try {
        make(true);
    } catch (int) {
        return make(false).size == 2 ? 0 : 1;
    }
    return 1;
}
