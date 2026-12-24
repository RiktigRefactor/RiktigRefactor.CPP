int classify(int value) {
    int doubled = value * 2;
    return [](int doubled) -> int {
        if (doubled < 0) {
            return 1;
        }
        return 0;
    }(doubled);
}

int main() { return classify(-5) == 1 && classify(5) == 0 ? 0 : 1; }
