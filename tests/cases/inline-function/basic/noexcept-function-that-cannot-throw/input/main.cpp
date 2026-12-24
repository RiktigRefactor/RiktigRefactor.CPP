int absolute(int number) noexcept { return number < 0 ? -number : number; }

int distance(int from, int to) noexcept { return absolute(to - from) + 0; }

int main() {
    int start = 7;
    int steps = /*|*/distance(start, 3);
    return steps == 4 ? 0 : 1;
}
