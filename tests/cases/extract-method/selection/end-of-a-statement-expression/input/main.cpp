int main() {
    int a = 2;
    int r = ({
        int b = a;
        /*[*/b + 1;/*]*/
    });
    return r == 3 ? 0 : 1;
}
