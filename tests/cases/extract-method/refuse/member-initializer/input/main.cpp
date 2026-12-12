struct Box {
    int volume;
    Box(int width, int height, int depth) : volume(/*[*/width * height * depth/*]*/) {}
};

int main() {
    Box box(2, 3, 4);
    return box.volume == 24 ? 0 : 1;
}
