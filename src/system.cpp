//#########################
//Pekka Kana 2
//Copyright (c) 2003 Janne Kivilahti
//#########################
#include "system.hpp"

#include "engine/PFilesystem.hpp"

#include "engine/PLog.hpp"
#include "engine/PUtils.hpp"
#include "engine/PDraw.hpp"
#include "engine/PRender.hpp"
#include "settings/settings.hpp"
#include "game/replay.hpp"

#include <cmath>
#include <string>

// Gameplay must compute the same bits on every platform; -ffast-math lets the compiler change results
#if defined(__FAST_MATH__)
#error "Pekka Kana 2 must not be built with -ffast-math: replays would differ between builds"
#endif

int screen_width  = 800;
int screen_height = 480;

int default_palette = -1;
int global_gfx_texture = -1;
int global_gfx_texture2 = -1;

int bg_screen = -1;

/**
 * cos_table[i] = cos(M_PI*2*i/180) * 33, i = 0..359. sin_table(i) reads it 90 degrees earlier.
 *
 * Gameplay reads this (the player's jump, bobbing bonuses, moving blocks), so it must be the
 * same bits on every platform. It used to be computed at startup with the platform's cos() and
 * sin(), which differ in the last bit from one C library to another, so replays did not carry over.
 *
 * Each value is the double nearest to the exact cosine of the double M_PI*2*i/180 (computed
 * with 80-digit decimal arithmetic), multiplied by 33 in double precision.
 * Written in hexadecimal so that the compiler reads back exactly these bits.
 */

