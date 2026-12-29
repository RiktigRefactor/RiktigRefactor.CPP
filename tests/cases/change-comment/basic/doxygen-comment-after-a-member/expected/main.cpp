struct Size {
    int width;  ///< in feet
    int height;
};

int main() {
    Size size{1, 2};
    return size.width + size.height - 3;
}
