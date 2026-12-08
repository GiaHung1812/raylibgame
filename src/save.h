#pragma once

struct Game;

bool HasSaveFile(const char *path = "savegame.dat");
bool SaveGameState(const Game &game, const char *path = "savegame.dat");
bool LoadGameState(Game &game, const char *path = "savegame.dat");
