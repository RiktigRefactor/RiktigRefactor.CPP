constexpr char separator = ',';

char separator_of() {
    return separator;
}

int main() {
    return separator_of() == ',' ? 0 : 1;
}
