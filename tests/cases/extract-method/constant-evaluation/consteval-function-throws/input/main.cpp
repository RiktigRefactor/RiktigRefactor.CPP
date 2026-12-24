consteval int checked(int value) {
    if (value < 0) {
        /*[*/throw value;/*]*/
    }
    return value;
}

int main() { return checked(3) == 3 ? 0 : 1; }
