int answer(int /*|*/unused) {
    return 42;
}

int main() {
    return answer(7) + answer(7) == 84 ? 0 : 1;
}
