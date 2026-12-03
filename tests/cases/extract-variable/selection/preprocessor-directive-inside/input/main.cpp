int main() {
    int total = /*[*/1
#if 1
        + 2
#else
        + 3
#endif
        + 4/*]*/;
    return total == 7 ? 0 : 1;
}
