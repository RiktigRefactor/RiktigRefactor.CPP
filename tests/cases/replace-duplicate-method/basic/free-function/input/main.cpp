int /*keep:|*/area(int width, int height) {
    return width * height;
}

int /*|*/surface(int w, int h) {
    return w * h;
}

int main() {
    return surface(2, 3) == area(2, 3) && surface(4, 5) == 20 ? 0 : 1;
}
