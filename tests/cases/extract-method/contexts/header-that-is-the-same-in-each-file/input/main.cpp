#include <string>

std::string first();
std::string second();

int main() { return first() + second() == "Hello, firstHello, second" ? 0 : 1; }
