#include "shape.h"

int main() {
    Shape triangle{3};
    return triangle.sides == 3 ? 0 : 1;
}
