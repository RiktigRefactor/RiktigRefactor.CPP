int add(int a, int b) {
    /*[*//* adds *//*]*/ a += b;
    return a;
}

int main() { return add(1, 2) - 3; }
