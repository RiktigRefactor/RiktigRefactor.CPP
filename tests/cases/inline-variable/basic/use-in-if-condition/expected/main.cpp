int lookup(int key) {
    return key * 2;
}

int main() {
    if (lookup(3) > 5) {
        return 0;
    }
    return 1;
}
