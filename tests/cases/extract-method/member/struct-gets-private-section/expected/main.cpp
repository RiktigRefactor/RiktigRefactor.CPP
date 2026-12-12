struct Timer {
    int ticks = 6;
    int seconds(int rate) const;
private:
    int wholeSeconds(int rate) const;
};

int Timer::wholeSeconds(int rate) const {
    return ticks / rate;
}

int Timer::seconds(int rate) const {
    int whole = wholeSeconds(rate);
    return whole;
}

int main() {
    Timer timer;
    return timer.seconds(2) == 3 ? 0 : 1;
}
