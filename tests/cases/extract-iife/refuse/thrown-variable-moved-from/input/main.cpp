struct Tracked {
    static inline int copies = 0;
    Tracked() {}
    Tracked(const Tracked &) { ++copies; }
    Tracked(Tracked &&) noexcept {}
};

void fail() {
    Tracked thrown;
    /*[*/throw thrown;/*]*/
}

int main() {
    try {
        fail();
    } catch (const Tracked &) {
    }
    return Tracked::copies == 0 ? 0 : 1;
}
