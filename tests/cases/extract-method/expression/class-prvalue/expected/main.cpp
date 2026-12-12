int copies = 0;

struct Point {
    int x;
    int y;
    Point(int x, int y) : x(x), y(y) {}
    Point(const Point &other) : x(other.x), y(other.y) { ++copies; }
};

static Point makePoint(int a, int b) {
    return Point(a, b);
}

int main() {
    int a = 3;
    int b = 4;
    Point point = makePoint(a, b);
    return point.x == 3 && point.y == 4 && copies == 0 ? 0 : 1;
}
