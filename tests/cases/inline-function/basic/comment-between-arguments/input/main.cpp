int add(int first, int second) { return first + second; }

int main() {
    int total = /*|*/add(1, /* the rest */ 2);
    return total == 3 ? 0 : 1;
}
