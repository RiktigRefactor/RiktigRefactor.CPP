int perimeter(int width, int height) {
    return 2 * (width + height);
}

int main() {
    int w = 3;
    int h = 4;
    // begin-snippet: inline-function-after
    int width = w;
    int height = h;
    int fence = (2 * (width + height)) + 1;
    // end-snippet
    return fence == 15 ? 0 : 1;
}
