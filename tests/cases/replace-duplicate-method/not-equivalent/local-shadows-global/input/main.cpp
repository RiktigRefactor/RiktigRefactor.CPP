int count = 100;

int /*keep:|*/bump() {
    return count + 1;
}

int /*|*/bumpLocal() {
    int count = 5;
    return count + 1;
}

int main() {
    return bumpLocal() == 6 && bump() == 101 ? 0 : 1;
}
