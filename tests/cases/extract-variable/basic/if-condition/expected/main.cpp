int classify(int n) {
    auto doubled = n * 2;
    if (doubled > 10) {
        return 1;
    }
    return 0;
}

int main() {
    return classify(6) == 1 && classify(2) == 0 ? 0 : 1;
}
