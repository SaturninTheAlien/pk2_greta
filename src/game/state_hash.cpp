//#########################
//Pekka Kana 2
//Copyright (c) 2003 Janne Kivilahti
//#########################
#include "game/state_hash.hpp"

#include <cinttypes>
#include <cstring>

void StateHasher::add(const void* data, std::size_t size) {
    const u8* bytes = static_cast<const u8*>(data);
    for (std::size_t i = 0; i < size; ++i) {
        this->hash ^= bytes[i];
        this->hash *= 1099511628211ull;
    }
}

void StateHasher::integer(const char*, s64 value) {
    this->add(&value, sizeof(value));
}

void StateHasher::real(const char*, double value) {
    u64 bits = 0;
    std::memcpy(&bits, &value, sizeof(bits));
    this->add(&bits, sizeof(bits));
}

void StateHasher::text(const char*, const std::string& value) {
    u64 size = value.size();
    this->add(&size, sizeof(size));
    this->add(value.data(), value.size());
}

void StateHasher::bytes(const char*, const u8* data, std::size_t size) {
    u64 size64 = size;
    this->add(&size64, sizeof(size64));
    this->add(data, size);
}

void StateHasher::begin(const char*, s64 index) {
    this->add(&index, sizeof(index));
}

u64 StateHasher::getHash() const {
    return this->hash;
}

StateWriter::StateWriter(FILE* file) : file(file) {
}

void StateWriter::integer(const char* name, s64 value) {
    std::fprintf(this->file, " %s=%" PRId64, name, value);
}

void StateWriter::real(const char* name, double value) {
    // The raw bits: printf's %a spells the same double differently from one C runtime to another
    u64 bits = 0;
    std::memcpy(&bits, &value, sizeof(bits));
    std::fprintf(this->file, " %s=#%016" PRIx64, name, bits);
}

void StateWriter::text(const char* name, const std::string& value) {
    std::fprintf(this->file, " %s=\"%s\"", name, value.c_str());
}

void StateWriter::bytes(const char* name, const u8* data, std::size_t size) {
    // Tile layers are large; their hash is enough to see which layer changed
    StateHasher hasher;
    hasher.bytes(name, data, size);
    std::fprintf(this->file, " %s=hash:%016" PRIx64, name, hasher.getHash());
}

void StateWriter::begin(const char* name, s64 index) {
    std::fprintf(this->file, "\n%s %" PRId64 ":", name, index);
}
