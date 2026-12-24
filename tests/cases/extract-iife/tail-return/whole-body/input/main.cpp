int sign(int value) {
    /*[*/if (value < 0) {
        return -1;
    } else {
        return 1;
    }/*]*/
}

int main() { return sign(-3) == -1 && sign(3) == 1 ? 0 : 1; }
