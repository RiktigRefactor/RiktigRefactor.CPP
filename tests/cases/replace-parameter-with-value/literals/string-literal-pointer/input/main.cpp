int length(int extra, const char */*|*/text) {
    int count = extra;
    while (text[count - extra] != '\0') {
        ++count;
    }
    return count - extra;
}

int main() {
    return length(0, "abc") + length(5, "abc") == 6 ? 0 : 1;
}
