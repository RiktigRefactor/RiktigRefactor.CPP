int main() {
    int sum = 0;
    {
        int i = 10;
        sum = sum * 10 + i;
    }
    {
        int i = 6;
        sum = sum * 10 + i;
    }
    {
        int i = 2;
        sum = sum * 10 + i;
    }
    return sum == 1062 ? 0 : 1;
}
