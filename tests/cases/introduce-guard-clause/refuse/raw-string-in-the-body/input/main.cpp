#include <string>

std::string captured;

void run(bool enabled) {
    /*|*/if (enabled) {
        captured = R"(first
            second)";
    }
}

int main() {
    run(true);
    return captured == "first\n            second" ? 0 : 1;
}
