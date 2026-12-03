int classify(int value) {
    switch (value) {
    case /*[*/1/*]*/:
        return 10;
    default:
        return 20;
    }
}

int main() {
    return classify(1) == 10 && classify(2) == 20 ? 0 : 1;
}
