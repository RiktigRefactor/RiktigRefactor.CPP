int read() {
    const int length = 3;
    /*[*/int values[length] = {1, 2, 3};
    return values[length - 1];/*]*/
}

int main() { return read() == 3 ? 0 : 1; }
