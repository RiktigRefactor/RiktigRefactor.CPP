int clamp(int value) {
    if (value < 0) {
        value = 0;
    } else if (value > 100) {
        value = 100;
    } else {
        value = value * 1;
    }
    return /*|*/value;
}

int main() {
    return clamp(-3) == 0 && clamp(500) == 100 && clamp(42) == 42 ? 0 : 1;
}
