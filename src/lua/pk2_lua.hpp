//#########################
//Pekka Kana 2
//Copyright (c) 2003 Janne Kivilahti
//#########################

/**
 * @brief
 * Lua utils by SaturninTheAlien
 */

#pragma once

#include "3rd_party/sol.hpp"
#include "engine/PFile.hpp"
#include "engine/types.hpp"



class EpisodeClass;

namespace PK2lua{

/**
 * @brief
 * random_seed seeds the script's math.random, so scripted levels replay like the rest of the game.
 */
sol::state* CreateGameLuaVM(const std::string& main_lua_script, u32 random_seed);
void DestroyGameLuaVM(sol::state *& lua);
void UpdateLua();

}
