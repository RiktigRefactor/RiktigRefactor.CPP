int main() {
    int count = 0;
    {
        long i = 0;
        count += static_cast<int>(i) + 1;
    }
    {
        long i = 2;
        count += static_cast<int>(i) + 1;
    }
    return count == 4 ? 0 : 1;
}
