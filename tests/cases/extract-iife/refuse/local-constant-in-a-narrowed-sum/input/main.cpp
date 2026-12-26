int main() {
    const int code = 64;
    char letter = 0;
    /*[*/char braced{code + 1};
    letter = braced;/*]*/
    return letter == 'A' ? 0 : 1;
}
