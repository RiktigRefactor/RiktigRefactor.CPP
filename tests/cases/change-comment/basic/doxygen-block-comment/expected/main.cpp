struct Order {
    /**
     * The sum.
     *
     *   indented further
     */
    int add(int a, int b) { return a + b; }
};

int main() { return Order().add(1, 2) - 3; }
