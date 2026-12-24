auto measure(int value) {
    struct Result {
        int amount;
    };
    /*[*/if (value < 0) {
        return Result{0};
    }
    return Result{value};/*]*/
}

int main() { return measure(-1).amount == 0 && measure(4).amount == 4 ? 0 : 1; }
