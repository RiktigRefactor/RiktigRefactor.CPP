int main() {
    int count = 0;
    {
        int i = 0;
        count += 1;
    }
    {
        int i = 1;
        count += 1;
    }
    return count == 2 ? 0 : 1;
}
