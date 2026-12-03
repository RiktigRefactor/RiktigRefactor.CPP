struct Box {
    int weight = 10;
    int total(int qty) const {
        int sum = /*[*/qty * 3/*]*/;
        return sum + weight;
    }
};

int main() {
    Box box;
    return box.total(2) == 16 ? 0 : 1;
}
