int global;

int main() {
    int *const pointer = /*[*/&global/*]*/;
    return __builtin_constant_p(pointer == &global) ? 0 : 1;
}
