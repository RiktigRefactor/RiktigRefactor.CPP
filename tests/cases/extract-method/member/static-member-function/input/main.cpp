class Registry {
  public:
    static int allocate() {
        int id = /*[*/++last_/*]*/;
        return id * 10;
    }

  private:
    static int last_;
};

int Registry::last_ = 0;

int main() { return Registry::allocate() == 10 && Registry::allocate() == 20 ? 0 : 1; }
