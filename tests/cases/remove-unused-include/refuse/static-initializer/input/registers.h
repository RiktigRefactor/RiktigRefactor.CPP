#pragma once

void register_one();

namespace {
struct Registration {
    Registration() {
        register_one();
    }
} registration;
} // namespace
