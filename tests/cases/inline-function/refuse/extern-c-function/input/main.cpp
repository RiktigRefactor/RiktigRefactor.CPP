extern "C" int twice(int n) {
    return n * 2;
}

int main() {
    int r = /*|*/twice(2);
    return r == 4 ? 0 : 1;
}
