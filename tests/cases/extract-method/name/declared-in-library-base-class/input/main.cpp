#include <string>

struct Label : std::string {
    int padding = 2;
    int width() const {
        int both = /*[*/padding * 2/*]*/;
        return both + 1;
    }
};

int main() {
    Label label;
    label.assign("abc");
    return label.width() == 5 && label.length() == 3 ? 0 : 1;
}
