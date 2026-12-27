//#########################
//Pekka Kana 2
//Copyright (c) 2003 Janne Kivilahti
//#########################
#pragma once

#include "engine/types.hpp"

#include <cstdio>
#include <string>

/**
 * @brief
 * Version of the walk in GameClass::visitState. Raise it when the walk changes, and keep the older
 * versions' walks (skip what they did not cover), so recordings made with older builds stay checkable.
 * 1: first walk. 2: adds the touch-button and double-speed flags, the screen fade and the Game of Life.
 */
const int STATE_WALK_VERSION = 2;

/**
 * @brief
 * Receives every value that makes up the game state, see GameClass::visitState.
 * The same walk feeds the per-frame hash of a replay and the readable dump used to find
 * where two runs went apart, so the two can never cover different fields.
 */
class StateVisitor {
public:
    virtual ~StateVisitor() = default;

    virtual void integer(const char* name, s64 value) = 0;
    virtual void real(const char* name, double value) = 0;
    virtual void text(const char* name, const std::string& value) = 0;
    virtual void bytes(const char* name, const u8* data, std::size_t size) = 0;

    // Starts a group of values, such as one sprite
    virtual void begin(const char* name, s64 index) = 0;
};

/**
 * @brief
 * 64-bit FNV-1a over the exact bits of every value: any difference, even in the last bit of a double, changes it.
 */
class StateHasher : public StateVisitor {
public:
    void integer(const char* name, s64 value) override;
    void real(const char* name, double value) override;
    void text(const char* name, const std::string& value) override;
    void bytes(const char* name, const u8* data, std::size_t size) override;
    void begin(const char* name, s64 index) override;

    u64 getHash() const;

private:
    void add(const void* data, std::size_t size);

    u64 hash = 14695981039346656037ull;
};

/**
 * @brief
 * Writes the state as text, one group per line, for comparing two runs with a diff tool.
 * Doubles are written as their raw 64 bits (#hex), identical on every platform, so last-bit differences show.
 */
class StateWriter : public StateVisitor {
public:
    explicit StateWriter(FILE* file);

    void integer(const char* name, s64 value) override;
    void real(const char* name, double value) override;
    void text(const char* name, const std::string& value) override;
    void bytes(const char* name, const u8* data, std::size_t size) override;
    void begin(const char* name, s64 index) override;

private:
    FILE* file = nullptr;
};
