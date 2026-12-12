struct Shape {
    int sides() const { return 4; }
};

struct Square : Shape {
    int edge = 5;
    int perimeter() const {
        int length = /*[*/edge * 4/*]*/;
        return length;
    }
};

int main() {
    Square square;
    return square.perimeter() == 20 && square.sides() == 4 ? 0 : 1;
}
