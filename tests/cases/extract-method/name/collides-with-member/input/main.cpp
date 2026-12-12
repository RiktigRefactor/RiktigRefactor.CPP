struct Room {
    int width = 3;
    int depth = 4;
    int area() const { return width * depth; }
    int volume(int height) const {
        return /*[*/width * depth * height/*]*/;
    }
};

int main() {
    Room room;
    return room.volume(2) == 24 && room.area() == 12 ? 0 : 1;
}
