int add(int a, int b) {
    /*[*/// why??//*]*/
    b += 0;
    return a + b;
}

int main() { return add(1, 2) - 3; }
