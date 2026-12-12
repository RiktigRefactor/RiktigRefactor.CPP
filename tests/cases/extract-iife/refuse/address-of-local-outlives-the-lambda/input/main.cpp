int overwrite(int value) {
    volatile int scratch[16];
    for (int index = 0; index < 16; ++index) {
        scratch[index] = value;
    }
    return scratch[0];
}

int main() {
    int *pointer = nullptr;
    /*[*/int local = 5;
    pointer = &local;/*]*/
    overwrite(9);
    return *pointer == 5 ? 0 : 1;
}
