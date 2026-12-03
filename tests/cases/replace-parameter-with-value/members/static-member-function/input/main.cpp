struct Math {
    static int scale(int value, int factor);
};

int Math::scale(int value, int /*|*/factor) {
    return value * factor;
}

int main() {
    return Math::scale(2, 5) + Math::scale(3, 5) == 25 ? 0 : 1;
}
