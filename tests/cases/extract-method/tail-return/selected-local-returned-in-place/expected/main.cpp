#include <string>

std::string events;

struct Tracked {
    const char *name;
    explicit Tracked(const char *text) : name(text) {}
    Tracked(const Tracked &) = delete;
    Tracked(Tracked &&other) noexcept : name(other.name) { other.name = "moved"; }
    ~Tracked() { events += name; }
};

static Tracked extracted(bool special) {
    Tracked inner("i");
    if (special) {
        return Tracked("s");
    }
    return inner;
}

Tracked make(bool special) {
    Tracked outer("o");
    return extracted(special);
}

int main() {
    {
        Tracked special = make(true);
        events += "|";
    }
    return events == "io|s" ? 0 : 1;
}
