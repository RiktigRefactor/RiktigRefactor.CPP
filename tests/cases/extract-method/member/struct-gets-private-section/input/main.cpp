struct Timer {
    int ticks = 6;
    int seconds(int rate) const;
};

int Timer::seconds(int rate) const {
    int whole = /*[*/ticks / rate/*]*/;
    return whole;
}

int main() {
    Timer timer;
    return timer.seconds(2) == 3 ? 0 : 1;
}
