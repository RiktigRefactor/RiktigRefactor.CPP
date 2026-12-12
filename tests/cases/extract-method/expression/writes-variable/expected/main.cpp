static int next(int &count) {
    return count++;
}

int main() {
    int count = 5;
    int before = next(count);
    return before == 5 && count == 6 ? 0 : 1;
}
