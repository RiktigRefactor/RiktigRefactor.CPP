int calls = 0;

void work() {
    ++calls;
}

int main() {
    work();
    return calls == 1 ? 0 : 1;
}
