#include <cstring>

int main() { return std::strlen(R"(/*[*/// b/*]*/)") - 4; }
