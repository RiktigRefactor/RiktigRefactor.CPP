struct Point {
    int x;
};

int main() {
    Point /*|*/origin = Point{3};
    return origin.x == 3 ? 0 : 1;
}
