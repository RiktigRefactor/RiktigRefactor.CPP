template <typename T>
class Box {
  public:
    using size_type = unsigned;
    size_type size() const { return 3; }
};

int main() {
    Box<int> box;
    auto count = box.size();
    auto doubled = [](unsigned int count) { return count * 2; }(count);
    return doubled == 6 ? 0 : 1;
}
