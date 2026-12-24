int id(int x) {
    return x;
}

int main() {
    return id(2) == 2 && id(2) == 2 ? 0 : 1;
}
