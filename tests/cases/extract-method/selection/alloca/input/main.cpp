int main() {
    int size = 4;
    char *buffer = /*[*/static_cast<char *>(__builtin_alloca(size))/*]*/;
    buffer[0] = 'a';
    return buffer[0] == 'a' ? 0 : 1;
}
