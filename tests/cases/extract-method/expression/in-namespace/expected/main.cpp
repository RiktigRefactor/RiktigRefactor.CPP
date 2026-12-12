namespace geometry {
    int unit() { return 3; }

    static int twiceOf(int edge) {
        return edge * 2 + unit() - unit();
    }

    // The perimeter of a square with the given edge.
    int perimeter(int edge) {
        int pair = twiceOf(edge);
        return pair * 2;
    }
} // namespace geometry

int main() { return geometry::perimeter(5) == 20 ? 0 : 1; }
