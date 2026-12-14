enum Level { Low, High };

namespace audio {
enum Level { Quiet = 5 };

static int raised(::Level level) {
    return level + 1;
}

int louder(::Level level) { return raised(level); }
} // namespace audio

int main() { return audio::louder(High) == 2 ? 0 : 1; }
