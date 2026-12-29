#include <cstddef>

int main() {
#define _km "km"
    const char text[] = "5"/*[*//**//*]*/_km;
    return sizeof(text) - 4;
}
