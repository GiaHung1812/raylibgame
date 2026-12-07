#include "ui.h"
#include <raylib.h>
#include <raymath.h>
#include <algorithm>
#include <cmath>
#include "item.h"

namespace
{
void DrawCenteredText(const char *text, int y, int fontSize, Color color)
{
    int textWidth = MeasureText(text, fontSize);
    DrawText(text, (GetScreenWidth() - textWidth) / 2, y, fontSize, color);
}

void DrawEnemyHealthBars(const Game &game)
{
    const World &world = GetActiveZone(game).world;
    const Camera3D &cam = game.camera.playerCamera;
    Vector3 camForward = Vector3Normalize(Vector3Subtract(cam.target, cam.position));
    constexpr float maxBarDistSq = 16.0f * 16.0f;

    for (const auto &enemy : world.enemies)
    {
        if (enemy.state == EnemyState::Dead)
            continue;
        if (enemy.health >= enemy.maxHealth && enemy.staggerTimer <= 0.0f)
            continue;

        Vector3 headWorld = {enemy.position.x, enemy.position.y + enemy.height + 0.35f, enemy.position.z};
        Vector3 toHead = Vector3Subtract(headWorld, cam.position);
        float distSq = Vector3LengthSqr(toHead);
        if (distSq > maxBarDistSq || Vector3DotProduct(toHead, camForward) <= 0.05f)
            continue;

        if (!HasLineOfSight(cam.position, enemy.position, world.obstacles))
            continue;

        Vector2 screenPos = GetWorldToScreen(headWorld, cam);
        const int barW = 64;
        const int barH = 7;
        int x = static_cast<int>(screenPos.x) - barW / 2;
        int y = static_cast<int>(screenPos.y) - barH / 2;

        float hpRatio = (enemy.maxHealth > 0.0f) ? Clamp(enemy.health / enemy.maxHealth, 0.0f, 1.0f) : 0.0f;
        Color fillColor = (enemy.staggerTimer > 0.0f) ? GOLD : RED;

        DrawRectangle(x - 1, y - 1, barW + 2, barH + 2, Fade(BLACK, 0.75f));
        DrawRectangle(x, y, static_cast<int>(barW * hpRatio), barH, fillColor);

        if (enemy.staggerTimer > 0.0f)
        {
            const char *tag = "STAGGERED";
            int tw = MeasureText(tag, 12);
            DrawText(tag, static_cast<int>(screenPos.x) - tw / 2, y - 15, 12, GOLD);
        }
    }
}

void DrawMinimap(const Game &game, int frameX, int frameY, int frameSize)
{
    const World &world = GetActiveZone(game).world;
    const NavGrid &grid = world.navGrid;
    if (grid.width <= 0 || grid.height <= 0)
        return;

    const int pad = 6;
    int availW = frameSize - pad * 2;
    int availH = frameSize - pad * 2;
    int cellPx = std::max(3, std::min(availW / grid.width, availH / grid.height));

    int mapW = grid.width * cellPx;
    int mapH = grid.height * cellPx;
    int originX = frameX + (frameSize - mapW) / 2;
    int originY = frameY + (frameSize - mapH) / 2;

    DrawRectangle(frameX, frameY, frameSize, frameSize, Fade(Color{10, 12, 18, 255}, 0.80f));
    DrawRectangleLines(frameX, frameY, frameSize, frameSize, Color{90, 96, 112, 220});

    // Fog-of-war explored floor & walls
    for (int y = 0; y < grid.height; ++y)
    {
        for (int x = 0; x < grid.width; ++x)
        {
            if (!IsTileExplored(world, x, y))
                continue;

            size_t idx = static_cast<size_t>(y * grid.width + x);
            bool isWall = (idx < world.wallGrid.size() && world.wallGrid[idx] != 0);
            Color tileCol = isWall ? Color{116, 122, 138, 255} : Color{36, 40, 50, 230};
            DrawRectangle(originX + x * cellPx, originY + y * cellPx, cellPx, cellPx, tileCol);
        }
    }

    auto worldToMap = [&](Vector3 worldPos) -> Vector2
    {
        float halfW = static_cast<float>(grid.width) * 0.5f;
        float halfH = static_cast<float>(grid.height) * 0.5f;
        float gx = (worldPos.x / grid.blockSize) + halfW + 0.5f;
        float gy = (worldPos.z / grid.blockSize) + halfH + 0.5f;
        return {static_cast<float>(originX) + gx * static_cast<float>(cellPx),
                static_cast<float>(originY) + gy * static_cast<float>(cellPx)};
    };

    // Closed locked doors
    for (const auto &door : world.doors)
    {
        if (door.isOpen || !IsTileExplored(world, door.gridX, door.gridY))
            continue;
        DrawRectangle(originX + door.gridX * cellPx, originY + door.gridY * cellPx, cellPx, cellPx, GOLD);
    }

    // Pickups (explored only)
    for (const auto &pickup : world.pickups)
    {
        if (pickup.collected)
            continue;
        int gx = 0, gy = 0;
        WorldToGrid(grid, pickup.position, gx, gy);
        if (!IsTileExplored(world, gx, gy))
            continue;

        Vector2 mp = worldToMap(pickup.position);
        Color col = GOLD;
        if (pickup.type == ItemType::Key)
            col = YELLOW;
        else if (pickup.type == ItemType::HealthPotion)
            col = MAGENTA;
        else if (pickup.type == ItemType::Fuel)
            col = ORANGE;
        DrawCircleV(mp, 2.0f, col);
    }

    // Portals (explored only)
    for (const auto &portal : world.portals)
    {
        int gx = 0, gy = 0;
        WorldToGrid(grid, portal.position, gx, gy);
        if (!IsTileExplored(world, gx, gy))
            continue;

        Vector2 mp = worldToMap(portal.position);
        DrawCircleV(mp, 3.8f, SKYBLUE);
        DrawCircleV(mp, 1.8f, WHITE);
    }

    // Braziers (lit braziers shine through fog as orange beacons!)
    for (const auto &brazier : world.braziers)
    {
        int gx = 0, gy = 0;
        WorldToGrid(grid, brazier.position, gx, gy);
        if (!brazier.isLit && !IsTileExplored(world, gx, gy))
            continue;

        Vector2 mp = worldToMap(brazier.position);
        if (brazier.isLit)
        {
            float pulse = 4.2f + 1.0f * sinf(game.elapsedTime * 6.0f + brazier.flickerPhase);
            DrawCircleV(mp, pulse, Fade(ORANGE, 0.35f));
            DrawCircleV(mp, 2.6f, YELLOW);
        }
        else
        {
            DrawCircleV(mp, 2.2f, GRAY);
        }
    }

    // Nearby living enemies on explored tiles
    constexpr float maxEnemyShowSq = 15.0f * 15.0f;
    for (const auto &enemy : world.enemies)
    {
        if (enemy.state == EnemyState::Dead)
            continue;
        if (Vector3DistanceSqr(enemy.position, game.player.position) > maxEnemyShowSq)
            continue;
        int gx = 0, gy = 0;
        WorldToGrid(grid, enemy.position, gx, gy);
        if (!IsTileExplored(world, gx, gy))
            continue;

        Vector2 mp = worldToMap(enemy.position);
        DrawCircleV(mp, 2.8f, (enemy.staggerTimer > 0.0f) ? GOLD : RED);
    }

    // Player directional triangle
    Vector2 pp = worldToMap(game.player.position);
    Vector3 fwd = GetCameraForward(game.camera);
    Vector2 dir = {fwd.x, fwd.z};
    float len = sqrtf(dir.x * dir.x + dir.y * dir.y);
    if (len > 0.001f)
    {
        dir.x /= len;
        dir.y /= len;
    }
    else
    {
        dir = {0.0f, -1.0f};
    }
    Vector2 perp = {-dir.y, dir.x};

    Vector2 tip = {pp.x + dir.x * 5.8f, pp.y + dir.y * 5.8f};
    Vector2 leftPt = {pp.x - dir.x * 3.8f + perp.x * 3.8f, pp.y - dir.y * 3.8f + perp.y * 3.8f};
    Vector2 rightPt = {pp.x - dir.x * 3.8f - perp.x * 3.8f, pp.y - dir.y * 3.8f - perp.y * 3.8f};
    DrawTriangle(tip, rightPt, leftPt, WHITE);
    DrawTriangleLines(tip, rightPt, leftPt, BLACK);
}

void DrawHUD(const Game &game)
{
    const ZoneState &zone = GetActiveZone(game);
    const World &world = zone.world;
    const Player &player = game.player;
    int screenW = GetScreenWidth();
    int screenH = GetScreenHeight();

    DrawEnemyHealthBars(game);

    // Screen edge flash feedback for hurt / block / parry
    if (player.damageFlashTimer > 0.0f)
    {
        float alpha = Clamp(player.damageFlashTimer / 0.25f, 0.0f, 1.0f) * 0.28f;
        DrawRectangle(0, 0, screenW, screenH, Fade(RED, alpha));
    }
    if (player.blockFlashTimer > 0.0f)
    {
        float alpha = Clamp(player.blockFlashTimer / 0.22f, 0.0f, 1.0f) * 0.16f;
        DrawRectangle(0, 0, screenW, screenH, Fade(SKYBLUE, alpha));
    }
    if (player.parryFlashTimer > 0.0f)
    {
        float alpha = Clamp(player.parryFlashTimer / 0.30f, 0.0f, 1.0f);
        DrawRectangle(0, 0, screenW, screenH, Fade(GOLD, alpha * 0.20f));
        DrawCenteredText("PARRY!", screenH / 2 - 64, 28, Fade(GOLD, alpha));
    }
    if (game.riposteWindowTimer > 0.0f)
    {
        DrawCenteredText("[LMB] RIPOSTE!", screenH / 2 - 34, 18, GOLD);
    }

    // Screen center crosshair + combo indicator dots (dot 3 = Thrust ready)
    int midX = screenW / 2;
    int midY = screenH / 2;
    Color crosshairColor = WHITE;
    if (player.isBlocking)
        crosshairColor = (player.parryTimer > 0.0f) ? GOLD : SKYBLUE;
    else if (game.hitIndicatorTimer > 0.0f)
        crosshairColor = ORANGE;

    DrawCircle(midX, midY, 2.8f, Fade(BLACK, 0.55f));
    DrawCircle(midX, midY, 1.7f, crosshairColor);

    if (player.isBlocking)
        DrawCircleLines(midX, midY, 9.0f, crosshairColor);

    if (game.weapon.comboIndex > 0 && game.weapon.comboTimer <= game.weapon.comboResetTime)
    {
        for (int i = 0; i < 3; ++i)
        {
            int dotX = midX - 10 + i * 10;
            int dotY = midY + 14;
            bool active = (i < game.weapon.comboIndex);
            bool thrustReady = (game.weapon.comboIndex == 2 && i == 2);
            Color c = thrustReady ? GOLD : (active ? WHITE : Fade(GRAY, 0.5f));
            DrawCircle(dotX, dotY, thrustReady ? 2.6f : 2.0f, c);
        }
    }

    // Health bar (bottom-left)
    const int barX = 20;
    const int barW = 220;
    const int hpBarH = 24;
    const int hpBarY = screenH - 46;

    float hpRatio = (player.maxHealth > 0.0f) ? Clamp(player.health / player.maxHealth, 0.0f, 1.0f) : 0.0f;
    DrawRectangle(barX, hpBarY, barW, hpBarH, Fade(BLACK, 0.65f));
    DrawRectangle(barX + 2, hpBarY + 2, static_cast<int>((barW - 4) * hpRatio), hpBarH - 4, RED);
    DrawRectangleLines(barX, hpBarY, barW, hpBarH, DARKGRAY);
    DrawText(TextFormat("HP: %.0f / %.0f", player.health, player.maxHealth), barX + 10, hpBarY + 3, 18, WHITE);

    // Inventory counters above health bar
    DrawText(TextFormat("Potions [H]: %d  Keys: %d  Fuel: %d  Gold: %d",
                        GetItemCount(player, ItemType::HealthPotion),
                        GetItemCount(player, ItemType::Key),
                        GetItemCount(player, ItemType::Fuel),
                        GetItemCount(player, ItemType::Gold)),
             barX, hpBarY - 24, 18, LIGHTGRAY);

    // Brazier / door / portal interaction prompt near center crosshair
    switch (game.interactHint)
    {
    case InteractHint::BrazierCanLight:
        DrawCenteredText("[E] Light Brazier (1 Fuel)", midY + 40, 20, ORANGE);
        break;
    case InteractHint::BrazierNeedFuel:
        DrawCenteredText("Unlit Brazier - Need Fuel", midY + 40, 20, LIGHTGRAY);
        break;
    case InteractHint::BrazierRainBlocked:
        DrawCenteredText("Too Wet to Light in Rain!", midY + 40, 20, SKYBLUE);
        break;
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

    // Current zone status and remaining enemies counter (top-left)
    DrawRectangle(8, 32, 260, 72, Fade(BLACK, 0.55f));
    DrawText(zone.cleared ? TextFormat("%s [CLEARED]", world.theme.name) : world.theme.name,
             14, 36, 18, zone.cleared ? GREEN : GOLD);
    DrawText(TextFormat("Enemies: %d", (int)world.enemies.size()), 14, 58, 18, WHITE);
    DrawText(TextFormat("Zones Cleared: %d / %d", clearedCount, (int)game.zones.size()), 14, 80, 16, SKYBLUE);

    // World Clock, Weather, and Brazier status (top-right)
    int hours = static_cast<int>(game.clock.timeOfDay) % 24;
    int minutes = static_cast<int>((game.clock.timeOfDay - static_cast<float>(hours)) * 60.0f) % 60;
    Color phaseColor = YELLOW;
    if (game.lighting.phase == TimePhase::Dawn || game.lighting.phase == TimePhase::Dusk)
        phaseColor = ORANGE;
    else if (game.lighting.phase == TimePhase::Night)
        phaseColor = SKYBLUE;

    const char *weatherLabel = "CLEAR";
    if (game.weather.type == WeatherType::Rain)
        weatherLabel = world.theme.isOutdoor ? "RAIN" : "RAIN (Sheltered)";

    int litBraziers = CountLitBraziers(world);
    int totalBraziers = static_cast<int>(world.braziers.size());

    const int panelW = 248;
    const int panelX = screenW - panelW - 10;
    DrawRectangle(panelX, 10, panelW, 92, Fade(BLACK, 0.55f));
    DrawText(TextFormat("Day %d  %02d:%02d  [%s]", game.clock.dayCount, hours, minutes,
                        GetTimePhaseName(game.lighting.phase)),
             panelX + 10, 16, 17, phaseColor);
    DrawText(TextFormat("Weather: %s", weatherLabel), panelX + 10, 38, 16,
             (game.weather.type == WeatherType::Rain) ? SKYBLUE : LIGHTGRAY);
    DrawText(TextFormat("Braziers Lit: %d / %d", litBraziers, totalBraziers), panelX + 10, 58, 16,
             (totalBraziers > 0 && litBraziers == totalBraziers) ? GOLD : ORANGE);
    DrawText("[T] +2h   [R] Rain", panelX + 10, 80, 13, GRAY);

    const int mapSize = 192;
    const int mapX = screenW - mapSize - 10;
    const int mapY = screenH - mapSize - 10;
    DrawMinimap(game, mapX, mapY, mapSize);

    if (game.playerInFirelight)
    {
        const char *wardText = game.lighting.isNight ? "FIRELIGHT WARD (+25% Night DMG)" : "WARM FIRELIGHT";
        int w = MeasureText(wardText, 16);
        int wardY = mapY - 34;
        DrawRectangle(screenW - w - 26, wardY, w + 16, 26, Fade(BLACK, 0.6f));
        DrawText(wardText, screenW - w - 18, wardY + 5, 16, GOLD);
    }
}

void DrawTitleOverlay()
{
    int screenW = GetScreenWidth();
    int screenH = GetScreenHeight();
    DrawRectangle(0, 0, screenW, screenH, Fade(BLACK, 0.72f));

    int centerY = screenH / 2;
    DrawCenteredText("NIGHTTIDE", centerY - 86, 56, GOLD);
    DrawCenteredText("WASD: Move | Shift: Sprint | Space: Jump | E: Interact | H: Heal", centerY - 2, 18, SKYBLUE);
    DrawCenteredText("LMB: 3-Hit Combo (Slash -> Slash -> Thrust) | RMB: Block / Parry", centerY + 24, 18, GOLD);
    DrawCenteredText("PRESS ENTER OR CLICK TO START", centerY + 76, 24, WHITE);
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
