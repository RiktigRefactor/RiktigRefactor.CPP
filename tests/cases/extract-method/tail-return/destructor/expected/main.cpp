int closed = 0;

struct Handle {
    int id;
    explicit Handle(int number) : id(number) {}
private:
    void extracted() {
        if (id < 0) {
            return;
        }
        closed += id;
    }

public:
    virtual ~Handle() {
        extracted();
    }
};

int main() {
    {
        Handle first(4);
        Handle second(-1);
    }
    return closed == 4 ? 0 : 1;
}
