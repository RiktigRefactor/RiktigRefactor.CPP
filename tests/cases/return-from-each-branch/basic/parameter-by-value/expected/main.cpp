int clamp(int value) {
    if (value < 0) {
        return 0;
    } else if (value > 100) {
        return 100;
    } else {
        return value * 1;
    }
}

int main() {
    return clamp(-3) == 0 && clamp(500) == 100 && clamp(42) == 42 ? 0 : 1;
}
