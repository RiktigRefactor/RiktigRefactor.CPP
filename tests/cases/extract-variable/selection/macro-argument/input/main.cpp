#define CHECK(condition) ((condition) ? 0 : 1)

int main() {
    int a = 1;
    return CHECK(/*[*/a + 1/*]*/ == 2);
}
