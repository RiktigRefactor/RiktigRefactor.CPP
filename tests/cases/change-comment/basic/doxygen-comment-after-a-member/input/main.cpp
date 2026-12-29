struct Size {
    int width;  /*[*////< in metres
                ///< always/*]*/
    int height;
};

int main() {
    Size size{1, 2};
    return size.width + size.height - 3;
}
