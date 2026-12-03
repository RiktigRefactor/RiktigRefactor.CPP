struct P { int v; };

int get(P p) {
    return p.v + 1;
}

int main() {
    P p{3};
    int r = /*|*/get(p);
    return r == 4 ? 0 : 1;
}
