static int registered = 0;

void register_one() {
    ++registered;
}

int registered_count() {
    return registered;
}
