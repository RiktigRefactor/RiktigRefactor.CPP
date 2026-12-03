int main() {
    int total = 0;
    {
        int i = 0;
        auto f = [i] { return i * 2; };
        total += f();
    }
    {
        int i = 1;
        auto f = [i] { return i * 2; };
        total += f();
    }
    {
        int i = 2;
        auto f = [i] { return i * 2; };
        total += f();
    }
    return total == 6 ? 0 : 1;
}
