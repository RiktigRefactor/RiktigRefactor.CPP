#define COLOR(name) name,
enum Color {
#include "colors.h"
};
#undef COLOR
#define COLOR(name) #name,
const char *const names[] = {
#include "colors.h"
};

int main() { return names[Green][0] == 'G' ? 0 : 1; }