double cos_table[360] = {
    0x1.0800000000000p+5, 0x1.07d6d46427ec9p+5, 0x1.075b5e67e43fbp+5, 0x1.068dc48d01582p+5, // 0-3
    0x1.056e46f3d0c8fp+5, 0x1.03fd3f472927cp+5, 0x1.023b20a06e842p+5, 0x1.00287763ac3fbp+5, // 4-7
    0x1.fb8bd22796f5cp+4, 0x1.f628683de77a7p+4, 0x1.f0285f464be85p+4, 0x1.e98d9656489b3p+4, // 8-11
    0x1.e25a1cc777b92p+4, 0x1.da9031930ea90p+4, 0x1.d232429e89040p+4, 0x1.c942ebf9b0f10p+4, // 12-15
    0x1.bfc4f70e4168fp+4, 0x1.b5bb59c163619p+4, 0x1.ab2935874b44dp+4, 0x1.a011d669406f1p+4, // 16-19
    0x1.9478b1fe5cabbp+4, 0x1.8861665755cb8p+4, 0x1.7bcfb8dda77a3p+4, 0x1.6ec79526776aap+4, // 20-23
    0x1.614d0bb991c37p+4, 0x1.536450ccdf6cep+4, 0x1.4511baf4bb783p+4, 0x1.3659c1c990531p+4, // 24-27
    0x1.2740fc8328cfbp+4, 0x1.17cc208a24413p+4, 0x1.0800000000001p+4, 0x1.efc3107c572fep+3, // 28-31
    0x1.ceeb80993f5f7p+3, 0x1.ad838ea0e4ba8p+3, 0x1.8b95a5e5cc334p+3, 0x1.692c5b82e5c57p+3, // 32-35
    0x1.46526b0e9689ap+3, 0x1.2312b341c229ap+3, 0x1.fef06527bdeecp+2, 0x1.b71c079a46bc2p+2, // 36-39
    0x1.6ebeb51fbcf28p+2, 0x1.25eeffb420b13p+2, 0x1.b9873a0163a26p+1, 0x1.26a6be8d5a3bdp+1, // 40-43
    0x1.26d4b90479b19p+0, 0x1.2335764acfee7p-49, -0x1.26d4b90479ae5p+0, -0x1.26a6be8d5a3b3p+1, // 44-47
    -0x1.b9873a0163a1dp+1, -0x1.25eeffb420b07p+2, -0x1.6ebeb51fbcf24p+2, -0x1.b71c079a46bb5p+2, // 48-51
    -0x1.fef06527bdee8p+2, -0x1.2312b341c2298p+3, -0x1.46526b0e96898p+3, -0x1.692c5b82e5c55p+3, // 52-55
    -0x1.8b95a5e5cc336p+3, -0x1.ad838ea0e4ba4p+3, -0x1.ceeb80993f5f8p+3, -0x1.efc3107c572f8p+3, // 56-59
    -0x1.07ffffffffffep+4, -0x1.17cc208a24412p+4, -0x1.2740fc8328cfap+4, -0x1.3659c1c990530p+4, // 60-63
    -0x1.4511baf4bb783p+4, -0x1.536450ccdf6cep+4, -0x1.614d0bb991c37p+4, -0x1.6ec79526776a6p+4, // 64-67
    -0x1.7bcfb8dda77a3p+4, -0x1.8861665755cb6p+4, -0x1.9478b1fe5cabap+4, -0x1.a011d669406f0p+4, // 68-71
    -0x1.ab2935874b44cp+4, -0x1.b5bb59c163619p+4, -0x1.bfc4f70e4168fp+4, -0x1.c942ebf9b0f10p+4, // 72-75
    -0x1.d232429e8903ep+4, -0x1.da9031930ea90p+4, -0x1.e25a1cc777b91p+4, -0x1.e98d9656489b2p+4, // 76-79
    -0x1.f0285f464be84p+4, -0x1.f628683de77a7p+4, -0x1.fb8bd22796f5ap+4, -0x1.00287763ac3fbp+5, // 80-83
    -0x1.023b20a06e842p+5, -0x1.03fd3f472927cp+5, -0x1.056e46f3d0c8ep+5, -0x1.068dc48d01582p+5, // 84-87
    -0x1.075b5e67e43fbp+5, -0x1.07d6d46427ec9p+5, -0x1.0800000000000p+5, -0x1.07d6d46427ec9p+5, // 88-91
    -0x1.075b5e67e43fbp+5, -0x1.068dc48d01583p+5, -0x1.056e46f3d0c8ep+5, -0x1.03fd3f472927cp+5, // 92-95
    -0x1.023b20a06e842p+5, -0x1.00287763ac3fbp+5, -0x1.fb8bd22796f5cp+4, -0x1.f628683de77a7p+4, // 96-99
    -0x1.f0285f464be85p+4, -0x1.e98d9656489b3p+4, -0x1.e25a1cc777b94p+4, -0x1.da9031930ea91p+4, // 100-103
    -0x1.d232429e8903fp+4, -0x1.c942ebf9b0f0fp+4, -0x1.bfc4f70e41690p+4, -0x1.b5bb59c16361bp+4, // 104-107
    -0x1.ab2935874b44ep+4, -0x1.a011d669406f3p+4, -0x1.9478b1fe5cabbp+4, -0x1.8861665755cb8p+4, // 108-111
    -0x1.7bcfb8dda77a2p+4, -0x1.6ec79526776acp+4, -0x1.614d0bb991c39p+4, -0x1.536450ccdf6cfp+4, // 112-115
    -0x1.4511baf4bb781p+4, -0x1.3659c1c990532p+4, -0x1.2740fc8328cffp+4, -0x1.17cc208a24414p+4, // 116-119
    -0x1.0800000000004p+4, -0x1.efc3107c572fcp+3, -0x1.ceeb80993f5fcp+3, -0x1.ad838ea0e4ba5p+3, // 120-123
    -0x1.8b95a5e5cc33ap+3, -0x1.692c5b82e5c61p+3, -0x1.46526b0e9689dp+3, -0x1.2312b341c2295p+3, // 124-127
    -0x1.fef06527bdee8p+2, -0x1.b71c079a46bcep+2, -0x1.6ebeb51fbcf25p+2, -0x1.25eeffb420af7p+2, // 128-131
    -0x1.b9873a0163a1fp+1, -0x1.26a6be8d5a3c6p+1, -0x1.26d4b90479b6dp+0, -0x1.b4d0317037e5ap-48, // 132-135
    0x1.26d4b90479b37p+0, 0x1.26a6be8d5a3abp+1, 0x1.b9873a0163a03p+1, 0x1.25eeffb420b0bp+2, // 136-139
    0x1.6ebeb51fbcf18p+2, 0x1.b71c079a46ba1p+2, 0x1.fef06527bdedcp+2, 0x1.2312b341c229ep+3, // 140-143
    0x1.46526b0e96896p+3, 0x1.692c5b82e5c4ap+3, 0x1.8b95a5e5cc334p+3, 0x1.ad838ea0e4baep+3, // 144-147
    0x1.ceeb80993f5f6p+3, 0x1.efc3107c572f6p+3, 0x1.0800000000001p+4, 0x1.17cc208a24411p+4, // 148-151
    0x1.2740fc8328cf5p+4, 0x1.3659c1c99052fp+4, 0x1.4511baf4bb785p+4, 0x1.536450ccdf6cdp+4, // 152-155
    0x1.614d0bb991c33p+4, 0x1.6ec79526776a2p+4, 0x1.7bcfb8dda77a0p+4, 0x1.8861665755cb8p+4, // 156-159
    0x1.9478b1fe5cab9p+4, 0x1.a011d669406ecp+4, 0x1.ab2935874b44cp+4, 0x1.b5bb59c163617p+4, // 160-163
    0x1.bfc4f70e4168ap+4, 0x1.c942ebf9b0f0dp+4, 0x1.d232429e8903fp+4, 0x1.da9031930ea91p+4, // 164-167
    0x1.e25a1cc777b93p+4, 0x1.e98d9656489b2p+4, 0x1.f0285f464be85p+4, 0x1.f628683de77a7p+4, // 168-171
    0x1.fb8bd22796f5ap+4, 0x1.00287763ac3fbp+5, 0x1.023b20a06e841p+5, 0x1.03fd3f472927bp+5, // 172-175
    0x1.056e46f3d0c8ep+5, 0x1.068dc48d01582p+5, 0x1.075b5e67e43fbp+5, 0x1.07d6d46427ec9p+5, // 176-179
    0x1.0800000000000p+5, 0x1.07d6d46427ec9p+5, 0x1.075b5e67e43fbp+5, 0x1.068dc48d01583p+5, // 180-183
    0x1.056e46f3d0c8fp+5, 0x1.03fd3f472927cp+5, 0x1.023b20a06e843p+5, 0x1.00287763ac3fbp+5, // 184-187
    0x1.fb8bd22796f5bp+4, 0x1.f628683de77a8p+4, 0x1.f0285f464be84p+4, 0x1.e98d9656489b3p+4, // 188-191
    0x1.e25a1cc777b94p+4, 0x1.da9031930ea90p+4, 0x1.d232429e89042p+4, 0x1.c942ebf9b0f13p+4, // 192-195
    0x1.bfc4f70e41691p+4, 0x1.b5bb59c16361dp+4, 0x1.ab2935874b449p+4, 0x1.a011d669406eep+4, // 196-199
    0x1.9478b1fe5cabcp+4, 0x1.8861665755cb6p+4, 0x1.7bcfb8dda77a3p+4, 0x1.6ec79526776acp+4, // 200-203
    0x1.614d0bb991c3dp+4, 0x1.536450ccdf6d0p+4, 0x1.4511baf4bb788p+4, 0x1.3659c1c990539p+4, // 204-207
    0x1.2740fc8328cfap+4, 0x1.17cc208a24415p+4, 0x1.07ffffffffffdp+4, 0x1.efc3107c572fep+3, // 208-211
    0x1.ceeb80993f5fep+3, 0x1.ad838ea0e4ba8p+3, 0x1.8b95a5e5cc33cp+3, 0x1.692c5b82e5c63p+3, // 212-215
    0x1.46526b0e968a0p+3, 0x1.2312b341c22a7p+3, 0x1.fef06527bdf0dp+2, 0x1.b71c079a46bb2p+2, // 216-219
    0x1.6ebeb51fbcf29p+2, 0x1.25eeffb420afbp+2, 0x1.b9873a0163a27p+1, 0x1.26a6be8d5a3cfp+1, // 220-223
    0x1.26d4b90479afbp+0, 0x1.6c02d3dd83ea1p-47, -0x1.26d4b90479aa0p+0, -0x1.26a6be8d5a360p+1, // 224-227
    -0x1.b9873a01639fbp+1, -0x1.25eeffb420ae5p+2, -0x1.6ebeb51fbcf14p+2, -0x1.b71c079a46bddp+2, // 228-231
    -0x1.fef06527bdef6p+2, -0x1.2312b341c229cp+3, -0x1.46526b0e96894p+3, -0x1.692c5b82e5c48p+3, // 232-235
    -0x1.8b95a5e5cc322p+3, -0x1.ad838ea0e4bacp+3, -0x1.ceeb80993f5f4p+3, -0x1.efc3107c572f4p+3, // 236-239
    -0x1.07ffffffffff9p+4, -0x1.17cc208a24417p+4, -0x1.2740fc8328cfcp+4, -0x1.3659c1c99052fp+4, // 240-243
    -0x1.4511baf4bb77ep+4, -0x1.536450ccdf6c6p+4, -0x1.614d0bb991c39p+4, -0x1.6ec79526776a7p+4, // 244-247
    -0x1.7bcfb8dda779fp+4, -0x1.8861665755cb2p+4, -0x1.9478b1fe5cab4p+4, -0x1.a011d669406f1p+4, // 248-251
    -0x1.ab2935874b44bp+4, -0x1.b5bb59c163616p+4, -0x1.bfc4f70e41692p+4, -0x1.c942ebf9b0f11p+4, // 252-255
    -0x1.d232429e8903fp+4, -0x1.da9031930ea8dp+4, -0x1.e25a1cc777b8fp+4, -0x1.e98d9656489aep+4, // 256-259
    -0x1.f0285f464be85p+4, -0x1.f628683de77a6p+4, -0x1.fb8bd22796f5ep+4, -0x1.00287763ac3fcp+5, // 260-263
    -0x1.023b20a06e842p+5, -0x1.03fd3f472927cp+5, -0x1.056e46f3d0c8ep+5, -0x1.068dc48d01582p+5, // 264-267
    -0x1.075b5e67e43fbp+5, -0x1.07d6d46427ec9p+5, -0x1.0800000000000p+5, -0x1.07d6d46427ec9p+5, // 268-271
    -0x1.075b5e67e43fbp+5, -0x1.068dc48d01582p+5, -0x1.056e46f3d0c8fp+5, -0x1.03fd3f472927cp+5, // 272-275
    -0x1.023b20a06e843p+5, -0x1.00287763ac3fbp+5, -0x1.fb8bd22796f5cp+4, -0x1.f628683de77a8p+4, // 276-279
    -0x1.f0285f464be87p+4, -0x1.e98d9656489b7p+4, -0x1.e25a1cc777b98p+4, -0x1.da9031930ea90p+4, // 280-283
    -0x1.d232429e89042p+4, -0x1.c942ebf9b0f0cp+4, -0x1.bfc4f70e4168dp+4, -0x1.b5bb59c16361ap+4, // 284-287
    -0x1.ab2935874b44fp+4, -0x1.a011d669406f5p+4, -0x1.9478b1fe5cac2p+4, -0x1.8861665755cc1p+4, // 288-291
    -0x1.7bcfb8dda77a4p+4, -0x1.6ec79526776adp+4, -0x1.614d0bb991c32p+4, -0x1.536450ccdf6cbp+4, // 292-295
    -0x1.4511baf4bb783p+4, -0x1.3659c1c990534p+4, -0x1.2740fc8328d01p+4, -0x1.17cc208a2441ep+4, // 296-299
    -0x1.07ffffffffffep+4, -0x1.efc3107c57300p+3, -0x1.ceeb80993f601p+3, -0x1.ad838ea0e4bb9p+3, // 300-303
    -0x1.8b95a5e5cc34ep+3, -0x1.692c5b82e5c56p+3, -0x1.46526b0e968a2p+3, -0x1.2312b341c22a9p+3, // 304-307
    -0x1.fef06527bded1p+2, -0x1.b71c079a46bb8p+2, -0x1.6ebeb51fbcf2fp+2, -0x1.25eeffb420b20p+2, // 308-311
    -0x1.b9873a0163a73p+1, -0x1.26a6be8d5a419p+1, -0x1.26d4b90479c15p+0, -0x1.fd9d8f02ebe14p-47, // 312-315
    0x1.26d4b90479a8fp+0, 0x1.26a6be8d5a3dap+1, 0x1.b9873a0163a33p+1, 0x1.25eeffb420b02p+2, // 316-319
    0x1.6ebeb51fbcf0fp+2, 0x1.b71c079a46b99p+2, 0x1.fef06527bdeb2p+2, 0x1.2312b341c229ap+3, // 320-323
    0x1.46526b0e96892p+3, 0x1.692c5b82e5c46p+3, 0x1.8b95a5e5cc320p+3, 0x1.ad838ea0e4baap+3, // 324-327
    0x1.ceeb80993f5d4p+3, 0x1.efc3107c572f1p+3, 0x1.07ffffffffff8p+4, 0x1.17cc208a24416p+4, // 328-331
    0x1.2740fc8328cfbp+4, 0x1.3659c1c99052ep+4, 0x1.4511baf4bb789p+4, 0x1.536450ccdf6c5p+4, // 332-335
    0x1.614d0bb991c38p+4, 0x1.6ec795267769bp+4, 0x1.7bcfb8dda779ep+4, 0x1.8861665755cb2p+4, // 336-339
    0x1.9478b1fe5cabdp+4, 0x1.a011d669406e5p+4, 0x1.ab2935874b44ap+4, 0x1.b5bb59c16361ep+4, // 340-343
    0x1.bfc4f70e41689p+4, 0x1.c942ebf9b0f10p+4, 0x1.d232429e8903ep+4, 0x1.da9031930ea8dp+4, // 344-347
    0x1.e25a1cc777b8ep+4, 0x1.e98d9656489b4p+4, 0x1.f0285f464be7fp+4, 0x1.f628683de77a6p+4, // 348-351
    0x1.fb8bd22796f5ap+4, 0x1.00287763ac3fap+5, 0x1.023b20a06e842p+5, 0x1.03fd3f472927cp+5, // 352-355
    0x1.056e46f3d0c8fp+5, 0x1.068dc48d01582p+5, 0x1.075b5e67e43fbp+5, 0x1.07d6d46427ec9p+5, // 356-359
};

