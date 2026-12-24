// begin-snippet: replace-duplicate-method-before
int /*keep:|*/area(int width, int height) {
    return width * height;
}

int /*|*/surface(int w, int h) {
    return w * h;
}

int roomSize() {
    return surface(3, 4);
}
// end-snippet

int main() {
    return roomSize() == 12 && area(2, 5) == 10 ? 0 : 1;
}
