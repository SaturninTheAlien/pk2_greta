//#########################
//Pekka Kana 2
//Copyright (c) 2003 Janne Kivilahti
//#########################
#pragma once

#include "engine/types.hpp"

#include <random>

namespace PRandom {

/**
 * @brief
 * Seedable random number generator.
 *
 * Built on the raw std::mt19937 output, which the C++ standard defines bit for bit.
 * The same seed therefore gives the same numbers with every compiler and standard library,
 * unlike rand() (its algorithm and RAND_MAX differ between Windows, Linux and Android)
 * and std::uniform_int_distribution (implementation-defined).
 */
class Generator {
public:
    explicit Generator(u32 seed = 0);

    void setSeed(u32 seed);
    u32 getSeed() const;

    /**
     * @brief
     * Numbers drawn since the last setSeed(). Two runs that drew a different count have diverged.
     */
    u64 getCalls() const;

    /**
     * @brief
     * Uniform in [0, 2^32).
     */
    u32 next();

    /**
     * @brief
     * Replacement for rand() % n: uniform in [0, |n|), so a negative n behaves as it did with rand().
     * Returns 0 for n == 0 instead of dividing by zero.
     */
    int randomInt(int n);

    /**
     * @brief
     * randomInt(n) - randomInt(n), with the first roll drawn first. Written as one expression, C++ leaves
     * the order of the two draws to the compiler, and compilers differ, so replays would too.
     */
    int randomSpread(int n);

    /**
     * @brief
     * Uniform in [0, 1], like double(rand()) / RAND_MAX.
     */
    double randomUnit();

private:
    std::mt19937 engine;
    u32 seed = 0;
    u64 calls = 0;
};

/**
 * @brief
 * Rolls that can change the game state: sprites, the camera (it decides which sprites are active),
 * the start position and the level file. Seeded at every level start, so the same seed and the same
 * input replay the same game.
 */
extern Generator gameplay_rng;

/**
 * @brief
 * Rolls that only change what is drawn or heard: particles, effects, sound pitch, menus.
 * Kept apart so that settings such as the volume or the screen size cannot change the gameplay rolls.
 */
extern Generator cosmetic_rng;

/**
 * @brief
 * A non-reproducible seed, for when the player has not chosen one.
 */
u32 makeSeed();

}
