class Shape {
#ifdef WIDE
  public:
#endif
    int area() { return /*[*/2 * 3/*]*/; }

  public:
    static int check() {
        Shape shape;
        return shape.area();
    }
};

int main() {
    return Shape::check() == 6 ? 0 : 1;
}
