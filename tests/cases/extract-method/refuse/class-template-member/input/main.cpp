template <class T> struct Holder {
    T value;
    T twice() const {
        T result = /*[*/value + value/*]*/;
        return result;
    }
};

int main() {
    Holder<int> holder{21};
    return holder.twice() == 42 ? 0 : 1;
}
