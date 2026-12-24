int closed = 0;

struct Handle {
    int id;
    explicit Handle(int number) : id(number) {}
    virtual ~Handle() {
        [this]() -> void {
            if (id < 0) {
                return;
            }
            closed += id;
        }();
    }
};

int main() {
    {
        Handle first(4);
        Handle second(-1);
    }
    return closed == 4 ? 0 : 1;
}
