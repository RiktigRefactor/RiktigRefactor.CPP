struct Numbers {
    int values[3] = {1, 2, 3};
    int first() const {
        return /*[*/values[0] * 1/*]*/;
    }
};

int main() {
    Numbers numbers;
    return numbers.first() == 1 ? 0 : 1;
}
