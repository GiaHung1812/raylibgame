#include <raylib.h>
#include "game.h"
#include "ui.h"

int main()
{
    SetConfigFlags(FLAG_VSYNC_HINT);
    InitWindow(1280, 720, "NIGHTTIDE");
    SetExitKey(KEY_NULL);
    SetTargetFPS(100);

    Game game;
    InitGame(game);
    InitGameUI();

    while (!WindowShouldClose() && !game.shouldQuit)
    {
        float dt = GetFrameTime();
        if (dt > 0.05f)
            dt = 0.05f;

        UpdateGame(game, dt);

        BeginDrawing();
        DrawGameScene(game);
        DrawGameUI(game);
        EndDrawing();
    }

    UnloadGameUI();
    UnloadGame(game);
    CloseWindow();
    return 0;
}
