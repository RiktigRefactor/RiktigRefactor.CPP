int ticks = 0;

int tick() {
    return ++ticks;
}

int main() {
    int /*|*/earlier = tick();
    return tick() * 10 + earlier == 21 ? 0 : 1;
}
