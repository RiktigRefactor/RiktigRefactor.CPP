const int kLimit = 10;

int clamp(int value) {
    int /*|*/cap = kLimit;
    if (value > cap) {
        return cap;
    }
    return value;
}

int main() {
    return clamp(50) == 10 && clamp(3) == 3 ? 0 : 1;
}
