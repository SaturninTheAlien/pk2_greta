//#########################
//Pekka Kana 2
//Copyright (c) 2003 Janne Kivilahti
//-------------------------
//It can be started with the "dev" argument to start the
//cheats and "test" follown by the episode and level to
//open directely on the level.
//	Exemple:
//	"./pekka-kana-2 dev test rooster\ island\ 2/level13.map"
//	Starts the level13.map on dev mode
//#########################
#include "engine/Piste.hpp"
#include "engine/PFilesystem.hpp"
#include "engine/PRandom.hpp"
#include "game/replay.hpp"
#include "version.hpp"

#include "screens/screens_handler.hpp"
#include "gfx/text.hpp"
#include "game/game.hpp"
#include "episode/episodeclass.hpp"
#include "episode/mapstore.hpp"
#include "gfx/touchscreen.hpp"
#include "system.hpp"
#include "language.hpp"

#include "settings/settings.hpp"
#include "settings/config_txt.hpp"

#include <filesystem>
#include <algorithm>

#include "game/prototypes_handler.hpp"

#include <cstring>
#include <cstdlib>
#include <ctime>

#include <algorithm>
#include <SDL3/SDL.h>
#ifdef __ANDROID__
#include <SDL3/SDL_main.h> // SDLActivity calls SDL_main(), which this turns main() into
#endif

#include "episode/save_slots.hpp"


/**
 * To fix UTF-8 encoding on Windows
 */
#ifdef _WIN32
#include <windows.h>
#endif


static void start_test(const char* arg) {
	
	if (arg == NULL) return;

	/**
	 * @brief 
	 * TODO
	 * Not to load the whole episode while testing a level
	 */

	std::filesystem::path path(arg);

	//PFile::Path path(arg);
	episode_entry episode;
	episode.name = path.parent_path().string();
	episode.is_zip = false;

	// An episode found only in a mapstore zip is tested from the zip
	Search_Episodes();
	for (const episode_entry& entry : episodes) {
		if (entry.name == episode.name) {
			episode = entry;
			if (!entry.is_zip) break;  // a folder of the same name wins
		}
	}

	Episode = new EpisodeClass("test", episode);

	Game = new GameClass(path.filename().string());

	PLog::Write(PLog::DEBUG, "PK2", "Testing episode '%s' level '%s'", episode.name.c_str(), Game->level_file.c_str());

}

// The replay result, decided in quit() while the log is still open
static int replay_result = 0;

static void quit() {

	PSound::stop_music();

	if (Game!=nullptr){
		delete Game;
		Game = nullptr;
	}
	
	if (Episode!=nullptr){
		delete Episode;
		Episode = nullptr;
	}
	
	if(tekstit!=nullptr){
		delete tekstit;
		tekstit = nullptr;
	}

	replay_result = Replay::finish();

	Piste::terminate();
	PLog::Write(PLog::DEBUG, "PK2", "Terminated");
	PLog::Exit();

}


static void log_data() {

	PLog::Write(PLog::DEBUG, "PK2", "Pekka Kana 2 started!");
	PLog::Write(PLog::DEBUG, "PK2", "Game version: %s", PK2_VERSION_STR);
	PLog::Write(PLog::DEBUG, "PK2", "Assets path - %s", PString::pathToUtf8(PFilesystem::GetAssetsPathP()).c_str());
	PLog::Write(PLog::DEBUG, "PK2", "Data path - %s", PString::pathToUtf8(PFilesystem::GetDataPathP()).c_str());

}

void pk2_init(){
	PFilesystem::SetDefaultPaths();
	PLog::Init(PLog::ALL, true, true);
}

void pk2_main(bool _dev_mode, bool _show_fps, bool _test_level, const std::string& test_path){

	ScreensHandler *handler = nullptr;
	dev_mode = _dev_mode;
	show_fps = _show_fps;
	test_level = _test_level;
	try{
		log_data();

		PRandom::cosmetic_rng.setSeed(PRandom::makeSeed());
		config_txt.readFile();
		Settings_Open();
		Replay::applyRecordedSettings();

		if(!_test_level){
			Search_Episodes();
			if(config_txt.save_slots){
				PK2save::LoadSaveSlots();
			}
		}	

		std::optional<PFile::File> iconPath = PFilesystem::FindVanillaAsset("icon.bmp", PFilesystem::GFX_DIR, ".png");
		if(!iconPath.has_value()){
			throw std::runtime_error("\"icon[.bmp/.png]\" not found!");			
		}

		Piste::init(screen_width, screen_height, PK2_VERSION_STR_WINDOW, iconPath->c_str(),
		config_txt.audio_buffer_size);

		if(Settings.useJoystick && !PInput::InputSystem::instance().isJoystickAvailable()){
			Settings.useJoystick = false;
		}
		
		if (!Piste::is_ready()) {
			throw std::runtime_error("Failed to init PisteEngine!");
		}	
		handler = new ScreensHandler();
		Screen::next_screen = SCREEN_INTRO;
		if(dev_mode){
			Screen::next_screen = SCREEN_MENU;
		}
		
		if(test_level){
			start_test(test_path.c_str());
			Screen::next_screen = SCREEN_GAME;
		}

		Piste::loop(std::bind(&ScreensHandler::Loop, handler)); //The game loop
	}
	catch(const std::exception& e){
		PLog::Write(PLog::FATAL, "PK2", e.what());
		SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "Fatal error!", e.what(), nullptr);
	}

	if(handler!=nullptr){
		delete handler;
		handler = nullptr;
	}

	quit();
}

