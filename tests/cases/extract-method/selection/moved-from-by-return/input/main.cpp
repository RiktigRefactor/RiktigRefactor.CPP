int copies = 0;

struct Buffer {
    int size = 3;
    Buffer() = default;
    Buffer(const Buffer &other) : size(other.size) { ++copies; }
    Buffer(Buffer &&other) noexcept : size(other.size) {}
};

Buffer make(bool flag) {
    Buffer first;
    Buffer second;
    if (flag) {
        return /*[*/first/*]*/;
    }
    return second;
}

int main() {
    Buffer buffer = make(true);
    return buffer.size == 3 && copies == 0 ? 0 : 1;
}
