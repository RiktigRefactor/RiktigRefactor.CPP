int area(int width, int depth = /*[*/2 * 3/*]*/) { return width * depth; }

int main() { return area(2) == 12 ? 0 : 1; }
