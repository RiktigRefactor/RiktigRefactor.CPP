int calls = 0;

bool check() {
    ++calls;
    return true;
}

int main() {
    int n = 3;
    auto positive = n > 0;
    if (positive && check()) {
        return calls == 1 ? 0 : 1;
    }
    return 2;
}
