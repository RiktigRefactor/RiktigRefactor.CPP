struct Box {
    int doubled(int k) {
        return k * 2;
    }
};

int main() {
    Box b;
    int r = b./*|*/doubled(2);
    return r == 4 ? 0 : 1;
}
