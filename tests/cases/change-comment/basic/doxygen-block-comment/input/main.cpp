struct Order {
    /*[*//**
     * Adds.
     *
     * @return the sum
     *//*]*/
    int add(int a, int b) { return a + b; }
};

int main() { return Order().add(1, 2) - 3; }
