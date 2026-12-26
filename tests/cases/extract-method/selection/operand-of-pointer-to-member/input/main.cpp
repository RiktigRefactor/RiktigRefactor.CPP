struct M {
    int a = 1;
    int b = 2;
};

int main() {
    M m;
    int M::*pointer = &/*[*/M::b/*]*/;
    return m.*pointer == 2 ? 0 : 1;
}
