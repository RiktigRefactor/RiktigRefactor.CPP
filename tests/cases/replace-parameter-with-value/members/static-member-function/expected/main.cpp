struct Math {
    static int scale(int value);
};

int Math::scale(int value) {
    int factor = 5;
    return value * factor;
}

int main() {
    return Math::scale(2) + Math::scale(3) == 25 ? 0 : 1;
}
