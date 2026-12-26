static void overwrite(int &q, int &r, int &a) {
    q = 5;
    r = a;
}

int main() {
    int a = 1;
    int r = 0;
    int &q = ++a;
    overwrite(q, r, a);
    return r == 5 ? 0 : 1;
}
