#pragma once

void note_cleanup();

namespace {
struct Cleanup {
    ~Cleanup() {
        note_cleanup();
    }
} cleanup;
} // namespace
