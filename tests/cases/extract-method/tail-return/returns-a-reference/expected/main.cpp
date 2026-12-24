int cells[3] = {1, 2, 3};

static int &extracted(int index) {
    if (index < 0) {
        return cells[0];
    }
    return (cells[index]);
}

int &cell(int index) {
    return extracted(index);
}

int main() {
    cell(2) = 9;
    return cells[2] == 9 && &cell(-1) == &cells[0] ? 0 : 1;
}
