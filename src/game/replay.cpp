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
#include "settings/config_txt.hpp"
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

/**
 * Every setting that changes how the game plays, so that a replay depends only on the recording and not on
 * the machine, its settings file or its config.txt:
 * - the game area size: it places the camera and so decides which sprites are active
 *   (the graphics filter chooses it: CRT is 640x480, the others 800x480);
 * - double speed: every other frame is not drawn, and sprites animate only when drawn;
 * - touchscreen mode: enables the touchscreen gift buttons;
 * - config.txt's hardcore_mode, silent_suicide and deadLevelFinish.
 * Replays apply the recorded values instead of the local ones.
 */
struct LogicalSettings {
    int screenWidth = 800;
    int screenHeight = 480;
    bool doubleSpeed = false;
    bool touchscreen = false;
    bool hardcore = false;
    bool silentSuicide = false;
    bool deadLevelFinish = false;

    // Recordings made before the config.txt options were recorded do not state them: keep the local ones
    bool hasConfig = false;

    static LogicalSettings current() {
        LogicalSettings s;
        s.screenWidth = screen_width;
        s.screenHeight = screen_height;
        s.doubleSpeed = Settings.double_speed;
        s.touchscreen = Settings.touchscreen_mode;
        s.hardcore = config_txt.hardcore_mode;
        s.silentSuicide = config_txt.silent_suicide;
        s.deadLevelFinish = config_txt.deadLevelFinish;
        s.hasConfig = true;
        return s;
    }

    // One "key value" line per setting; with previous given, only the settings that changed
    void write(FILE* file, const LogicalSettings* previous) const {
        if (!previous || previous->screenWidth != this->screenWidth || previous->screenHeight != this->screenHeight)
            std::fprintf(file, "screen %d %d\n", this->screenWidth, this->screenHeight);
        if (!previous || previous->doubleSpeed != this->doubleSpeed)
            std::fprintf(file, "double_speed %d\n", this->doubleSpeed);
        if (!previous || previous->touchscreen != this->touchscreen)
            std::fprintf(file, "touchscreen %d\n", this->touchscreen);
        if (!previous || previous->hardcore != this->hardcore)
            std::fprintf(file, "hardcore_mode %d\n", this->hardcore);
        if (!previous || previous->silentSuicide != this->silentSuicide)
            std::fprintf(file, "silent_suicide %d\n", this->silentSuicide);
        if (!previous || previous->deadLevelFinish != this->deadLevelFinish)
            std::fprintf(file, "dead_level_finish %d\n", this->deadLevelFinish);
    }

    // Returns false if key is not a setting
    bool read(const std::string& key, std::istream& value) {
        if (key == "screen") value >> this->screenWidth >> this->screenHeight;
        else if (key == "double_speed") value >> this->doubleSpeed;
        else if (key == "touchscreen") value >> this->touchscreen;
        else if (key == "hardcore_mode") { value >> this->hardcore; this->hasConfig = true; }
        else if (key == "silent_suicide") { value >> this->silentSuicide; this->hasConfig = true; }
        else if (key == "dead_level_finish") { value >> this->deadLevelFinish; this->hasConfig = true; }
        else return false;
        return true;
    }

    bool operator!=(const LogicalSettings& o) const {
        return screenWidth != o.screenWidth || screenHeight != o.screenHeight || doubleSpeed != o.doubleSpeed ||
            touchscreen != o.touchscreen || hardcore != o.hardcore || silentSuicide != o.silentSuicide ||
            deadLevelFinish != o.deadLevelFinish;
    }
};

struct Frame {
    PlayerControls controls;
    u64 hash = 0;

    // Settings changed during the recording take effect from this frame
    bool settingsChange = false;
    LogicalSettings settings;
};

Mode mode = Mode::NONE;
std::string filePath;
std::string levelPath;
FILE* stateLog = nullptr;

// Recording
FILE* output = nullptr;
PlayerControls frameControls;
LogicalSettings frameSettings;
LogicalSettings writtenSettings;
std::size_t recordedFrames = 0;

// Replaying
std::vector<Frame> frames;
LogicalSettings replaySettings;  // in effect at the current frame
int recordedVersion = STATE_WALK_VERSION;
std::size_t currentFrame = 0;
bool diverged = false;
bool failed = false;
u64 divergedHash = 0;

// Lua's table order and maths functions differ between runs and platforms, so a level with scripts may diverge
bool luaChecked = false;
bool luaScripts = false;

const char* luaNote() {
    return luaScripts ? " (the level runs Lua scripts)" : "";
}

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
    std::fprintf(output, "%s%d\nlevel %s\nseed %u\n", FORMAT_PREFIX, STATE_WALK_VERSION, levelPath.c_str(), game.seed);
    frameSettings.write(output, nullptr);
    writtenSettings = frameSettings;
}

