struct C {
    int f() {
        Later x{4};
        int r = /*[*/x.v * 2/*]*/;
        return r;
    }
    struct Later {
        int v;
    };
};

int main() {
    C c;
    return c.f() == 8 ? 0 : 1;
}
