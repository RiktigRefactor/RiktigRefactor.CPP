#define DOUBLE(n) ((n) * 2)

int twice(int n) {
    return DOUBLE(n);
}

int main() {
    int r = /*|*/twice(2);
    return r == 4 ? 0 : 1;
}
