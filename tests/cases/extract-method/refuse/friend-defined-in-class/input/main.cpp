struct Amount {
    int value = 21;
    friend int twice(const Amount &amount) {
        int result = /*[*/amount.value * 2/*]*/;
        return result;
    }
};

int main() {
    Amount amount;
    return twice(amount) == 42 ? 0 : 1;
}
