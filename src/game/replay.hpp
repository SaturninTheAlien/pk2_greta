//#########################
//Pekka Kana 2
//Copyright (c) 2003 Janne Kivilahti
//#########################
#pragma once

#include "game/player_controls.hpp"

#include <string>

class GameClass;

/**
 * @brief
 * Records a test level (--test with --record) as its seed plus the player's controls and a
 * hash of the game state for every frame, and replays such a recording (--replay), checking
 * the state hash on every frame. A replay that differs in any value of the game state,
 * even in the last bit of a coordinate, stops at the first such frame and reports it.
 */
namespace Replay {

/**
 * @brief
 * Called while reading the command line. Return false, after printing why, if the file cannot be used.
 * startReplay also sets the level seed and gives back the level to test.
 */
bool startRecording(const std::string& path, const std::string& level);
bool startReplay(const std::string& path, std::string& level);

/**
 * @brief
 * Also write the full game state as text for every frame, to find where two runs went apart.
 */
bool setStateLog(const std::string& path);

bool isReplaying();

/**
 * @brief
 * Replaying: put the recorded gameplay settings in place of the local ones (settings file and config.txt).
 * Called once the local settings have been read.
 */
void applyRecordedSettings();

/**
 * @brief
 * Replaying: the game area is the recorded size, whatever the local filter or screen asks for.
 */
void overrideGameArea(int& width, int& height);

/**
 * @brief
 * From GameClass::update: the recorded controls for this frame when replaying,
 * and the controls to store when recording.
 */
PlayerControls nextControls();
void recordControls(const PlayerControls& controls);

/**
 * @brief
 * From the game loop, after the frame has been updated and drawn.
 */
void endFrame(GameClass& game);

/**
 * @brief
 * After the game loop: reports the result and returns the exit code
 * (0 recorded or replayed identically, 1 the replay diverged, 2 the recording could not be replayed).
 */
int finish();

}
