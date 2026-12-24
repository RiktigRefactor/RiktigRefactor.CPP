auto factorial(int number);

auto factorial(int number) {
    if (number == 0) {
        return 1;
    }
    return number * /*[*/factorial(number - 1)/*]*/;
}

int main() { return factorial(4) == 24 ? 0 : 1; }
