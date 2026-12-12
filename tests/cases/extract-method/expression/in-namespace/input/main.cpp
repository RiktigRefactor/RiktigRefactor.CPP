namespace geometry {
    int unit() { return 3; }

    // The perimeter of a square with the given edge.
    int perimeter(int edge) {
        int pair = /*[*/edge * 2 + unit() - unit()/*]*/;
        return pair * 2;
    }
} // namespace geometry

int main() { return geometry::perimeter(5) == 20 ? 0 : 1; }
