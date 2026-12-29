struct Size {
    int width;  // in metres
    int height;
    int depth;  // in metres
};

int main() { return sizeof(Size) == 3 * sizeof(int) ? 0 : 1; }
