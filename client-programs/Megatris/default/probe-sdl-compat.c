/* Headless test-only compatibility with Ubuntu 20 SDL: no physical rumble. */
int SDL_GameControllerHasRumble(void *unused) { (void)unused;return 0; }
int SDL_JoystickHasRumble(void *unused) { (void)unused;return 0; }
