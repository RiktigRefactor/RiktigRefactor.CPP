int classify(int value) {
    if (value != 0) {
        /*[*/if (value < 0) {
            return 1;
        }
        value = 7;/*]*/
    }
    return value;
}

int main() { return classify(-5) == 1 && classify(5) == 7 && classify(0) == 0 ? 0 : 1; }
