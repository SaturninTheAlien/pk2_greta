//#########################
//Pekka Kana 2
//Copyright (c) 2003 Janne Kivilahti
//#########################
#include "engine/PRandom.hpp"

#include <ctime>

namespace PRandom {

Generator gameplay_rng;
Generator cosmetic_rng;

Generator::Generator(u32 seed) : engine(seed), seed(seed) {
}

void Generator::setSeed(u32 seed) {
    this->seed = seed;
    this->calls = 0;
    this->engine.seed(seed);
}

u32 Generator::getSeed() const {
    return this->seed;
}

u64 Generator::getCalls() const {
    return this->calls;
}

u32 Generator::next() {
    ++this->calls;
    // std::mt19937::result_type may be wider than 32 bits, but its values always fit in 32.
    return static_cast<u32>(this->engine());
}

int Generator::randomInt(int n) {
    if (n == 0) {
        return 0;
    }

    u32 range = n < 0 ? 0u - static_cast<u32>(n) : static_cast<u32>(n);
    return static_cast<int>(this->next() % range);
}

int Generator::randomSpread(int n) {
    int first = this->randomInt(n);
    int second = this->randomInt(n);
    return first - second;
}

double Generator::randomUnit() {
    return static_cast<double>(this->next()) / 4294967295.0;
}

u32 makeSeed() {
    // random_device can be deterministic on some platforms (older MinGW), so mix in the clock.
    std::random_device device;
    return device() ^ static_cast<u32>(std::time(nullptr));
}

}
