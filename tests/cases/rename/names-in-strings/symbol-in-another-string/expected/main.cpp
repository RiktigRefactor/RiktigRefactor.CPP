#include <cstring>

int total = 5;

const char *label() { return "counter"; }

int main() { return total == 5 && std::strlen(label()) == 7 ? 0 : 1; }
