#include <cstring>

int main() { return std::strlen("a /*[*/// b/*]*/") - 6; }
