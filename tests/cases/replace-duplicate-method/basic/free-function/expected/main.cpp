int area(int width, int height) {
    return width * height;
}

int main() {
    return area(2, 3) == area(2, 3) && area(4, 5) == 20 ? 0 : 1;
}
