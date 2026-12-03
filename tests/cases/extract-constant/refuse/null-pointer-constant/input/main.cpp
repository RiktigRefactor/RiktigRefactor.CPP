int is_null(int* pointer) {
    return pointer == nullptr ? 1 : 0;
}

int call() {
    return is_null(/*[*/0/*]*/);
}

int main() {
    return call() == 1 ? 0 : 1;
}
