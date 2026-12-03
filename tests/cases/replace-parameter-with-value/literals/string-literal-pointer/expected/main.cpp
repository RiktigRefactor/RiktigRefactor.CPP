int length(int extra) {
    const char *text = "abc";
    int count = extra;
    while (text[count - extra] != '\0') {
        ++count;
    }
    return count - extra;
}

int main() {
    return length(0) + length(5) == 6 ? 0 : 1;
}
