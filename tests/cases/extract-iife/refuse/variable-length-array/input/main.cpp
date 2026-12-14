int main(int argc, char **) {
    int size = argc + 2;
    int values[size];
    values[0] = 4;
    int next = /*[*/values[0] + 1/*]*/;
    return next == 5 ? 0 : 1;
}
