//#########################
//Pekka Kana 2
//Copyright (c) 2003 Janne Kivilahti
//#########################
#include "game/player_controls.hpp"

#include "settings/settings.hpp"
#include "gfx/touchscreen.hpp"

PlayerControls PlayerControls::read() {
    PlayerControls controls;

    InputSettingsMulti input = Settings.getInput();
    controls.left = input.left.isPressed();
    controls.right = input.right.isPressed();
    controls.up = input.up.isPressed();
    controls.down = input.down.isPressed();
    controls.walkSlow = input.walk_slow.isPressed();
    controls.attack1 = input.attack1.isPressed();
    controls.attack2 = input.attack2.isPressed();

    controls.touchPad = TouchScreenControls.pad_button;
    controls.touchUp = TouchScreenControls.up;
    controls.touchDown = TouchScreenControls.down;
    controls.touchEgg = TouchScreenControls.egg;
    controls.touchDoodle = TouchScreenControls.doodle;
    controls.touchGift = TouchScreenControls.gift;
    controls.touchTab = TouchScreenControls.tab;

    controls.axisX = Settings.getJoystickAxis(0);
    controls.axisY = Settings.getJoystickAxis(1);

    return controls;
}
