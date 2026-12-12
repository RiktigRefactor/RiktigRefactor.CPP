static void scale(int input, int &result) {
    int doubled = input * 2;
    result = doubled + 1;
}

int main() {
    int result = 0;
    int input = 5;
    scale(input, result);
    return result == 11 ? 0 : 1;
}
