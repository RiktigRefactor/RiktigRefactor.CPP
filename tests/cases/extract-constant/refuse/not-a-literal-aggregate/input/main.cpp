struct Pair { int a; int b; };

int total() {
    Pair p = /*[*/Pair{1, 2}/*]*/;
    p.a += 1;
    return p.a + p.b;
}

int main() { return total() == 4 ? 0 : 1; }
