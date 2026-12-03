int counter = 1;

void touch() {
    counter = 9;
}

int main() {
    int /*|*/snapshot = counter;
    touch();
    return snapshot == 1 ? 0 : 1;
}
