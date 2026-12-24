#include <string>

std::string events;

struct Tracked {
    const char *name;
    explicit Tracked(const char *text) : name(text) {}
    Tracked(const Tracked &) = delete;
    Tracked(Tracked &&other) noexcept : name(other.name) { other.name = "moved"; }
    ~Tracked() { events += name; }
};

Tracked make(bool special) {
    Tracked outer("o");
    /*[*/Tracked inner("i");
    if (special) {
        return Tracked("s");
    }
    return inner;/*]*/
}

int main() {
    {
        Tracked special = make(true);
        events += "|";
    }
    return events == "io|s" ? 0 : 1;
}
