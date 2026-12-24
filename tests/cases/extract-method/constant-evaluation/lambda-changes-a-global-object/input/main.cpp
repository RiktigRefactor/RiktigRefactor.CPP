#include <vector>

std::vector<int> trace;
bool done = false;

int main() {
    auto finish = [] {
        /*[*/trace.push_back(1);
        done = true;/*]*/
    };
    finish();
    return trace.size() == 1 && done ? 0 : 1;
}
