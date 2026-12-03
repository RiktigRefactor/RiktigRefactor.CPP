#include <coroutine>

int hits = 0;

struct Task {
    struct promise_type {
        Task get_return_object() { return {}; }
        std::suspend_never initial_suspend() { return {}; }
        std::suspend_never final_suspend() noexcept { return {}; }
        void return_void() {}
        void unhandled_exception() {}
    };
};

Task run(bool enabled) {
    hits += 1;
    /*|*/if (enabled) {
        co_await std::suspend_never{};
        hits += 10;
    }
}

int main() {
    run(true);
    run(false);
    return hits == 12 ? 0 : 1;
}
