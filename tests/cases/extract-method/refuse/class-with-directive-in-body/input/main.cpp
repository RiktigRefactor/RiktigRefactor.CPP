class Room {
  public:
    int cost(int rate);
#ifdef WITH_HEIGHT
    int height_ = 2;
#endif

  private:
    int width_ = 3;
    int depth_ = 4;
};

int Room::cost(int rate) {
    int size = /*[*/width_ * depth_/*]*/;
    return size * rate;
}

int main() {
    Room room;
    return room.cost(2) == 24 ? 0 : 1;
}
