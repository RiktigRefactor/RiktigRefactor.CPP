int total = 0;

int bump() {
    return ++total;
}

int main() {
    auto increment = bump();
    total += increment;
    return total == 2 ? 0 : 1;
}
