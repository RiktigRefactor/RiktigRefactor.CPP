int /*keep:|*/applyTwice(int x) {
    auto add = [](int v) { return v + 1; };
    return add(add(x));
}

int /*|*/plusTwoViaLambda(int x) {
    auto add = [](int v) { return v + 1; };
    return add(add(x));
}

int main() {
    return plusTwoViaLambda(1) == 3 && applyTwice(1) == 3 ? 0 : 1;
}
