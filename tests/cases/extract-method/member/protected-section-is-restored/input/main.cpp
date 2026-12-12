class Cart {
  protected:
    int n = 2;
    int twice() const {
        int r = /*[*/n * 2/*]*/;
        return r;
    }

  public:
    int total() const { return twice(); }
};

int main() { Cart c; return c.total() == 4 ? 0 : 1; }
