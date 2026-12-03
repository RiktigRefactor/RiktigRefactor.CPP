#include <string>

std::string events;

struct Probe {
    char id;
    explicit Probe(char c) : id(c) { events += c; }
    ~Probe() { events += static_cast<char>(id + 32); }
};

void work(bool run) {
    Probe outer('A');
    /*|*/if (run) {
        Probe inner('B');
        events += '-';
    }
}

int main() {
    work(true);
    work(false);
    return events == "AB-baAa" ? 0 : 1;
}
