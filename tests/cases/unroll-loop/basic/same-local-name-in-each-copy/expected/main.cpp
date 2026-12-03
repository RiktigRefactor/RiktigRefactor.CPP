int main() {
    int total = 0;
    {
        int i = 0;
        int doubled = i * 2;
        total += doubled;
    }
    {
        int i = 1;
        int doubled = i * 2;
        total += doubled;
    }
    return total == 2 ? 0 : 1;
}
