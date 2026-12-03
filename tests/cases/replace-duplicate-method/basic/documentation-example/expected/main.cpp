// begin-snippet: replace-duplicate-method-after
int area(int width, int height) {
    return width * height;
}

int roomSize() {
    return area(3, 4);
}
// end-snippet

int main() {
    return roomSize() == 12 && area(2, 5) == 10 ? 0 : 1;
}
