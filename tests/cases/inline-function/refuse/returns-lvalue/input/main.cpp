int g = 5;

int get(int unused) {
    return g;
}

int main() {
    int r = /*|*/get(1);
    return r == 5 ? 0 : 1;
}
