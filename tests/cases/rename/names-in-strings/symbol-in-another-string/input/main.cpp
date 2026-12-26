#include <cstring>

int /*|*/counter = 5;

const char *label() { return "counter"; }

int main() { return counter == 5 && std::strlen(label()) == 7 ? 0 : 1; }
