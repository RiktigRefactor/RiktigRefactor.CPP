template <class T, int Length>
struct Row {
    T items[Length];
};

static int sum(Row<int, 3> &row) {
    return row.items[0] + row.items[1] + row.items[2];
}

int total() {
    constexpr int length = 3;
    Row<int, length> row{1, 2, 3};
    int result = sum(row);
    return result;
}

int main() { return total() == 6 ? 0 : 1; }
