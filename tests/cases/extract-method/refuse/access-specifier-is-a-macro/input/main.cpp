#define private public

struct C {
    int n = 3;
    int f() { return /*[*/n * 2/*]*/; }
};

int main() {
    C c;
    return c.f() == 6 ? 0 : 1;
}
