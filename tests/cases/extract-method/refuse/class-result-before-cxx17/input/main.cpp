struct Counted {
    static int moves;
    Counted() {}
    Counted(Counted &&) { ++moves; }
};

int Counted::moves = 0;

static Counted make() { return Counted(); }

int main() {
    Counted made = /*[*/make()/*]*/;
    (void)made;
    return Counted::moves == 2 ? 0 : 1;
}
