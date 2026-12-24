int closed = 0;

struct Handle {
    int id;
    explicit Handle(int number) : id(number) {}
    ~Handle();
private:
    void extracted();
};

void Handle::extracted() {
    int doubled = id * 2;
    closed += doubled;
}

Handle::~Handle() {
    extracted();
}

int main() {
    { Handle handle(4); }
    return closed == 8 ? 0 : 1;
}
