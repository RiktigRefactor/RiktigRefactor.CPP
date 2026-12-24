struct Shop {
    int guests = 3;
    int /*|*/size() const { return guests; }
};

int main() { return Shop().size() == 3 ? 0 : 1; }
