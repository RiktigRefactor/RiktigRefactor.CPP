static void rejectNegative(int value) {
    if (value < 0) {
        throw value;
    }
}

int checked(int value) noexcept {
    try {
        rejectNegative(value);
        return value;
    } catch (int thrown) {
        return -thrown * 100;
    }
}

int main() { return checked(3) == 3 && checked(-2) == 200 ? 0 : 1; }
