int main() {
    int value = 1;
    /*[*/asm volatile("" : "+r"(value));/*]*/
    return value - 1;
}
