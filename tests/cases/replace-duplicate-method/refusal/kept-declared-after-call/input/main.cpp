int /*|*/early(int x) {
    return x * 2;
}

int caller() {
    return early(3);
}

int /*keep:|*/late(int x) {
    return x * 2;
}

int main() {
    return caller() == 6 && late(1) == 2 ? 0 : 1;
}
