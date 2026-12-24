#include <vector>

std::vector<int> trace;
bool done = false;

static void extracted() {
    trace.push_back(1);
    done = true;
}

int main() {
    auto finish = [] {
        extracted();
    };
    finish();
    return trace.size() == 1 && done ? 0 : 1;
}