int degree = 0;
int degree_temp = 0;

bool test_level = false;
bool dev_mode = false;

std::optional<u32> level_seed;

bool show_fps = false;
//bool speedrun_mode = false;

static float alpha = 1;
static float fade_speed = 0;

static const float thunder_sheet[] = {
	1.00,
	2.00,
	5.00,
	6.00,
	7.00,
	4.00,
	7.00,
	4.00,
	2.00,
	1.00,
	7.00,
	5.00,
	2.00,
	1.00,
};
static const float thunder_size = sizeof(thunder_sheet) / sizeof(float);

static int thunder_index = thunder_size;

void Fade_out(float speed){
    alpha = 1;
    fade_speed = -speed;
}
void Fade_in(float speed){
    alpha = 0;
    fade_speed = speed;
}
void StartLightningEffect() {
	thunder_index = 0;
}

bool Is_Fading() {
  if (alpha > 0 && fade_speed < 0)
    return true;

  if (alpha < 100 && fade_speed > 0)
    return true;

  return false;
}

float Screen_Alpha() {

	return alpha;

}

void Update_Colors() {

	if (Is_Fading()) {

        alpha += fade_speed;
        if(alpha < 0) alpha = 0;
        if(alpha > 1) alpha = 1;
    
    }

	if (thunder_index < thunder_size)
		thunder_index++;

	float thunder = (thunder_index == thunder_size) ? 1 : thunder_sheet[thunder_index];

    PDraw::set_rgb(alpha * thunder, alpha * thunder, alpha * thunder);

}