void applySettings(const LogicalSettings& s) {
    bool resize = s.screenWidth != screen_width || s.screenHeight != screen_height;
    replaySettings = s;

    Settings.double_speed = s.doubleSpeed;
    Settings.touchscreen_mode = s.touchscreen;
    if (s.hasConfig) {
        config_txt.hardcore_mode = s.hardcore;
        config_txt.silent_suicide = s.silentSuicide;
        config_txt.deadLevelFinish = s.deadLevelFinish;
    }
    else {
        PLog::Write(PLog::WARN, "Replay", "The recording does not state the config.txt gameplay options; using the local ones");
    }

    if (resize) {
        Set_Screen_Size(s.screenWidth, s.screenHeight);  // overrideGameArea keeps the recorded size
    }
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
    // Settings lines before the first frame are the starting settings; later ones change them from the next frame
    LogicalSettings settings;
    bool settingsChanged = false;
    while (std::getline(in, line)) {
        if (line.rfind("F ", 0) == 0) {
            Frame frame;
            if (!decodeFrame(line, frame)) {
                std::printf("Bad frame %zu in \"%s\": %s\n", frames.size(), path.c_str(), line.c_str());
                return false;
            }
            if (frames.empty()) {
                replaySettings = settings;
            }
            else if (settingsChanged) {
                frame.settingsChange = true;
                frame.settings = settings;
            }
            settingsChanged = false;
            frames.push_back(frame);
            continue;
        }

        std::istringstream fields(line);
        std::string key;
        fields >> key;
        if (settings.read(key, fields)) {
            settingsChanged = true;
        }
        else if (key == "level") {
            std::getline(fields >> std::ws, level);
        }
        else if (key == "seed") {
            u32 seed = 0;
            fields >> seed;
            level_seed = seed;
            haveSeed = true;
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

void applyRecordedSettings() {
    if (mode != Mode::REPLAY) {
        return;
    }
    // Before the window and the game area exist: Set_Screen_Size will pick the size up through overrideGameArea
    screen_width = replaySettings.screenWidth;
    screen_height = replaySettings.screenHeight;
    applySettings(replaySettings);
}

void overrideGameArea(int& width, int& height) {
    if (mode == Mode::REPLAY) {
        width = replaySettings.screenWidth;
        height = replaySettings.screenHeight;
    }
}

PlayerControls nextControls() {
    if (currentFrame < frames.size()) {
        const Frame& frame = frames[currentFrame];
        if (frame.settingsChange) {
            applySettings(frame.settings);
        }
        return frame.controls;
    }
    return PlayerControls();
}

void recordControls(const PlayerControls& controls) {
    frameControls = controls;
    frameSettings = LogicalSettings::current();
}

void endFrame(GameClass& game) {
    if (mode == Mode::NONE && stateLog == nullptr) {
        return;
    }

    if (mode != Mode::NONE && !luaChecked) {
        luaChecked = true;
        luaScripts = game.lua != nullptr;
        if (luaScripts) {
            std::printf("This level runs Lua scripts, which are not deterministic: replays of it may diverge\n");
            PLog::Write(PLog::WARN, "Replay", "This level runs Lua scripts, which are not deterministic: replays of it may diverge");
        }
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
        else if (frameSettings != writtenSettings) {
            frameSettings.write(output, &writtenSettings);
            writtenSettings = frameSettings;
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
        PLog::Write(PLog::INFO, "Replay", "Recorded %zu frames to %s%s", recordedFrames, filePath.c_str(), luaNote());
        std::printf("Recorded %zu frames to %s%s\n", recordedFrames, filePath.c_str(), luaNote());
        return 0;
    }

    if (mode != Mode::REPLAY) {
        return 0;
    }

    if (failed) {
        return 2;
    }

    if (diverged) {
        std::printf("Replay diverged at frame %zu of %zu: state hash %016" PRIx64 ", recorded %016" PRIx64 "%s\n",
            currentFrame, frames.size(), divergedHash, frames[currentFrame].hash, luaNote());
        PLog::Write(PLog::ERR, "Replay", "Diverged at frame %zu of %zu%s", currentFrame, frames.size(), luaNote());
        return 1;
    }

    if (currentFrame < frames.size()) {
        std::printf("Replay ended at frame %zu, the recording has %zu frames%s\n", currentFrame, frames.size(), luaNote());
        PLog::Write(PLog::ERR, "Replay", "Ended at frame %zu of %zu%s", currentFrame, frames.size(), luaNote());
        return 1;
    }

    std::printf("Replay matched all %zu frames%s\n", frames.size(), luaNote());
    PLog::Write(PLog::INFO, "Replay", "Matched all %zu frames%s", frames.size(), luaNote());
    return 0;
}

}
