//#########################
//Pekka Kana 2
//Copyright (c) 2003 Janne Kivilahti
//#########################
#pragma once

#include <vector>

/**
 * @brief
 * A key press that acts on the game.
 * OTHER is any other key: during game over or level clear, any key shortens the wait before leaving.
 */
enum class GameAction {
    OPEN_GIFT,
    PAUSE,
    SUICIDE,
    CYCLE_GIFTS,
    OTHER
};

/**
 * @brief
 * Everything the gameplay reads from the player's devices during one frame.
 * Read once per frame, so that recording these values is enough to replay a game.
 * The sources are kept apart (bindings, touchscreen, joystick axes) because the
 * gameplay combines them differently from one check to the next.
 */
class PlayerControls {
public:
    static PlayerControls read();

    // Keyboard and joystick button bindings, held this frame
    bool left = false;
    bool right = false;
    bool up = false;
    bool down = false;
    bool walkSlow = false;
    bool attack1 = false;
    bool attack2 = false;

    // Touchscreen
    int touchPad = 2;
    bool touchUp = false;
    bool touchDown = false;
    bool touchEgg = false;
    bool touchDoodle = false;
    bool touchGift = false;
    bool touchTab = false;

    // Joystick axes, -1 to 1
    float axisX = 0.f;
    float axisY = 0.f;

    // Key presses since the previous frame, in the order they arrived
    std::vector<GameAction> actions;
};
