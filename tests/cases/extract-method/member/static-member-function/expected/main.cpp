class Registry {
    static decltype(auto) nextId() {
        return (++last_);
    }

  public:
    static int allocate() {
        int id = nextId();
        return id * 10;
    }

  private:
    static int last_;
};

int Registry::last_ = 0;

int main() { return Registry::allocate() == 10 && Registry::allocate() == 20 ? 0 : 1; }
