template <typename T>
class Box {
  public:
    using size_type = unsigned;
    size_type size() const { return 3; }
};

int main() {
    Box<int> box;
    auto count = box.size();
    auto doubled = /*[*/count * 2/*]*/;
    return doubled == 6 ? 0 : 1;
}
