struct Size {
    int width;  // in metres
    int height; /*[*/// in metres/*]*/
    int depth;  // in metres
};

int main() { return sizeof(Size) == 3 * sizeof(int) ? 0 : 1; }
