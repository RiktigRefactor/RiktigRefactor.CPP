int cleaned = 0;

void bye(int *) { ++cleaned; }

void work() {
    int /*|*/x __attribute__((cleanup(bye))) = 0;
}

int main() {
    work();
    return cleaned == 1 ? 0 : 1;
}
