enum Level { Low, High };

namespace audio {
enum Level { Quiet = 5 };

int louder(::Level level) { return /*[*/level + 1/*]*/; }
} // namespace audio

int main() { return audio::louder(High) == 2 ? 0 : 1; }
