//#########################
//Pekka Kana 2
//Copyright (c) 2003 Janne Kivilahti
//#########################
#include "game/replay.hpp"

#include "game/game.hpp"
#include "game/state_hash.hpp"
#include "engine/Piste.hpp"
#include "engine/PLog.hpp"
#include "settings/settings.hpp"
#include "system.hpp"

#include <cinttypes>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <sstream>
#include <vector>

namespace Replay {

namespace {

// The recording's version is the version of the state walk its hashes were made with (STATE_WALK_VERSION)
const char* const FORMAT_PREFIX = "PK2 replay ";
const int OLDEST_VERSION = 1;

enum class Mode {
    NONE,
    RECORD,
    REPLAY
};

struct Frame {
    PlayerControls controls;
    u64 hash = 0;
};

// The settings that change gameplay: the screen size moves the window in which sprites are active,
// double speed skips every other draw (sprites animate while drawn), touchscreen mode enables the touch gift buttons.
struct GameplaySettings {
    int screenWidth = 0;
    int screenHeight = 0;
    bool doubleSpeed = false;
    bool touchscreen = false;

    static GameplaySettings current() {
        GameplaySettings s;
        s.screenWidth = screen_width;
        s.screenHeight = screen_height;
        s.doubleSpeed = Settings.double_speed;
        s.touchscreen = Settings.touchscreen_mode;
        return s;
    }

