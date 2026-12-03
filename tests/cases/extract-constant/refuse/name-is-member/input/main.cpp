struct Box {
    int size = 3;
    int doubled() const { return size * /*[*/2/*]*/; }
};

int main() { Box b; return b.doubled() == 6 ? 0 : 1; }
