int copies = 0;

struct Buffer {
    int size = 3;
    Buffer() = default;
    Buffer(const Buffer &other) : size(other.size) { ++copies; }
    Buffer(Buffer &&other) noexcept : size(other.size) {}
};

Buffer make(bool large) {
    Buffer buffer;
    /*[*/if (large) {
        buffer.size = 30;
    }
    return buffer;/*]*/
}

int main() { return make(true).size == 30 && copies == 0 ? 0 : 1; }
