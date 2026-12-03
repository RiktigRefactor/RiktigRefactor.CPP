int main() {
    int a = 5;
    {
        int a = 1, b = /*[*/a + 1/*]*/;
        return b == 2 ? 0 : 1;
    }
}
