typedef int Four __attribute__((vector_size(16)));

int main() {
    Four numbers = {1, 2, 3, 4};
    int second = /*[*/numbers[1]/*]*/;
    return second == 2 ? 0 : 1;
}
