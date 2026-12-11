#pragma once

#include "game.h"

void InitGameUI();
void UnloadGameUI();
void RenderLoadingScreenFrame(float progress01, const char *title, const char *stageText, int tipIndex = 0);
void UpdateTitleMenuUI(Game &game);
void UpdatePauseMenuUI(Game &game);
void DrawGameUI(const Game &game);
