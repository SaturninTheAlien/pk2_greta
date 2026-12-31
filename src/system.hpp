//#########################
//Pekka Kana 2
//Copyright (c) 2003 Janne Kivilahti
//#########################
#pragma once

/**
 * TODO
 * Completely redesign this file and system.cpp
 */


#include "engine/PFile.hpp"
#include "engine/types.hpp"
#include <optional>
#include <string>

extern int screen_width;
extern int screen_height;

//extern char id_code[8];

extern int global_gfx_texture;
extern int global_gfx_texture2;
extern int default_palette;


//extern int bg_screen;
//extern bool mouse_hidden;

// cos of 2i degrees, times 33; fixed values, see system.cpp
extern double cos_table[360];

#define cos_table(i) cos_table[((int)(i) % 360 + 360) % 360]
// sin x = cos(x - 90 degrees), and 90 degrees is 45 entries
#define sin_table(i) cos_table((int)(i) - 45)

extern int degree;
extern int degree_temp;

extern bool test_level;
extern bool dev_mode;

// Seed for every level started in this session (set by the replay test); a fresh random seed per level when empty
extern std::optional<u32> level_seed;

extern float fps;
extern bool show_fps;



#define FADE_FAST   0.05
#define FADE_NORMAL 0.02
#define FADE_SLOW   0.01

void Fade_in(float speed);
void Fade_out(float speed);
float Screen_Alpha();
bool Is_Fading();
void Update_Colors();

void StartLightningEffect();


//int Clicked();

void Draw_Cursor(int x, int y);

int Set_Screen_Size(int w, int h);
int Set_Screen_Mode(int mode);