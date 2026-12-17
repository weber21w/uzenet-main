#ifndef ENGINE_H_
#define ENGINE_H_

#if defined(UZEBOX)
#include "../Uzebox/UzeboxPlatform.h"
#elif defined(_WIN32)
#include "../Windows/SDLPlatform.h"
#else
#include "ArduboyPlatform.h"
#endif

#include "Platform.h"
#include "Renderer.h"
#include "Person.h"
#include "Ball.h"
#include "Match.h"
#include "Team.h"
#include "Menu.h"

enum
{
	GameState_Menu,
	GameState_Playing,
    GameState_Lobby,
    GameState_Results,
    GameState_Paused,
};

struct Camera
{
	int x, y;
	int offsetX, offsetY;
};

struct GameSettings
{
	uint8_t matchHalfLength;
	uint8_t difficulty;
    uint8_t flags;
    uint8_t whiteName,blackName;
};

class Sounds
{
public:
	static const uint16_t kick[];
	static const uint16_t largeKick[];
	static const uint16_t bounce[];
	static const uint16_t slide[];
	static const uint16_t whistle[];
	static const uint16_t goal[];
	static const uint16_t win[];
	static const uint16_t lose[];
};

class Engine
{
public:
	void init();
	void update();
	void draw();

	void returnToMenu();

	void startSinglePlayer();
	void startMultiplayer(bool isHost);
	void startDemo();
	void startFourPlayer();
#ifdef UZEBOX
    enum { AimAssist=1, ChargedShots=2 };
    void openLobby(uint8_t players,bool configured=false);
    void updateSession();
    void drawSession();
    void startSessionMatch();
    uint16_t packSettings();
    void applySettings(uint16_t bits);
    const char* teamName(uint8_t team);
    uint8_t seatTeam(uint8_t seat) { return (teamMask>>seat)&1; }
    uint8_t sessionPlayers,teamMask,readyMask,countdown,lobbySelection;
    bool sessionConfigured;
#endif

	void setCameraFocus(int focusX, int focusY);

	bool isDemo();

	int16_t frameCount;
	uint8_t gameState;

	Renderer renderer;
	Camera camera;
	Menu menu;
	Person people[NUM_PEOPLE];
	Ball ball;
	Match match;
	Team teams[2];
	GameSettings settings;

private:
	void updateCamera();
};

extern Engine engine;

#endif
