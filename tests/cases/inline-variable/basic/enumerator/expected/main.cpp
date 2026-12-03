enum Color { Red, Green, Blue };

int weight(Color other) {
    if (other == Green) {
        return 10;
    }
    return other == Blue ? 2 : 1;
}

int main() {
    return weight(Green) == 10 && weight(Blue) == 2 ? 0 : 1;
}
