int weight(int value) { return value + 100; }

struct Parcel {
    struct Label {
        int text(int value) const { return weight(value); }
    };
    int base = 2;
    int cost(int value) const {
        return /*[*/base * value/*]*/;
    }
};

int main() {
    Parcel parcel;
    Parcel::Label label;
    return parcel.cost(5) == 10 && label.text(1) == 101 ? 0 : 1;
}
