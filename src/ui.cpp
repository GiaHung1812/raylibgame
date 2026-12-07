#include "ui.h"
#include <raylib.h>
#include <raymath.h>
#include "item.h"

namespace
{
void DrawCenteredText(const char *text, int y, int fontSize, Color color)
{
    int textWidth = MeasureText(text, fontSize);
    DrawText(text, (GetScreenWidth() - textWidth) / 2, y, fontSize, color);
}

void DrawHUD(const Game &game)
{
    const ZoneState &zone = GetActiveZone(game);
    const World &world = zone.world;
    const Player &player = game.player;
    int screenW = GetScreenWidth();
    int screenH = GetScreenHeight();

    // Brief red flash when taking damage
    if (player.damageFlashTimer > 0.0f)
    {
        float alpha = Clamp(player.damageFlashTimer / 0.25f, 0.0f, 1.0f) * 0.28f;
        DrawRectangle(0, 0, screenW, screenH, Fade(RED, alpha));
    }

    // Screen center crosshair
    int midX = screenW / 2;
    int midY = screenH / 2;
    Color crosshairColor = (game.hitIndicatorTimer > 0.0f) ? ORANGE : WHITE;
    DrawCircle(midX, midY, 2.5f, Fade(BLACK, 0.5f));
    DrawCircle(midX, midY, 1.5f, crosshairColor);

    // Health bar (bottom-left)
    const int barX = 20;
    const int barY = screenH - 46;
    const int barW = 220;
    const int barH = 24;
    float hpRatio = (player.maxHealth > 0.0f) ? Clamp(player.health / player.maxHealth, 0.0f, 1.0f) : 0.0f;

    DrawRectangle(barX, barY, barW, barH, Fade(BLACK, 0.65f));
    DrawRectangle(barX + 2, barY + 2, (int)((barW - 4) * hpRatio), barH - 4, RED);
    DrawRectangleLines(barX, barY, barW, barH, DARKGRAY);
    DrawText(TextFormat("HP: %.0f / %.0f", player.health, player.maxHealth), barX + 10, barY + 3, 18, WHITE);

    // Inventory counters above health bar
    DrawText(TextFormat("Potions [H]: %d  Keys: %d  Gold: %d",
                        GetItemCount(player, ItemType::HealthPotion),
                        GetItemCount(player, ItemType::Key),
                        GetItemCount(player, ItemType::Gold)),
             barX, barY - 24, 18, LIGHTGRAY);

    // Door / portal interaction prompt near center crosshair
    switch (game.interactHint)
    {
    case InteractHint::DoorCanOpen:
        DrawCenteredText("[E] Open Locked Door (1 Key)", midY + 40, 20, YELLOW);
        break;
    case InteractHint::DoorNeedKey:
        DrawCenteredText("Locked Door - Need a Key", midY + 40, 20, ORANGE);
        break;
    case InteractHint::Portal:
        DrawCenteredText("[E] Enter Portal", midY + 40, 20, SKYBLUE);
        break;
    case InteractHint::None:
        break;
    }

    int clearedCount = 0;
    for (const auto &z : game.zones)
    {
        if (z.cleared)
            clearedCount++;
    }

    // Current zone status and remaining enemies counter
    DrawRectangle(8, 32, 260, 72, Fade(BLACK, 0.55f));
    DrawText(zone.cleared ? TextFormat("%s [CLEARED]", world.theme.name) : world.theme.name,
             14, 36, 18, zone.cleared ? GREEN : GOLD);
    DrawText(TextFormat("Enemies: %d", (int)world.enemies.size()), 14, 58, 18, WHITE);
    DrawText(TextFormat("Zones Cleared: %d / %d", clearedCount, (int)game.zones.size()), 14, 80, 16, SKYBLUE);
}

void DrawTitleOverlay()
{
    int screenW = GetScreenWidth();
    int screenH = GetScreenHeight();
    DrawRectangle(0, 0, screenW, screenH, Fade(BLACK, 0.72f));

    int centerY = screenH / 2;
    DrawCenteredText("NIGHTTIDE", centerY - 80, 56, GOLD);
    DrawCenteredText("WASD: Move | Space: Jump | LMB: Slash | E: Interact | H: Heal", centerY + 10, 18, SKYBLUE);
    DrawCenteredText("PRESS ENTER OR CLICK TO START", centerY + 65, 24, WHITE);
}

void DrawDeadSceneOverlay(float deadTimer)
{
    int screenW = GetScreenWidth();
    int screenH = GetScreenHeight();

    float fade = Clamp(deadTimer / 1.8f, 0.0f, 0.85f);
    DrawRectangle(0, 0, screenW, screenH, Fade(MAROON, fade * 0.55f));
    DrawRectangle(0, 0, screenW, screenH, Fade(BLACK, fade));

    int centerY = screenH / 2;
    float textAlpha = Clamp(deadTimer / 0.7f, 0.0f, 1.0f);
    DrawCenteredText("YOU DIED", centerY - 35, 56, Fade(RED, textAlpha));
    if (deadTimer >= 1.0f)
        DrawCenteredText("Respawning at zone entrance... [Space]", centerY + 35, 20, Fade(LIGHTGRAY, textAlpha));
}
} // namespace

void DrawGameUI(const Game &game)
{
    DrawFPS(10, 10);
    switch (game.state)
    {
    case GameState::Title:
        DrawTitleOverlay();
        break;
    case GameState::Playing:
        DrawHUD(game);
        break;
    case GameState::DeadScene:
        DrawDeadSceneOverlay(game.deadTimer);
        break;
    }
}
