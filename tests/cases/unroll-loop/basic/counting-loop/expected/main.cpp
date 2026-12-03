#include <string>

int main() {
    std::string out;
    // begin-snippet: unroll-loop-after
    {
        int i = 0;
        out += std::to_string(i);
    }
    {
        int i = 1;
        out += std::to_string(i);
    }
    {
        int i = 2;
        out += std::to_string(i);
    }
    // end-snippet
    return out == "012" ? 0 : 1;
}
