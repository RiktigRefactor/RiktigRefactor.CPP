constexpr int capacity = 64;

class Buffer {
public:
    int room_left(int used) const {
        return capacity - used;
    }
};

int main() {
    Buffer buffer;
    return buffer.room_left(4) == 60 ? 0 : 1;
}
