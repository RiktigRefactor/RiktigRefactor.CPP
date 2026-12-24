struct Point {
    int x;
    int y;
};

static Point extracted(Point &point) {
    if (point.x < 0) {
        point.x = 0;
    }
    return point;
}

Point clamp(int x, int y) {
    Point point{x, y};
    return extracted(point);
}

int main() {
    Point point = clamp(-3, 4);
    return point.x == 0 && point.y == 4 ? 0 : 1;
}
