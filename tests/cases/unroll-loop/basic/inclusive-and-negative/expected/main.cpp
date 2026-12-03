int main() {
    int sum = 0;
    {
        int i = -1;
        sum += i * 10;
    }
    {
        int i = 0;
        sum += i * 10;
    }
    {
        int i = 1;
        sum += i * 10;
    }
    return sum == 0 ? 0 : 1;
}
