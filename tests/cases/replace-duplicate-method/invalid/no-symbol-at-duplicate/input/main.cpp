int /*keep:|*/keep(int x) {
    return x;
}

int main() {
    /*|*/return keep(1) == 1 ? 0 : 1;
}
