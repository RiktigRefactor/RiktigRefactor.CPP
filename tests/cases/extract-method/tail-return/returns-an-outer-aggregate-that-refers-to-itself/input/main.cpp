struct Node {
    int value;
    Node *self;
    int padding[8];
};

Node make(int value) {
    Node node{value, nullptr, {}};
    node.self = &node;
    /*[*/node.value += 1;
    return node;/*]*/
}

int main() {
    Node node = make(4);
    return node.self == &node && node.value == 5 ? 0 : 1;
}
