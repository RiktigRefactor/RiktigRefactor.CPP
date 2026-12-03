struct Counter {
    int base;
    int plus(int n) const { return base + n; }
};

Counter small{1};
Counter large{100};
Counter *current = &small;

int switchToLarge() {
    current = &large;
    return 5;
}

int main() {
    return current->plus(/*[*/switchToLarge()/*]*/) == 6 ? 0 : 1;
}