int main(int argc, char **argv) {

	try{

	/**
	 * To fix UTF-8 encoding on Windows
	 */
#ifdef _WIN32
    SetConsoleOutputCP(CP_UTF8);
#endif

	bool test_level = false;
	bool dev_mode = false;
	bool show_fps = false;

	std::string filename_in;
	std::string filename_out;
	std::string test_path;
	std::string record_path;
	bool headless = false;

	int state = 0;
	for(int i=1;i<argc;++i){
		std::string arg = argv[i];

		std::string key = arg;
		std::string value;
		auto pos = arg.find('=');
		if (pos != std::string::npos) {
			key = arg.substr(0, pos);
			value = arg.substr(pos + 1);
		}

		switch (state)
		{
		case 0:{
			if(key=="--help" || key=="-h"){
				printf("Pekka Kana 2 (Pekka the Rooster 2) is a jump 'n run game made "
				"in the spirit of classic platformers such as Super Mario, SuperTux, "
				" Jazz Jackrabbit, Super Frog and so on.\n"
				"Available command arguments are:\n"
				"-h / --help -> print help,\n"
				"-v / --version -> print version string,\n"
				"-d / --dev -> enable the cheats and the debug tools,\n"
				"--fps -> enable the FPS counter.\n"
				"-t / --test \"episode/level\" -> test/play particular level\n"
				"(e.g ./pekka-kana-2 --test \"rooster island 2/level13.map\"),\n"

				"--assets-path -> set a custom assets path (default sprites, rooster islands and so on)\n"
				"(e.g ./pekka-kana-2 --assets-path \"path/my_pk2assets\")\n"

				"--record FILE -> with --test, record the level (seed, controls and state of every frame) to FILE\n"
				"--replay FILE -> replay a recording, checking that the game state matches on every frame\n"
				"--state-log FILE -> write the whole game state of every frame to FILE (to compare two runs)\n"
				"--headless -> with --replay, run as fast as possible without a visible window or sound\n"
				"--data-path -> set a custom data path (saves, mapstore, etc)\n"
				"(e.g ./pekka-kana-2 --data-path \"path/my_saves\")\n"
				"USE \"./pekka-kana-2 --data-path PREF_PATH\" if you want to use the .local/share dir\n"
				
				);
				return 0;
			}
			else if(key=="--version" || key=="-v"){
				printf("%s\n", PK2_VERSION_STR);
				return 0;
			}
			else if(key=="--dev" || key=="-d" || key=="dev"){
				dev_mode = true;
				//Piste::set_debug(true);
			}
			else if(key=="--test" || key=="-t" || key=="test"){

				if(value.empty()){
					state = 1;
				}
				else{
					test_path=value;
					test_level=true;
				}								
			}
			else if(key=="--assets-path"){
				if(value.empty()){
					state = 2;
				}
				else{
					PFilesystem::SetAssetsPath(value);
				}
			}

			else if(key=="--data-path"){
				if(value.empty()){
					state = 6;
				}
				else {
					if(value=="PREF_PATH"){
						PFilesystem::SetPrefDataPath();
					}
					else{
						PFilesystem::SetDataPath(value);
					}
				}
			}

			else if(key=="--fps"){
				show_fps= true;
			}
			else if(key=="--headless"){
				headless = true;
			}
			else if(key=="--record"){
				if(value.empty()){
					state = 7;
				}
				else{
					record_path = value;
				}
			}
			else if(key=="--replay"){
				if(value.empty()){
					state = 8;
				}
				else if(!Replay::startReplay(value, test_path)){
					return 2;
				}
				else{
					test_level = true;
				}
			}
			else if(key=="--state-log"){
				if(value.empty()){
					state = 9;
				}
				else if(!Replay::setStateLog(value)){
					return 2;
				}
			}
			else {
				printf("Invalid arg \"%s\"\n", arg.c_str());
				return 2;
			}
		}
		break;
		case 1:{
			test_path = arg;
			test_level = true;
			state = 0;
		}
		break;
		case 2:{			
			PFilesystem::SetAssetsPath(arg);
			state = 0;
		}
		break;
		case 3:{
			filename_in = arg;
			state = 4;			
		}
		break;
		case 4:{
			filename_out = arg;
			state = 0;
		}
		break;
		case 5:{
			filename_in = arg;
			state = 0;
		}
		break;
		case 6:{
			if(arg=="PREF_PATH"){
				PFilesystem::SetPrefDataPath();
			}
			else{
				PFilesystem::SetDataPath(arg);
			}
			state=0;
		}
		break;
		case 7:{
			record_path = arg;
			state = 0;
		}
		break;
		case 8:{
			if(!Replay::startReplay(arg, test_path)){
				return 2;
			}
			test_level = true;
			state = 0;
		}
		break;
		case 9:{
			if(!Replay::setStateLog(arg)){
				return 2;
			}
			state = 0;
		}
		break;
		default:
			printf("Invalid state: %i\n", state);
			return 2;
		}
	}

	if(headless){
		if(!Replay::isReplaying()){
			printf("--headless needs --replay FILE\n");
			return 2;
		}
		Piste::set_headless(true);
	}

	if(!record_path.empty()){
		if(!test_level){
			printf("--record needs --test \"episode/level\"\n");
			return 2;
		}
		if(!Replay::startRecording(record_path, test_path)){
			return 2;
		}
	}

	pk2_init();
    pk2_main(dev_mode, show_fps, test_level, test_path);
	return replay_result;

	}catch(const std::exception& e){
		printf("%s\n", e.what());
		SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "Fatal error!", e.what(), nullptr);
		return 1;
	}
	
	return 0;
}