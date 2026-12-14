int main() {
    int x = 5;
    int sum = 0;
    {
        /*[*/int y = x;
        int x = 2;
        sum = y + x;/*]*/
    }
    return sum == 7 ? 0 : 1;
}
