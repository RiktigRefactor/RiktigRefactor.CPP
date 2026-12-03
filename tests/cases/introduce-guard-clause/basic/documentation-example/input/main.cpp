int sent = 0;

void ship(bool paid) {
    sent += 1;
    /*|*/if (paid) {
        sent += 10;
        sent += 100;
    }
}

int main() {
    ship(false);
    ship(true);
    return sent == 112 ? 0 : 1;
}
