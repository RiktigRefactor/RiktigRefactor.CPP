int settle() {
    int n = 1;
    n = 5;
    int /*|*/copy = n;
    return copy + copy;
}

int main() {
    return settle() == 10 ? 0 : 1;
}
