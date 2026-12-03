int area(int width, int height) {
    return width * height;
}

int room(int w, int h) {
    return /*|*/area(w, h) * 2;
}

int main() {
    return room(2, 3) == 12 ? 0 : 1;
}
