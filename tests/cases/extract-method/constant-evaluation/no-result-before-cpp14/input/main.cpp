constexpr int checked(int value) {
    return /*[*/static_cast<void>(value)/*]*/, value;
}

int fixedValue = checked(3);

int main() { return fixedValue == 3 ? 0 : 1; }
