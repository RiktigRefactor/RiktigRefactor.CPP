int average(int first, int second) {
    int sum = first + second;
    return sum / 2;
}

int main() {
    return average(4, 8) == average(4, 8) && average(1, 3) == 2 ? 0 : 1;
}