void Draw_Cursor(int x, int y) {
	PDraw::image_cutclip(global_gfx_texture,x,y,621,461,640,480);
}

int Set_Screen_Size(int w, int h) {

	Replay::overrideGameArea(w, h);

	PDraw::set_buffer_size(w, h);
	PRender::set_window_size(w, h);
	screen_width = w;
	screen_height = h;

	return 0;

}

int Set_Screen_Mode(int mode) {

	int err = -1;

	if (mode == SETTINGS_MODE_NEAREST) {
		err = PRender::set_shader(PRender::SHADER_NEAREST);
	} else if (mode == SETTINGS_MODE_LINEAR) {
		err = PRender::set_shader(PRender::SHADER_LINEAR);
	} else if (mode == SETTINGS_MODE_CRT) {
		err = PRender::set_shader(PRender::SHADER_CRT);
	} else if (mode == SETTINGS_MODE_HQX) {
		err = PRender::set_shader(PRender::SHADER_HQX);
	}

	if (err == 1)
		return -1;

	if (mode == SETTINGS_MODE_CRT) {
		Set_Screen_Size(640, 480);
		PRender::set_screen_fill(false);
	} else {
		Set_Screen_Size(800, 480);
		PRender::set_screen_fill(true);
	}

	return 0;
	
}