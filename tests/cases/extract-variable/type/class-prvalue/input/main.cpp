struct Point {
    int x;
    int y;
};

Point origin() { return Point{1, 2}; }

int main() {
    return /*[*/origin()/*]*/.y == 2 ? 0 : 1;
}
