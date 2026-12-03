int answer() {
    int unused = 7;
    return 42;
}

int main() {
    return answer() + answer() == 84 ? 0 : 1;
}
