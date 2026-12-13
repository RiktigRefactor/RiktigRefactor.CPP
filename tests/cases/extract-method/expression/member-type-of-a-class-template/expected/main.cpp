template <typename T>
struct Sizes {
    using size_type = unsigned;
};

template <typename T, typename Traits = Sizes<T>>
class Box {
  public:
    using size_type = typename Traits::size_type;
    size_type size() const { return 3; }
};

static Box<int>::size_type countOf(Box<int> &box) {
    return box.size();
}

int main() {
    Box<int> box;
    auto count = countOf(box);
    return count == 3 ? 0 : 1;
}
