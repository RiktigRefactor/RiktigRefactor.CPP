int parse(int value) try {
    /*[*/if (value < 0) {
        throw 1;
    }
    return value;/*]*/
} catch (int) {
    return -1;
}

int main() { return parse(-5) == -1 && parse(5) == 5 ? 0 : 1; }
