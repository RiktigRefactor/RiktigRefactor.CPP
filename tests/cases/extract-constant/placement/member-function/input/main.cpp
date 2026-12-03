class Buffer {
public:
    int room_left(int used) const {
        return /*[*/64/*]*/ - used;
    }
};

int main() {
    Buffer buffer;
    return buffer.room_left(4) == 60 ? 0 : 1;
}