    bool operator==(const GameplaySettings& o) const {
        return screenWidth == o.screenWidth && screenHeight == o.screenHeight &&
            doubleSpeed == o.doubleSpeed && touchscreen == o.touchscreen;
    }
};

Mode mode = Mode::NONE;
std::string filePath;
std::string levelPath;
FILE* stateLog = nullptr;

// Recording
FILE* output = nullptr;
PlayerControls frameControls;
std::size_t recordedFrames = 0;

// Replaying
std::vector<Frame> frames;
GameplaySettings recordedSettings;
int recordedVersion = STATE_WALK_VERSION;
std::size_t currentFrame = 0;
bool settingsChecked = false;
bool diverged = false;
bool failed = false;
u64 divergedHash = 0;

std::string encodeControls(const PlayerControls& c) {
    char buffer[160];
    std::snprintf(buffer, sizeof(buffer), "%d%d%d%d%d%d%d %d %d%d%d%d%d%d %a %a ",
        c.left, c.right, c.up, c.down, c.walkSlow, c.attack1, c.attack2,
        c.touchPad, c.touchUp, c.touchDown, c.touchEgg, c.touchDoodle, c.touchGift, c.touchTab,
        static_cast<double>(c.axisX), static_cast<double>(c.axisY));

    std::string text = buffer;
    if (c.actions.empty()) {
        text += '-';
    }
    for (GameAction action : c.actions) {
        text += static_cast<char>('0' + static_cast<int>(action));
    }
    return text;
}

bool decodeFrame(const std::string& line, Frame& frame) {
    std::istringstream in(line);
    std::string tag, held, touch, axisX, axisY, actions, hash;
    PlayerControls& c = frame.controls;

    in >> tag >> held >> c.touchPad >> touch >> axisX >> axisY >> actions >> hash;
    if (!in || tag != "F" || held.size() != 7 || touch.size() != 6) {
        return false;
    }

    bool* heldFlags[] = {&c.left, &c.right, &c.up, &c.down, &c.walkSlow, &c.attack1, &c.attack2};
    for (std::size_t i = 0; i < held.size(); ++i) {
        *heldFlags[i] = held[i] == '1';
    }
    bool* touchFlags[] = {&c.touchUp, &c.touchDown, &c.touchEgg, &c.touchDoodle, &c.touchGift, &c.touchTab};
    for (std::size_t i = 0; i < touch.size(); ++i) {
        *touchFlags[i] = touch[i] == '1';
    }

    c.axisX = static_cast<float>(std::strtod(axisX.c_str(), nullptr));
    c.axisY = static_cast<float>(std::strtod(axisY.c_str(), nullptr));

    if (actions != "-") {
        for (char a : actions) {
            if (a < '0' || a > '0' + static_cast<int>(GameAction::OTHER)) {
                return false;
            }
            c.actions.push_back(static_cast<GameAction>(a - '0'));
        }
    }

    frame.hash = std::strtoull(hash.c_str(), nullptr, 16);
    return true;
}

u64 hashState(GameClass& game) {
    StateHasher hasher;
    game.visitState(hasher, recordedVersion);
    return hasher.getHash();
}

void writeHeader(const GameClass& game) {
    GameplaySettings s = GameplaySettings::current();
    std::fprintf(output, "%s%d\nlevel %s\nseed %u\nscreen %d %d\ndouble_speed %d\ntouchscreen %d\n",
        FORMAT_PREFIX, STATE_WALK_VERSION, levelPath.c_str(), game.seed, s.screenWidth, s.screenHeight, s.doubleSpeed, s.touchscreen);
}

void fail(const std::string& reason) {
    failed = true;
    PLog::Write(PLog::ERR, "Replay", "%s", reason.c_str());
    std::printf("Replay failed: %s\n", reason.c_str());
    Piste::stop();
}

}

bool startRecording(const std::string& path, const std::string& level) {
    output = std::fopen(path.c_str(), "w");
    if (output == nullptr) {
        std::printf("Cannot write the recording \"%s\"\n", path.c_str());
        return false;
    }
    mode = Mode::RECORD;
    filePath = path;
    levelPath = level;
    return true;
}

bool startReplay(const std::string& path, std::string& level) {
    std::ifstream in(path);
    if (!in) {
        std::printf("Cannot read the recording \"%s\"\n", path.c_str());
        return false;
    }

    std::string line;
    std::getline(in, line);
    if (line.rfind(FORMAT_PREFIX, 0) != 0) {
        std::printf("\"%s\" is not a PK2 recording\n", path.c_str());
        return false;
    }
    int version = std::atoi(line.c_str() + std::char_traits<char>::length(FORMAT_PREFIX));
    if (version < OLDEST_VERSION || version > STATE_WALK_VERSION) {
        std::printf("\"%s\" is a version %d recording; this build replays versions %d to %d\n",
            path.c_str(), version, OLDEST_VERSION, STATE_WALK_VERSION);
        return false;
    }
    recordedVersion = version;

    bool haveSeed = false;
    while (std::getline(in, line)) {
        if (line.rfind("F ", 0) == 0) {
            Frame frame;
            if (!decodeFrame(line, frame)) {
                std::printf("Bad frame %zu in \"%s\": %s\n", frames.size(), path.c_str(), line.c_str());
                return false;
            }
            frames.push_back(frame);
            continue;
        }

        std::istringstream fields(line);
        std::string key;
        fields >> key;
        if (key == "level") {
            std::getline(fields >> std::ws, level);
        }
        else if (key == "seed") {
            u32 seed = 0;
            fields >> seed;
            level_seed = seed;
            haveSeed = true;
        }
        else if (key == "screen") {
            fields >> recordedSettings.screenWidth >> recordedSettings.screenHeight;
        }
        else if (key == "double_speed") {
            fields >> recordedSettings.doubleSpeed;
        }
        else if (key == "touchscreen") {
            fields >> recordedSettings.touchscreen;
        }
    }

    if (level.empty() || !haveSeed || frames.empty()) {
        std::printf("\"%s\" has no level, seed or frames\n", path.c_str());
        return false;
    }

    mode = Mode::REPLAY;
    filePath = path;
    levelPath = level;
    return true;
}

bool setStateLog(const std::string& path) {
    stateLog = std::fopen(path.c_str(), "w");
    if (stateLog == nullptr) {
        std::printf("Cannot write the state log \"%s\"\n", path.c_str());
        return false;
    }
    return true;
}

bool isReplaying() {
    return mode == Mode::REPLAY;
}

PlayerControls nextControls() {
    if (!settingsChecked) {
        settingsChecked = true;
        if (!(GameplaySettings::current() == recordedSettings)) {
            fail("the screen size, double speed or touchscreen setting differs from the recording's");
        }
    }

    if (currentFrame < frames.size()) {
        return frames[currentFrame].controls;
    }
    return PlayerControls();
}

void recordControls(const PlayerControls& controls) {
    frameControls = controls;
}

void endFrame(GameClass& game) {
    if (mode == Mode::NONE && stateLog == nullptr) {
        return;
    }

    u64 hash = hashState(game);

    if (stateLog != nullptr) {
        StateWriter writer(stateLog);
        std::fprintf(stateLog, "\nframe %zu hash %016" PRIx64, mode == Mode::RECORD ? recordedFrames : currentFrame, hash);
        game.visitState(writer, recordedVersion);
        std::fprintf(stateLog, "\n");
    }

    if (mode == Mode::RECORD) {
        if (recordedFrames == 0) {
            writeHeader(game);
        }
        std::fprintf(output, "F %s %016" PRIx64 "\n", encodeControls(frameControls).c_str(), hash);
        // A session that is killed instead of closed keeps every frame up to then
        std::fflush(output);
        ++recordedFrames;
    }
    else if (mode == Mode::REPLAY && !failed && !diverged) {
        if (hash != frames[currentFrame].hash) {
            diverged = true;
            divergedHash = hash;
            Piste::stop();
            return;
        }

        ++currentFrame;
        if (currentFrame == frames.size()) {
            Piste::stop();
        }
    }
}

int finish() {
    if (stateLog != nullptr) {
        std::fclose(stateLog);
        stateLog = nullptr;
    }

    if (mode == Mode::RECORD) {
        std::fclose(output);
        output = nullptr;
        PLog::Write(PLog::INFO, "Replay", "Recorded %zu frames to %s", recordedFrames, filePath.c_str());
        std::printf("Recorded %zu frames to %s\n", recordedFrames, filePath.c_str());
        return 0;
    }

    if (mode != Mode::REPLAY) {
        return 0;
    }

    if (failed) {
        return 2;
    }

    if (diverged) {
        std::printf("Replay diverged at frame %zu of %zu: state hash %016" PRIx64 ", recorded %016" PRIx64 "\n",
            currentFrame, frames.size(), divergedHash, frames[currentFrame].hash);
        PLog::Write(PLog::ERR, "Replay", "Diverged at frame %zu", currentFrame);
        return 1;
    }

    if (currentFrame < frames.size()) {
        std::printf("Replay ended at frame %zu, the recording has %zu frames\n", currentFrame, frames.size());
        PLog::Write(PLog::ERR, "Replay", "Ended at frame %zu of %zu", currentFrame, frames.size());
        return 1;
    }

    std::printf("Replay matched all %zu frames\n", frames.size());
    PLog::Write(PLog::INFO, "Replay", "Matched all %zu frames", frames.size());
    return 0;
}

}
