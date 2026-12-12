int main() {
    volatile int port = 5;
    /*[*/port/*]*/;
    return port == 5 ? 0 : 1;
}
