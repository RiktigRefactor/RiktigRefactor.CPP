class Room {
  public:
    Room(int width, int depth) : width_(width), depth_(depth) {}
    int cost(int rate);

  private:
    int width_;
    int depth_;
    int area();
};

int Room::area() {
    return width_ * depth_;
}

int Room::cost(int rate) {
    int size = area();
    return size * rate;
}

int main() {
    Room room(3, 4);
    return room.cost(2) == 24 ? 0 : 1;
}
