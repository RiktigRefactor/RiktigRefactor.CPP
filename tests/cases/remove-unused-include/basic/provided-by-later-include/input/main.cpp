#include /*|*/"point.h"
#include "line.h"

int main() {
    Point origin{0};
    Line line{origin, Point{4}};
    return line.to.x == 4 ? 0 : 1;
}
