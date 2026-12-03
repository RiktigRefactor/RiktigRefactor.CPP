int main() {
    int sum = 0;
    {
        int i = 1;
        sum += i * 10;
    }
    {
        int i = 2;
        sum += i * 10;
    }
    {
        int i = 3;
        sum += i * 10;
    }
    return sum == 60 ? 0 : 1;
}
