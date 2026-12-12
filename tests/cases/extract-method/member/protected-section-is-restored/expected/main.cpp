class Cart {
  protected:
    int n = 2;
  private:
    int doubled() const {
        return n * 2;
    }

  protected:
    int twice() const {
        int r = doubled();
        return r;
    }

  public:
    int total() const { return twice(); }
};

int main() { Cart c; return c.total() == 4 ? 0 : 1; }
