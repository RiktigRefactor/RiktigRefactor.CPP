auto distance(const char *from, const char *to) {
    /*[*/if (from > to) {
        return from - to;
    }
    return to - from;/*]*/
}

int main() {
    const char text[] = "abc";
    return distance(text, text + 2) == 2 ? 0 : 1;
}
