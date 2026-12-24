constexpr int step = 2;

// Moves forward.
int advance(int v) { return v + step; }

int main() { return advance(1) == 3 ? 0 : 1; }
