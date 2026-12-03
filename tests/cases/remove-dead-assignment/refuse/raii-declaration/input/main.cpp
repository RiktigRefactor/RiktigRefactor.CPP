int destructions = 0;

struct Guard {
    ~Guard() { ++destructions; }
};

int f() {
    Guard /*|*/guard = Guard();
    return 1;
}

int main() {
    return f() == 1 && destructions >= 1 ? 0 : 1;
}
