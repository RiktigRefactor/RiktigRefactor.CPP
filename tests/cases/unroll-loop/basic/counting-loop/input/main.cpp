#include <string>

int main() {
    std::string out;
    // begin-snippet: unroll-loop-before
    /*|*/for (int i = 0; i < 3; ++i) {
        out += std::to_string(i);
    }
    // end-snippet
    return out == "012" ? 0 : 1;
}
