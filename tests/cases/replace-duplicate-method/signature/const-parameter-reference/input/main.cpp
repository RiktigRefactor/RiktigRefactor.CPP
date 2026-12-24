int /*keep:|*/read(const int &x) {
    return x;
}

int /*|*/readCopy(int x) {
    return x;
}

int main() {
    int v = 3;
    return readCopy(v) == 3 && read(v) == 3 ? 0 : 1;
}
