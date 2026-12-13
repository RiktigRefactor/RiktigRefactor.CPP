int main() {
    int values[4] = {};
    int *first = values;
    int *last = values + 3;
    auto distance = last - first;
    long next = /*[*/distance + 1/*]*/;
    return next == 4 ? 0 : 1;
}
