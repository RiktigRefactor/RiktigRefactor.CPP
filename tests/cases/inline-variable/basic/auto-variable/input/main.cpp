double half(double value) {
    auto /*|*/factor = 0.5;
    return value * factor;
}

int main() {
    return half(5.0) == 2.5 ? 0 : 1;
}
