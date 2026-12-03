int clamp(int value) {
    return value < 0 ? 0 : value;
}

int main() {
    return clamp(-5) == 0 && clamp(5) == 5 && clamp(-1) == 0 ? 0 : 1;
}

