#include <string>

std::string captured;

void run(bool enabled) {
    /*|*/if (enabled) {
        captured = "ab\
            cd";
    }
}

int main() {
    run(true);
    return captured == "ab            cd" ? 0 : 1;
}
