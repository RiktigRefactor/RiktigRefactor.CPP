int closed = 0;

struct Handle {
    int id;
    explicit Handle(int number) : id(number) {}
private:
    void extracted() {
        int doubled = id * 2;
        closed += doubled;
    }

public:
    ~Handle() {
        extracted();
    }
};

int main() {
    { Handle handle(4); }
    return closed == 8 ? 0 : 1;
}
