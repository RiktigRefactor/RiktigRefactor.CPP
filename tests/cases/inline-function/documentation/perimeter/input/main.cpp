int perimeter(int width, int height) {
    return 2 * (width + height);
}

int main() {
    int w = 3;
    int h = 4;
    // begin-snippet: inline-function-before
    int fence = /*|*/perimeter(w, h) + 1;
    // end-snippet
    return fence == 15 ? 0 : 1;
}
