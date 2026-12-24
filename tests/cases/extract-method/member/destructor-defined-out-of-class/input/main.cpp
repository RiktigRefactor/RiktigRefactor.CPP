int closed = 0;

struct Handle {
    int id;
    explicit Handle(int number) : id(number) {}
    ~Handle();
};

Handle::~Handle() {
    /*[*/int doubled = id * 2;
    closed += doubled;/*]*/
}

int main() {
    { Handle handle(4); }
    return closed == 8 ? 0 : 1;
}
