int lookup(int key) {
    return key * 2;
}

int main() {
    int /*|*/found = lookup(3);
    if (found > 5) {
        return 0;
    }
    return 1;
}
