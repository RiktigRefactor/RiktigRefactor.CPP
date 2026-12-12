int next() {
    static int counter = 0;
    /*[*/counter += 2;/*]*/
    return counter;
}

int main() { return next() == 2 && next() == 4 ? 0 : 1; }
