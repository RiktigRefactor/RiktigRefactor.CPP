int calls = 0;

bool check() {
    ++calls;
    return true;
}

int main() {
    int n = 3;
    if (/*[*/n > 0/*]*/ && check()) {
        return calls == 1 ? 0 : 1;
    }
    return 2;
}
