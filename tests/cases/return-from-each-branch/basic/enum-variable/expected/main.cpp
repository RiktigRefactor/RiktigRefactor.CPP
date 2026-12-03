enum class Colour { Red, Green, Blue };

Colour pick(int n) {
    Colour colour = Colour::Red;
    if (n == 1) {
        return Colour::Green;
    } else {
        return Colour::Blue;
    }
}

int main() {
    return pick(1) == Colour::Green && pick(2) == Colour::Blue ? 0 : 1;
}
