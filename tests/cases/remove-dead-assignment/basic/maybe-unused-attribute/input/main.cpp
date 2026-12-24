int calls = 0;

void work() {
    [[maybe_unused]] int /*|*/x = 0;
    ++calls;
}

int main() {
    work();
    return calls == 1 ? 0 : 1;
}
