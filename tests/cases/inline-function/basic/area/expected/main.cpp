int area(int width, int height) {
    return width * height;
}

int room(int w, int h) {
    int width = w;
    int height = h;
    return (width * height) * 2;
}

int main() {
    return room(2, 3) == 12 ? 0 : 1;
}
