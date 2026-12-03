struct State {
    bool ready;
};

int visits = 0;
int hits = 0;

void run(const State &state) {
    visits += 1;
    /*|*/if (state.ready) {
        hits += 1;
        hits += 10;
    }
}

int main() {
    run(State{true});
    run(State{false});
    return visits == 2 && hits == 11 ? 0 : 1;
}
