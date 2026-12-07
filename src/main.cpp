#include <raylib.h>
#include "game.h"
#include "ui.h"

int main()
{
    SetConfigFlags(FLAG_VSYNC_HINT);
    InitWindow(1280, 720, "NIGHTTIDE");
    SetTargetFPS(100);

    Game game;
    InitGame(game);

    while (!WindowShouldClose())
    {
        float dt = GetFrameTime();
        if (dt > 0.05f)
            dt = 0.05f;

        UpdateGame(game, dt);

        BeginDrawing();
        ClearBackground(GetActiveZone(game).world.theme.skyColor);
        DrawGame3D(game);
        DrawGameUI(game);
        EndDrawing();
    }

    UnloadGame(game);
    CloseWindow();
    return 0;
}
