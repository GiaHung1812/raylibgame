#include "ui.h"
#include <raylib.h>
#include <raymath.h>
#include <algorithm>
#include <cmath>
#include "crafting.h"
#include "item.h"
#include "save.h"

namespace
{
Font g_uiFont{};
bool g_hasCustomFont = false;

int UiMeasure(const char *text, int fontSize)
{
    if (g_hasCustomFont)
        return static_cast<int>(MeasureTextEx(g_uiFont, text, static_cast<float>(fontSize), 1.0f).x);
    return MeasureText(text, fontSize);
}

void UiText(const char *text, int x, int y, int fontSize, Color color)
{
    if (g_hasCustomFont)
    {
        float fs = static_cast<float>(fontSize);
        DrawTextEx(g_uiFont, text, {static_cast<float>(x) + 1.0f, static_cast<float>(y) + 1.0f}, fs, 1.0f,
                   Fade(BLACK, (static_cast<float>(color.a) / 255.0f) * 0.72f));
        DrawTextEx(g_uiFont, text, {static_cast<float>(x), static_cast<float>(y)}, fs, 1.0f, color);
    }
    else
    {
        DrawText(text, x + 1, y + 1, fontSize, Fade(BLACK, (static_cast<float>(color.a) / 255.0f) * 0.65f));
        DrawText(text, x, y, fontSize, color);
    }
}

void DrawCenteredText(const char *text, int y, int fontSize, Color color)
{
    int textWidth = UiMeasure(text, fontSize);
    UiText(text, (GetScreenWidth() - textWidth) / 2, y, fontSize, color);
}

void DrawWrappedCenteredText(const char *text, int centerX, int startY, int maxWidth, int fontSize, Color color)
{
    std::string str(text);
    std::string line;
    int y = startY;
    size_t i = 0;
    while (i < str.size())
    {
        while (i < str.size() && str[i] == ' ')
            ++i;
        size_t start = i;
        while (i < str.size() && str[i] != ' ')
            ++i;
        std::string word = str.substr(start, i - start);
        if (word.empty())
            continue;

        std::string candidate = line.empty() ? word : (line + " " + word);
        if (!line.empty() && UiMeasure(candidate.c_str(), fontSize) > maxWidth)
        {
            int tw = UiMeasure(line.c_str(), fontSize);
            UiText(line.c_str(), centerX - tw / 2, y, fontSize, color);
            y += fontSize + 5;
            line = word;
        }
        else
        {
            line = candidate;
        }
    }
    if (!line.empty())
    {
        int tw = UiMeasure(line.c_str(), fontSize);
        UiText(line.c_str(), centerX - tw / 2, y, fontSize, color);
    }
}

void DrawFloatingNumbers(const Game &game)
{
    const Camera3D &cam = game.camera.playerCamera;
    Vector3 camForward = Vector3Normalize(Vector3Subtract(cam.target, cam.position));

    for (const auto &fn : game.floatingNumbers)
    {
        Vector3 toPos = Vector3Subtract(fn.worldPos, cam.position);
        if (Vector3DotProduct(toPos, camForward) <= 0.1f)
            continue;

        Vector2 sp = GetWorldToScreen(fn.worldPos, cam);
        float progress = 1.0f - Clamp(fn.life / fmaxf(fn.maxLife, 0.01f), 0.0f, 1.0f);
        float pop = (progress < 0.18f) ? Lerp(1.30f, 1.0f, progress / 0.18f) : 1.0f;
        float alpha = (progress > 0.65f) ? Clamp(1.0f - (progress - 0.65f) / 0.35f, 0.0f, 1.0f) : 1.0f;

        int fontSize = std::max(14, static_cast<int>(roundf(18.0f * fn.scale * pop)));
        int tw = MeasureText(fn.text.c_str(), fontSize);
        int x = static_cast<int>(sp.x) - tw / 2;
        int y = static_cast<int>(sp.y) - fontSize / 2;

        DrawText(fn.text.c_str(), x + 2, y + 2, fontSize, Fade(BLACK, alpha * 0.85f));
        DrawText(fn.text.c_str(), x, y, fontSize, Fade(fn.color, alpha));
    }
}

void DrawEnemyHealthBars(const Game &game)
{
    const World &world = GetActiveZone(game).world;
    const Camera3D &cam = game.camera.playerCamera;
    Vector3 camForward = Vector3Normalize(Vector3Subtract(cam.target, cam.position));
    constexpr float maxBarDistSq = 18.0f * 18.0f;

    for (const auto &enemy : world.enemies)
    {
        if (enemy.state == EnemyState::Dead || enemy.type == EnemyType::Boss)
            continue;
        if (!enemy.isElite && !enemy.isGuarding && enemy.health >= enemy.maxHealth && enemy.staggerTimer <= 0.0f)
            continue;

        Vector3 headWorld = {enemy.position.x, enemy.position.y + enemy.height + 0.35f, enemy.position.z};
        Vector3 toHead = Vector3Subtract(headWorld, cam.position);
        float distSq = Vector3LengthSqr(toHead);
        if (distSq > maxBarDistSq || Vector3DotProduct(toHead, camForward) <= 0.05f)
            continue;

        if (!HasLineOfSight(cam.position, enemy.position, world.obstacles))
            continue;

        Vector2 screenPos = GetWorldToScreen(headWorld, cam);
        const int barW = enemy.isElite ? 82 : 64;
        const int barH = enemy.isElite ? 9 : 7;
        int x = static_cast<int>(screenPos.x) - barW / 2;
        int y = static_cast<int>(screenPos.y) - barH / 2;

        float hpRatio = (enemy.maxHealth > 0.0f) ? Clamp(enemy.health / enemy.maxHealth, 0.0f, 1.0f) : 0.0f;
        Color fillColor = (enemy.staggerTimer > 0.0f)
                              ? GOLD
                              : (enemy.isElite ? Color{255, 130, 30, 255} : RED);

        DrawRectangle(x - 1, y - 1, barW + 2, barH + 2, Fade(BLACK, 0.78f));
        DrawRectangle(x, y, static_cast<int>(barW * hpRatio), barH, fillColor);
        if (enemy.isGuarding)
            DrawRectangleLines(x - 2, y - 2, barW + 4, barH + 4, SKYBLUE);
        else if (enemy.isElite)
            DrawRectangleLines(x - 2, y - 2, barW + 4, barH + 4, GOLD);

        if (enemy.staggerTimer > 0.0f)
        {
            const char *tag = "STAGGERED";
            int tw = MeasureText(tag, 12);
            DrawText(tag, static_cast<int>(screenPos.x) - tw / 2, y - 15, 12, GOLD);
        }
        else if (enemy.isGuarding)
        {
            const char *tag = "SHIELDED";
            int tw = MeasureText(tag, 12);
            DrawText(tag, static_cast<int>(screenPos.x) - tw / 2, y - 15, 12, SKYBLUE);
        }
        else if (enemy.isElite)
        {
            const char *tag = "ELITE";
            int tw = MeasureText(tag, 12);
            DrawText(tag, static_cast<int>(screenPos.x) - tw / 2, y - 16, 12, GOLD);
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

    for (const auto &door : world.doors)
    {
        if (door.isOpen || !IsTileExplored(world, door.gridX, door.gridY))
            continue;
        DrawRectangle(originX + door.gridX * cellPx, originY + door.gridY * cellPx, cellPx, cellPx, GOLD);
    }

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
        else if (pickup.type == ItemType::Bone)
            col = RAYWHITE;
        else if (pickup.type == ItemType::Fang)
            col = LIME;
        DrawCircleV(mp, 2.0f, col);
    }

    for (const auto &tab : world.loreTablets)
    {
        int gx = 0, gy = 0;
        WorldToGrid(grid, tab.position, gx, gy);
        if (!IsTileExplored(world, gx, gy))
            continue;
        Vector2 mp = worldToMap(tab.position);
        DrawCircleV(mp, 2.5f, tab.isRead ? GRAY : Color{150, 220, 255, 255});
    }

    for (const auto &chest : world.chests)
    {
        if (chest.isOpen)
            continue;
        int gx = 0, gy = 0;
        WorldToGrid(grid, chest.position, gx, gy);
        if (!IsTileExplored(world, gx, gy))
            continue;
        Vector2 mp = worldToMap(chest.position);
        Color col = chest.isSecret ? Color{225, 115, 255, 255} : GOLD;
        DrawRectangle(static_cast<int>(mp.x) - 3, static_cast<int>(mp.y) - 3, 6, 6, col);
        DrawRectangleLines(static_cast<int>(mp.x) - 3, static_cast<int>(mp.y) - 3, 6, 6, WHITE);
    }

    if (game.droppedGold.active && game.droppedGold.zoneIndex == game.currentZone)
    {
        Vector2 mp = worldToMap(game.droppedGold.position);
        float pulse = 4.5f + 1.5f * sinf(game.elapsedTime * 5.0f);
        DrawCircleV(mp, pulse, Fade(GOLD, 0.40f));
        DrawCircleV(mp, 2.8f, YELLOW);
    }

    if (world.hasKeeperNpc)
    {
        int gx = 0, gy = 0;
        WorldToGrid(grid, world.keeperPos, gx, gy);
        if (IsTileExplored(world, gx, gy))
        {
            Vector2 mp = worldToMap(world.keeperPos);
            DrawCircleV(mp, 3.6f, Color{145, 235, 255, 255});
            DrawCircleV(mp, 1.8f, WHITE);
        }
    }

    if (world.hasStaffAltar && !world.staffAltarTaken)
    {
        int gx = 0, gy = 0;
        WorldToGrid(grid, world.staffAltarPos, gx, gy);
        if (IsTileExplored(world, gx, gy))
        {
            Vector2 mp = worldToMap(world.staffAltarPos);
            DrawCircleV(mp, 4.2f, ORANGE);
            DrawCircleV(mp, 2.0f, YELLOW);
        }
    }

    for (const auto &portal : world.portals)
    {
        int gx = 0, gy = 0;
        WorldToGrid(grid, portal.position, gx, gy);
        if (!IsTileExplored(world, gx, gy))
            continue;

        Vector2 mp = worldToMap(portal.position);
        DrawCircleV(mp, 3.8f, portal.isReturn ? Color{160, 100, 255, 255} : SKYBLUE);
        DrawCircleV(mp, 1.8f, WHITE);
    }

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

    constexpr float maxEnemyShowSq = 15.0f * 15.0f;
    for (const auto &enemy : world.enemies)
    {
        if (enemy.state == EnemyState::Dead || enemy.type == EnemyType::Boss)
            continue;
        if (Vector3DistanceSqr(enemy.position, game.player.position) > maxEnemyShowSq)
            continue;
        int gx = 0, gy = 0;
        WorldToGrid(grid, enemy.position, gx, gy);
        if (!IsTileExplored(world, gx, gy))
            continue;

        Vector2 mp = worldToMap(enemy.position);
        if (enemy.type == EnemyType::Boss)
            DrawCircleV(mp, 4.2f, Color{255, 40, 110, 255});
        else if (enemy.isElite)
        {
            DrawCircleV(mp, 4.2f, GOLD);
            DrawCircleV(mp, 2.4f, RED);
        }
        else if (enemy.type == EnemyType::CursedGuard)
            DrawCircleV(mp, 3.2f, (enemy.staggerTimer > 0.0f) ? GOLD : Color{255, 95, 45, 255});
        else if (enemy.type == EnemyType::ShadowWraith)
            DrawCircleV(mp, 3.0f, (enemy.staggerTimer > 0.0f) ? GOLD : PURPLE);
        else
            DrawCircleV(mp, 2.8f, (enemy.staggerTimer > 0.0f) ? GOLD : RED);
    }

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

void DrawWeaponHotbar(const Game &game, int screenW, int screenH)
{
    const bool hasStaff = game.player.hasEmberStaff;
    const int slotCount = hasStaff ? 2 : 1;
    const int slotW = 148;
    const int slotH = 30;
    const int gap = 10;
    const int totalW = slotW * slotCount + gap * (slotCount - 1);
    const int startX = (screenW - totalW) / 2;
    const int startY = screenH - slotH - 14;

    const char *labels[2] = {"[1] Ashen Sword", "[2] Ember Staff"};
    for (int i = 0; i < slotCount; ++i)
    {
        int x = startX + i * (slotW + gap);
        bool active = (static_cast<int>(game.weapon.activeType) == i);
        Color bg = active ? Fade(Color{38, 30, 18, 255}, 0.86f) : Fade(Color{10, 12, 16, 255}, 0.56f);
        Color border = active ? GOLD : Fade(Color{110, 105, 95, 255}, 0.55f);
        Color txtCol = active ? GOLD : Color{185, 182, 175, 255};

        DrawRectangle(x, startY, slotW, slotH, bg);
        DrawRectangleLines(x, startY, slotW, slotH, border);

        int tw = UiMeasure(labels[i], 15);
        UiText(labels[i], x + (slotW - tw) / 2, startY + 7, 15, txtCol);
    }

    if (game.weapon.activeType == WeaponType::EmberStaff && game.player.staffUpgradeLevel > 0)
    {
        DrawCenteredText(TextFormat("Ember Staff +%d", game.player.staffUpgradeLevel),
                         startY - 19, 14, ORANGE);
    }
    else if (game.weapon.activeType == WeaponType::Sword && game.player.meleeUpgradeLevel > 0)
    {
        DrawCenteredText(TextFormat("Ashen Sword +%d", game.player.meleeUpgradeLevel),
                         startY - 19, 14, GOLD);
    }
}

void DrawHUD(const Game &game)
{
    const ZoneState &zone = GetActiveZone(game);
    const World &world = zone.world;
    const Player &player = game.player;
    int screenW = GetScreenWidth();
    int screenH = GetScreenHeight();

    DrawEnemyHealthBars(game);
    DrawFloatingNumbers(game);

    // Top-center Boss Health Bar when Boss is active in the current zone
    for (const auto &enemy : world.enemies)
    {
        if (enemy.type == EnemyType::Boss && enemy.state != EnemyState::Dead &&
            (enemy.state != EnemyState::Idle || enemy.health < enemy.maxHealth))
        {
            const int bw = 460;
            const int bh = 20;
            const int bx = (screenW - bw) / 2;
            const int by = 52;
            float ratio = (enemy.maxHealth > 0.0f) ? Clamp(enemy.health / enemy.maxHealth, 0.0f, 1.0f) : 0.0f;
            const char *title = (enemy.bossPhase >= 2)
                                    ? "WARDEN OF THE TIDE  [PHASE II - ENRAGED]"
                                    : "WARDEN OF THE TIDE  [PHASE I]";
            DrawCenteredText(title, by - 22, 18, (enemy.bossPhase >= 2) ? Color{255, 95, 110, 255} : GOLD);
            DrawRectangle(bx - 2, by - 2, bw + 4, bh + 4, Fade(BLACK, 0.80f));
            DrawRectangle(bx, by, static_cast<int>(bw * ratio), bh,
                          (enemy.bossPhase >= 2) ? Color{215, 30, 75, 255} : Color{165, 35, 125, 255});
            DrawRectangleLines(bx - 2, by - 2, bw + 4, bh + 4, GOLD);
            DrawCenteredText(TextFormat("%.0f / %.0f", enemy.health, enemy.maxHealth), by + 2, 15, WHITE);
            break;
        }
    }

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

    // Center crosshair + combo dots (for melee) / aim reticle (for crossbow)
    int midX = screenW / 2;
    int midY = screenH / 2;
    Color crosshairColor = WHITE;
    if (player.isBlocking)
        crosshairColor = (player.parryTimer > 0.0f) ? GOLD : SKYBLUE;
    else if (game.hitIndicatorTimer > 0.0f)
        crosshairColor = ORANGE;
    else if (game.weapon.activeType == WeaponType::EmberStaff)
        crosshairColor = Color{255, 175, 85, 255};

    DrawCircle(midX, midY, 2.8f, Fade(BLACK, 0.55f));
    DrawCircle(midX, midY, 1.7f, crosshairColor);

    if (player.isBlocking)
        DrawCircleLines(midX, midY, 9.0f, crosshairColor);

    if (IsMeleeWeapon(game.weapon) && game.weapon.comboIndex > 0 && game.weapon.comboTimer <= game.weapon.comboResetTime)
    {
        for (int i = 0; i < 3; ++i)
        {
            int dotX = midX - 10 + i * 10;
            int dotY = midY + 14;
            bool active = (i < game.weapon.comboIndex);
            bool finisherReady = (game.weapon.comboIndex == 2 && i == 2);
            Color c = finisherReady ? GOLD : (active ? WHITE : Fade(GRAY, 0.5f));
            DrawCircle(dotX, dotY, finisherReady ? 2.6f : 2.0f, c);
        }
    }

    // Status toast notification (top-center)
    if (game.statusToastTimer > 0.0f && !game.statusToast.empty())
    {
        float alpha = Clamp(game.statusToastTimer / 0.4f, 0.0f, 1.0f);
        int tw = MeasureText(game.statusToast.c_str(), 18);
        DrawRectangle((screenW - tw) / 2 - 12, 16, tw + 24, 30, Fade(BLACK, 0.65f * alpha));
        DrawCenteredText(game.statusToast.c_str(), 22, 18, Fade(GOLD, alpha));
    }

    // Minimalist Sculpted Health & Mana bars (bottom-left)
    const int barX = 18;
    const int barW = 224;
    const int hpBarH = 18;
    const int mpBarH = 11;
    const int mpBarY = screenH - 26;
    const int hpBarY = mpBarY - hpBarH - 5;

    float hpRatio = (player.maxHealth > 0.0f) ? Clamp(player.health / player.maxHealth, 0.0f, 1.0f) : 0.0f;
    DrawRectangle(barX, hpBarY, barW, hpBarH, Fade(Color{12, 10, 14, 255}, 0.78f));
    DrawRectangle(barX + 2, hpBarY + 2, static_cast<int>((barW - 4) * hpRatio), hpBarH - 4, Color{168, 28, 34, 255});
    DrawRectangleLines(barX, hpBarY, barW, hpBarH, Fade(GOLD, 0.58f));
    UiText(TextFormat("%.0f / %.0f", player.health, player.maxHealth), barX + 8, hpBarY + 1, 14, RAYWHITE);

    float mpRatio = (player.maxMana > 0.0f) ? Clamp(player.mana / player.maxMana, 0.0f, 1.0f) : 0.0f;
    DrawRectangle(barX, mpBarY, barW, mpBarH, Fade(Color{10, 12, 18, 255}, 0.78f));
    DrawRectangle(barX + 2, mpBarY + 2, static_cast<int>((barW - 4) * mpRatio), mpBarH - 4, Color{42, 118, 215, 255});
    DrawRectangleLines(barX, mpBarY, barW, mpBarH, Fade(Color{110, 165, 235, 255}, 0.45f));

    // Compact Quickstep Dodge pip beside bars
    const int dodgeX = barX + barW + 8;
    const int dodgeY = hpBarY + 3;
    const int dodgeW = 82;
    const int dodgeH = 26;
    float dodgeReadyRatio = 1.0f - Clamp(player.dodgeCooldown / 1.15f, 0.0f, 1.0f);
    bool dodgeReady = (player.dodgeCooldown <= 0.0f);
    DrawRectangle(dodgeX, dodgeY, dodgeW, dodgeH, Fade(Color{12, 14, 20, 255}, 0.72f));
    DrawRectangle(dodgeX + 2, dodgeY + 2, static_cast<int>((dodgeW - 4) * dodgeReadyRatio), dodgeH - 4,
                  dodgeReady ? Fade(Color{70, 165, 215, 255}, 0.52f) : Fade(GRAY, 0.30f));
    DrawRectangleLines(dodgeX, dodgeY, dodgeW, dodgeH, dodgeReady ? Fade(SKYBLUE, 0.72f) : Fade(DARKGRAY, 0.55f));
    UiText("[Q] STEP", dodgeX + 10, dodgeY + 5, 13, dodgeReady ? RAYWHITE : GRAY);

    // Clean 1-line survival pouch readout (Gold, Flasks, Fuel, Key)
    UiText(TextFormat("Gold: %d   |   [H] %d   [J] %d   Fuel: %d   Key: %d",
                      GetItemCount(player, ItemType::Gold),
                      GetItemCount(player, ItemType::HealthPotion),
                      GetItemCount(player, ItemType::ManaPotion),
                      GetItemCount(player, ItemType::Fuel),
                      GetItemCount(player, ItemType::Key)),
           barX, hpBarY - 22, 14, Color{225, 208, 172, 255});

    // Weapon hotbar (bottom-center)
    DrawWeaponHotbar(game, screenW, screenH);

    // Center interaction prompt
    switch (game.interactHint)
    {
    case InteractHint::BloodstainRecover:
        DrawCenteredText(TextFormat("[E] Reclaim Lost Gold (%d Gold)", game.droppedGold.amount), midY + 42, 20, GOLD);
        break;
    case InteractHint::StaffAltarClaim:
        DrawCenteredText("[E] Claim the Sacred Ember Staff", midY + 42, 21, ORANGE);
        break;
    case InteractHint::KeeperTalk:
        DrawCenteredText("[E] Speak with Marrow, the Last Ash-Keeper", midY + 42, 19, Color{150, 230, 255, 255});
        break;
    case InteractHint::ChestCanOpen:
        DrawCenteredText("[E] Open Treasure Chest", midY + 42, 20, GOLD);
        break;
    case InteractHint::LoreTabletRead:
        DrawCenteredText("[E] Read Ancient Inscription", midY + 42, 19, Color{155, 225, 255, 255});
        break;
    case InteractHint::BrazierCanLight:
        DrawCenteredText("[E] Kindle Brazier (1 Fuel)", midY + 42, 19, ORANGE);
        break;
    case InteractHint::BrazierNeedFuel:
        DrawCenteredText("Unlit Brazier - Requires Fuel", midY + 42, 18, LIGHTGRAY);
        break;
    case InteractHint::BrazierRainBlocked:
        DrawCenteredText("Rain Drowns the Flame!", midY + 42, 19, SKYBLUE);
        break;
    case InteractHint::DoorCanOpen:
        DrawCenteredText("[E] Unlock Iron Gate (1 Key)", midY + 42, 19, YELLOW);
        break;
    case InteractHint::DoorNeedKey:
        DrawCenteredText("Locked Iron Gate - Requires Brass Key", midY + 42, 18, ORANGE);
        break;
    case InteractHint::Portal:
        DrawCenteredText("[E] Step Through the Rift", midY + 42, 20, SKYBLUE);
        break;
    case InteractHint::None:
        break;
    }

    // Top-left: ONLY show Lost Gold Bloodstain warning when active (minimalist diegetic HUD!)
    if (game.droppedGold.active)
    {
        const char *lostZoneName = (game.droppedGold.zoneIndex >= 0 &&
                                    game.droppedGold.zoneIndex < static_cast<int>(game.zones.size()) &&
                                    game.zones[static_cast<size_t>(game.droppedGold.zoneIndex)].initialized)
                                       ? game.zones[static_cast<size_t>(game.droppedGold.zoneIndex)].world.theme.name
                                       : "Realm";
        DrawRectangle(14, 14, 248, 28, Fade(Color{36, 22, 8, 255}, 0.84f));
        DrawRectangleLines(14, 14, 248, 28, GOLD);
        UiText(TextFormat("BLOODSTAIN: %dg (%s)", game.droppedGold.amount, lostZoneName),
               22, 20, 14, GOLD);
    }

    // Cinematic Zone Arrival Banner (upper-center fade-in / fade-out)
    if (game.zoneBannerTimer > 0.0f)
    {
        const ZoneStoryInfo &info = GetZoneStoryInfo(game.currentZone);
        float alpha = 1.0f;
        if (game.zoneBannerTimer > 3.2f)
            alpha = Clamp((3.8f - game.zoneBannerTimer) / 0.6f, 0.0f, 1.0f);
        else if (game.zoneBannerTimer < 0.8f)
            alpha = Clamp(game.zoneBannerTimer / 0.8f, 0.0f, 1.0f);

        int by = screenH / 5;
        DrawRectangle(0, by - 14, screenW, 74, Fade(BLACK, 0.52f * alpha));
        DrawCenteredText(TextFormat("%s  %s", info.romanNumeral, info.title), by - 4, 30, Fade(GOLD, alpha));
        DrawCenteredText(info.subtitle, by + 32, 16, Fade(LIGHTGRAY, alpha));
    }

    // Narrative / Boss Dialogue Subtitle Bar (bottom-center above weapon hotbar)
    if (game.dialogueTimer > 0.0f && !game.dialogueText.empty())
    {
        float alpha = Clamp(game.dialogueTimer / 0.6f, 0.0f, 1.0f);
        int dw = UiMeasure(game.dialogueText.c_str(), 18);
        int dx = (screenW - dw) / 2 - 18;
        int dy = screenH - 122;
        DrawRectangle(dx, dy, dw + 36, 34, Fade(Color{12, 10, 16, 255}, 0.82f * alpha));
        DrawRectangleLines(dx, dy, dw + 36, 34, Fade(GOLD, 0.55f * alpha));
        DrawCenteredText(game.dialogueText.c_str(), dy + 8, 18, Fade(Color{245, 225, 185, 255}, alpha));
    }

    // Top-right: Sleek minimalist Realm + Time Pill (all detailed stats live in [Tab] Codex!)
    int hours = static_cast<int>(game.clock.timeOfDay) % 24;
    int minutes = static_cast<int>((game.clock.timeOfDay - static_cast<float>(hours)) * 60.0f) % 60;
    Color phaseColor = (game.lighting.phase == TimePhase::Night)
                           ? Color{155, 200, 255, 255}
                           : ((game.lighting.phase == TimePhase::Dawn || game.lighting.phase == TimePhase::Dusk)
                                  ? ORANGE
                                  : Color{235, 220, 175, 255});

    const char *realmText = (game.ngPlusLevel > 0)
                                ? TextFormat("%s (NG+%d)  ·  %02d:%02d", world.theme.name, game.ngPlusLevel, hours, minutes)
                                : TextFormat("%s  ·  %02d:%02d", world.theme.name, hours, minutes);
    int rw = UiMeasure(realmText, 16);
    int pillW = std::max(210, rw + 28);
    int pillX = screenW - pillW - 14;
    DrawRectangle(pillX, 12, pillW, 46, Fade(Color{10, 12, 18, 255}, 0.62f));
    DrawRectangleLines(pillX, 12, pillW, 46, Fade(GOLD, 0.36f));
    UiText(realmText, pillX + (pillW - rw) / 2, 17, 16, phaseColor);

    const char *subHint = "[Tab] Codex   ·   [ESC] Menu";
    int sw = UiMeasure(subHint, 12);
    UiText(subHint, pillX + (pillW - sw) / 2, 38, 12, Color{165, 175, 192, 255});

    // Always-on Fog-of-War Minimap (bottom-right)
    const int mapSize = 192;
    const int mapX = screenW - mapSize - 10;
    const int mapY = screenH - mapSize - 10;
    DrawMinimap(game, mapX, mapY, mapSize);

    if (game.playerInFirelight)
    {
        const char *wardText = game.lighting.isNight
                                   ? "FIRELIGHT (+25% Night DMG)  [C] Craft"
                                   : "WARM FIRELIGHT  [C] Craft";
        int w = MeasureText(wardText, 15);
        int wardY = mapY - 32;
        DrawRectangle(screenW - w - 26, wardY, w + 16, 26, Fade(BLACK, 0.65f));
        DrawText(wardText, screenW - w - 18, wardY + 5, 15, GOLD);
    }
}

void DrawCraftingOverlay(const Game &game)
{
    int screenW = GetScreenWidth();
    int screenH = GetScreenHeight();
    DrawRectangle(0, 0, screenW, screenH, Fade(BLACK, 0.74f));

    const int boxW = 620;
    const int boxH = 430;
    const int bx = (screenW - boxW) / 2;
    const int by = (screenH - boxH) / 2;

    DrawRectangle(bx, by, boxW, boxH, Color{16, 17, 24, 248});
    DrawRectangleLines(bx, by, boxW, boxH, GOLD);

    DrawCenteredText("SHRINE OF EMBER", by + 16, 28, GOLD);
    DrawCenteredText(TextFormat("Carried Gold: %d   |   Max HP: %.0f   |   Ward: -%d%% DMG",
                                GetItemCount(game.player, ItemType::Gold),
                                game.player.maxHealth,
                                game.player.armorUpgradeLevel * 10),
                     by + 50, 16, SKYBLUE);

    int count = GetCraftRecipeCount();
    for (int i = 0; i < count; ++i)
    {
        const CraftRecipe &r = GetCraftRecipe(i);
        bool maxed = IsCraftRecipeMaxed(game.player, i);
        bool canCraft = CanCraftRecipe(game.player, i);
        int curLv = GetCraftRecipeLevel(game.player, i);
        int goldCost = GetCraftRecipeGoldCost(game.player, i);

        int ry = by + 82 + i * 44;
        Color rowBg = canCraft ? Color{34, 36, 46, 238} : Color{22, 22, 28, 215};
        Color border = canCraft ? Color{195, 155, 65, 225} : Color{56, 58, 68, 200};
        DrawRectangle(bx + 20, ry, boxW - 40, 38, rowBg);
        DrawRectangleLines(bx + 20, ry, boxW - 40, 38, border);

        const char *title = (r.maxLevel > 0)
                                ? TextFormat("[%d] %s  (Lv.%d/%d)", i + 1, r.name, curLv, r.maxLevel)
                                : TextFormat("[%d] %s", i + 1, r.name);
        const char *costLabel = maxed ? "MAXED" : TextFormat("%d Gold", goldCost);

        Color nameCol = maxed ? GRAY : (canCraft ? WHITE : LIGHTGRAY);
        Color costCol = maxed ? GRAY : (canCraft ? GOLD : Color{165, 95, 85, 255});

        DrawText(title, bx + 32, ry + 5, 16, nameCol);
        DrawText(r.effectText, bx + 32, ry + 22, 12, Color{165, 172, 185, 255});

        int cw = MeasureText(costLabel, 16);
        DrawText(costLabel, bx + boxW - cw - 34, ry + 11, 16, costCol);
    }

    DrawCenteredText("Press [1-7] to Offer Gold  |  [C] or [RMB] to Step Back", by + boxH - 28, 16, LIGHTGRAY);
}

void DrawLoreOverlay(const Game &game)
{
    int screenW = GetScreenWidth();
    int screenH = GetScreenHeight();
    DrawRectangle(0, 0, screenW, screenH, Fade(BLACK, 0.78f));

    const LoreEntry &entry = GetLoreEntry(game.activeLoreId);
    const int boxW = 600;
    const int boxH = 320;
    const int bx = (screenW - boxW) / 2;
    const int by = (screenH - boxH) / 2;

    DrawRectangle(bx, by, boxW, boxH, Color{16, 18, 26, 250});
    DrawRectangleLines(bx, by, boxW, boxH, Color{150, 215, 255, 255});
    DrawRectangleLines(bx + 4, by + 4, boxW - 8, boxH - 8, Fade(GOLD, 0.45f));

    DrawCenteredText("ANCIENT INSCRIPTION", by + 18, 14, Color{150, 215, 255, 255});
    DrawCenteredText(entry.title, by + 42, 24, GOLD);
    DrawLine(bx + 50, by + 76, bx + boxW - 50, by + 76, Fade(GOLD, 0.45f));

    DrawWrappedCenteredText(entry.body, screenW / 2, by + 96, boxW - 76, 17, RAYWHITE);
    DrawWrappedCenteredText(entry.footnote, screenW / 2, by + boxH - 88, boxW - 90, 15, Color{225, 190, 130, 255});

    DrawCenteredText("[E] / [SPACE] / [CLICK] Close Inscription", by + boxH - 30, 15, GRAY);
}

void DrawIntroOverlay()
{
    int screenW = GetScreenWidth();
    int screenH = GetScreenHeight();
    DrawRectangle(0, 0, screenW, screenH, Color{8, 10, 15, 255});

    int topY = screenH / 2 - 170;
    DrawCenteredText("NIGHTTIDE", topY, 48, GOLD);
    DrawCenteredText("CHRONICLE OF THE DROWNED COAST", topY + 54, 16, Color{150, 195, 235, 255});
    DrawLine(screenW / 2 - 220, topY + 84, screenW / 2 + 220, topY + 84, Fade(GOLD, 0.45f));

    int py = topY + 108;
    for (int i = 0; i < GetIntroParagraphCount(); ++i)
    {
        DrawWrappedCenteredText(GetIntroParagraph(i), screenW / 2, py, 640, 18, Color{225, 222, 214, 255});
        py += 82;
    }

    DrawCenteredText("PRESS [SPACE] OR CLICK TO CARRY THE EMBER", screenH - 72, 20, GOLD);
}

void DrawPauseOverlay(const Game &game)
{
    int screenW = GetScreenWidth();
    int screenH = GetScreenHeight();
    DrawRectangle(0, 0, screenW, screenH, Fade(BLACK, 0.76f));

    const int boxW = 500;
    const int boxH = 432;
    const int bx = (screenW - boxW) / 2;
    const int by = (screenH - boxH) / 2;

    DrawRectangle(bx, by, boxW, boxH, Color{14, 16, 24, 248});
    DrawRectangleLines(bx, by, boxW, boxH, GOLD);
    DrawRectangleLines(bx + 4, by + 4, boxW - 8, boxH - 8, Fade(GOLD, 0.35f));

    DrawCenteredText("PILGRIMAGE PAUSED", by + 20, 30, GOLD);
    DrawLine(bx + 36, by + 60, bx + boxW - 36, by + 60, Fade(GOLD, 0.40f));

    int sensPct = static_cast<int>(roundf((game.mouseSensitivity / 0.0025f) * 100.0f));
    int volPct = static_cast<int>(roundf(game.audio.masterVolume * 100.0f));

    int rowY = by + 78;
    DrawText("[ESC / 1]  Resume Pilgrimage", bx + 42, rowY, 19, GREEN);
    rowY += 40;
    DrawText(TextFormat("[2 / 3]    Mouse Sensitivity:  %d%%", sensPct), bx + 42, rowY, 18, WHITE);
    rowY += 36;
    DrawText(TextFormat("[4 / 5]    Master Audio Volume:  %d%%", volPct), bx + 42, rowY, 18, WHITE);
    rowY += 36;
    DrawText(TextFormat("[9 / V]    Visual: %s", GetVisualModeName(game.visualMode)), bx + 42, rowY, 17, Color{155, 225, 255, 255});
    rowY += 42;
    DrawText("[6]        Save Game Now", bx + 42, rowY, 18, GOLD);
    rowY += 36;
    DrawText("[7]        Return to Title Screen", bx + 42, rowY, 18, SKYBLUE);
    rowY += 36;
    DrawText("[8]        Quit NIGHTTIDE", bx + 42, rowY, 18, Color{235, 105, 95, 255});

    DrawCenteredText("Press [F8] in-game anytime to switch Bloom / PS1 Retro style!", by + boxH - 34, 13, GRAY);
}

void DrawNpcDialogueOverlay(const Game &game)
{
    int screenW = GetScreenWidth();
    int screenH = GetScreenHeight();
    DrawRectangle(0, 0, screenW, screenH, Fade(BLACK, 0.72f));

    KeeperDialogue dlg = GetKeeperDialogue(game.highestZoneReached, game.bossDefeated, game.ngPlusLevel);
    const int boxW = 640;
    const int boxH = 330;
    const int bx = (screenW - boxW) / 2;
    const int by = (screenH - boxH) / 2;

    DrawRectangle(bx, by, boxW, boxH, Color{14, 18, 26, 248});
    DrawRectangleLines(bx, by, boxW, boxH, Color{145, 230, 255, 255});
    DrawRectangleLines(bx + 4, by + 4, boxW - 8, boxH - 8, Fade(GOLD, 0.40f));

    DrawCenteredText(dlg.stageLabel, by + 18, 14, Color{145, 230, 255, 255});
    DrawCenteredText(dlg.speaker, by + 40, 24, GOLD);
    DrawLine(bx + 44, by + 74, bx + boxW - 44, by + 74, Fade(Color{145, 230, 255, 255}, 0.45f));

    DrawWrappedCenteredText(dlg.line1, screenW / 2, by + 92, boxW - 72, 17, RAYWHITE);
    DrawWrappedCenteredText(dlg.line2, screenW / 2, by + 172, boxW - 72, 17, Color{225, 220, 205, 255});
    DrawWrappedCenteredText(dlg.hint, screenW / 2, by + boxH - 68, boxW - 84, 14, GOLD);

    DrawCenteredText("[E] / [SPACE] / [CLICK] Farewell", by + boxH - 28, 15, GRAY);
}

void DrawCodexOverlay(const Game &game)
{
    int screenW = GetScreenWidth();
    int screenH = GetScreenHeight();
    DrawRectangle(0, 0, screenW, screenH, Fade(BLACK, 0.80f));

    const int boxW = 860;
    const int boxH = 520;
    const int bx = (screenW - boxW) / 2;
    const int by = (screenH - boxH) / 2;

    DrawRectangle(bx, by, boxW, boxH, Color{13, 15, 22, 250});
    DrawRectangleLines(bx, by, boxW, boxH, GOLD);

    DrawCenteredText("PILGRIM'S CODEX & JOURNEY LOG", by + 14, 24, GOLD);

    // Current Objective banner
    const char *obj = GetCurrentObjectiveText(game.currentZone, game.highestZoneReached,
                                              game.bossDefeated, game.ngPlusLevel);
    DrawRectangle(bx + 20, by + 48, boxW - 40, 44, Color{22, 26, 38, 240});
    DrawRectangleLines(bx + 20, by + 48, boxW - 40, 44, Color{120, 185, 235, 220});
    DrawText("CURRENT OBJECTIVE:", bx + 32, by + 54, 13, SKYBLUE);
    DrawText(obj, bx + 32, by + 71, 14, WHITE);

    // Left column: 12-entry Ancient Lore list
    const int listX = bx + 20;
    const int listY = by + 104;
    const int listW = 310;
    const int rowH = 30;
    DrawText(TextFormat("ANCIENT INSCRIPTIONS (%d / %d)", CountDiscoveredLore(game),
                        static_cast<int>(LORE_ENTRY_COUNT)),
             listX, listY - 2, 13, GOLD);

    for (int i = 0; i < static_cast<int>(LORE_ENTRY_COUNT); ++i)
    {
        int ry = listY + 16 + i * rowH;
        bool selected = (i == game.codexSelectedLore);
        bool unlocked = IsLoreDiscovered(game, i);
        const LoreEntry &entry = GetLoreEntry(i);

        Color bg = selected ? Color{44, 38, 24, 245} : Color{20, 22, 30, 225};
        Color border = selected ? GOLD : Color{54, 58, 72, 180};
        DrawRectangle(listX, ry, listW, rowH - 3, bg);
        DrawRectangleLines(listX, ry, listW, rowH - 3, border);

        const char *label = unlocked
                                ? TextFormat("%02d. %s", i + 1, entry.title)
                                : TextFormat("%02d. [Undiscovered - Zone %d]", i + 1, entry.zoneIndex + 1);
        DrawText(label, listX + 8, ry + 7, 13, unlocked ? (selected ? GOLD : WHITE) : GRAY);
    }

    // Right panel: Selected Lore detail + Pilgrim stats
    const int detX = listX + listW + 18;
    const int detY = listY + 16;
    const int detW = boxW - (detX - bx) - 20;
    const int detH = 266;
    DrawRectangle(detX, detY, detW, detH, Color{18, 20, 28, 240});
    DrawRectangleLines(detX, detY, detW, detH, Color{120, 185, 235, 190});

    int selId = std::max(0, std::min(static_cast<int>(LORE_ENTRY_COUNT) - 1, game.codexSelectedLore));
    if (IsLoreDiscovered(game, selId))
    {
        const LoreEntry &entry = GetLoreEntry(selId);
        DrawText(entry.title, detX + 18, detY + 16, 20, GOLD);
        DrawText(GetZoneStoryInfo(entry.zoneIndex).title, detX + 18, detY + 42, 13, SKYBLUE);
        DrawLine(detX + 18, detY + 62, detX + detW - 18, detY + 62, Fade(GOLD, 0.35f));
        DrawWrappedCenteredText(entry.body, detX + detW / 2, detY + 76, detW - 38, 16, RAYWHITE);
        DrawWrappedCenteredText(entry.footnote, detX + detW / 2, detY + detH - 66, detW - 44, 14,
                                Color{225, 190, 130, 255});
    }
    else
    {
        const LoreEntry &entry = GetLoreEntry(selId);
        DrawWrappedCenteredText("INSCRIPTION NOT YET UNCOVERED", detX + detW / 2, detY + 96, detW - 40, 18, GRAY);
        DrawWrappedCenteredText(
            TextFormat("Explore %s to locate this glowing stone tablet and earn +15 Gold.",
                       GetZoneStoryInfo(entry.zoneIndex).title),
            detX + detW / 2, detY + 132, detW - 48, 15, LIGHTGRAY);
    }

    // Bottom-right Pilgrim stats card
    const int statY = detY + detH + 12;
    const int statH = 80;
    DrawRectangle(detX, statY, detW, statH, Color{20, 22, 30, 240});
    DrawRectangleLines(detX, statY, detW, statH, Fade(GOLD, 0.55f));
    DrawText(TextFormat("Cycle: %s   |   Foes Slain: %d   |   Deaths: %d   |   Secrets: %d",
                        game.ngPlusLevel > 0 ? TextFormat("NG+%d", game.ngPlusLevel) : "NG",
                        game.totalKills, game.deathCount, game.secretsFound),
             detX + 14, statY + 16, 15, WHITE);
    DrawText(TextFormat("Blade +%d (%d%%)   Staff +%d (%d%%)   Vitality +%d   Iron Ward -%d%%",
                        game.player.meleeUpgradeLevel,
                        static_cast<int>(roundf(GetMeleeDamageMultiplier(game.player) * 100.0f)),
                        game.player.staffUpgradeLevel,
                        static_cast<int>(roundf(GetStaffDamageMultiplier(game.player) * 100.0f)),
                        game.player.vitalityUpgradeLevel,
                        game.player.armorUpgradeLevel * 10),
             detX + 14, statY + 46, 14, GOLD);

    DrawCenteredText("[W/S] or [UP/DOWN] Browse Lore   |   [Tab] / [ESC] Close Codex", by + boxH - 26, 15, LIGHTGRAY);
}

void DrawTitleOverlay()
{
    int screenW = GetScreenWidth();
    int screenH = GetScreenHeight();
    DrawRectangle(0, 0, screenW, screenH, Fade(Color{8, 10, 16, 255}, 0.46f));
    DrawRectangleGradientV(0, 0, screenW, screenH / 3, Fade(BLACK, 0.55f), Fade(BLACK, 0.0f));
    DrawRectangleGradientV(0, (screenH * 2) / 3, screenW, screenH / 3 + 2, Fade(BLACK, 0.0f), Fade(BLACK, 0.72f));

    int centerY = screenH / 2;
    DrawCenteredText("NIGHTTIDE", centerY - 118, 64, GOLD);
    DrawCenteredText("DARK FANTASY PILGRIMAGE", centerY - 52, 18, Color{205, 195, 175, 255});
    DrawCenteredText("WASD: Move  |  Q: Quickstep Dodge  |  Space: Jump  |  E: Interact  |  H/J: Flasks", centerY - 8, 17, SKYBLUE);
    DrawCenteredText("1: Ashen Longsword  |  2: Ember Staff (Discover)  |  LMB: Attack  |  RMB: Parry", centerY + 18, 17, GOLD);
    DrawCenteredText("[C] Shrine of Ember (in Firelight)  |  [Tab] Codex  |  [ESC] Pause & Settings", centerY + 44, 16, ORANGE);
    if (HasSaveFile())
    {
        DrawCenteredText("PRESS ENTER OR CLICK TO CONTINUE SAVED RUN", centerY + 88, 22, GREEN);
        DrawCenteredText("PRESS [N] TO START A NEW GAME", centerY + 118, 18, WHITE);
    }
    else
    {
        DrawCenteredText("PRESS ENTER OR CLICK TO START", centerY + 90, 24, WHITE);
    }
}

void DrawBossCutsceneOverlay(const Game &game)
{
    int screenH = GetScreenHeight();
    float alpha = Clamp(sinf((1.0f - Clamp(game.bossCutsceneTimer / 2.6f, 0.0f, 1.0f)) * PI) * 1.45f, 0.0f, 1.0f);
    DrawCenteredText("SER ALDRIC", screenH - 170, 42, Fade(GOLD, alpha));
    DrawCenteredText("WARDEN OF THE TIDE", screenH - 122, 20, Fade(Color{195, 215, 235, 255}, alpha));
    if (!game.dialogueText.empty())
        DrawWrappedCenteredText(game.dialogueText.c_str(), GetScreenWidth() / 2, screenH - 80, 760, 17, Fade(RAYWHITE, alpha));
}

void DrawVictoryOverlay(const Game &game)
{
    int screenW = GetScreenWidth();
    int screenH = GetScreenHeight();
    DrawRectangle(0, 0, screenW, screenH, Fade(BLACK, 0.78f));

    int totalLit = 0;
    for (const auto &z : game.zones)
    {
        if (z.initialized)
            totalLit += CountLitBraziers(z.world);
    }
    int loreFound = CountDiscoveredLore(game);
    char rank = ComputePilgrimRank(game.deathCount, loreFound, game.secretsFound, game.ngPlusLevel);
    Color rankCol = (rank == 'S') ? GOLD : ((rank == 'A') ? Color{150, 230, 255, 255} : ((rank == 'B') ? GREEN : LIGHTGRAY));

    int centerY = screenH / 2;
    DrawCenteredText("THE BEACON BURNS AGAIN", centerY - 144, 46, GOLD);
    DrawCenteredText(TextFormat("PILGRIM RANK: %c   %s", rank,
                                game.ngPlusLevel > 0 ? TextFormat("[CYCLE NG+%d]", game.ngPlusLevel) : "[FIRST VIGIL]"),
                     centerY - 90, 24, rankCol);
    DrawWrappedCenteredText(
        "Ser Aldric's hollow vigil ends at last. As you raise your ember to the shattered lens, golden fire roars across the black sea - and the Nighttide recedes from Oakhaven's shores.",
        screenW / 2, centerY - 48, 640, 18, SKYBLUE);
    DrawCenteredText(TextFormat("Days Survived: %d   |   Deaths: %d   |   Braziers Lit: %d",
                                game.clock.dayCount, game.deathCount, totalLit),
                     centerY + 34, 18, WHITE);
    DrawCenteredText(TextFormat("Foes Slain: %d   |   Lore Uncovered: %d / %d   |   Secrets Found: %d",
                                game.totalKills, loreFound, static_cast<int>(LORE_ENTRY_COUNT), game.secretsFound),
                     centerY + 62, 17, GOLD);
    DrawCenteredText(TextFormat("[G] Enter NIGHTTIDE NG+%d (Keep Upgrades, Fiercer Foes)", game.ngPlusLevel + 1),
                     centerY + 104, 21, Color{255, 170, 75, 255});
    DrawCenteredText("[SPACE] Keep Exploring   |   [ENTER] Fresh New Pilgrimage", centerY + 136, 18, LIGHTGRAY);
}

void DrawDeadSceneOverlay(const Game &game)
{
    int screenW = GetScreenWidth();
    int screenH = GetScreenHeight();

    float fade = Clamp(game.deadTimer / 1.8f, 0.0f, 0.88f);
    DrawRectangle(0, 0, screenW, screenH, Fade(MAROON, fade * 0.55f));
    DrawRectangle(0, 0, screenW, screenH, Fade(BLACK, fade));

    int centerY = screenH / 2;
    float textAlpha = Clamp(game.deadTimer / 0.7f, 0.0f, 1.0f);
    DrawCenteredText("YOU DIED", centerY - 46, 56, Fade(RED, textAlpha));
    if (game.droppedGold.active && game.droppedGold.amount > 0)
    {
        DrawCenteredText(TextFormat("%d Gold lies where you fell — return to reclaim it!", game.droppedGold.amount),
                         centerY + 22, 19, Fade(GOLD, textAlpha));
    }
    else
    {
        DrawCenteredText("The Tide claims the fallen. The guardians stir once more...",
                         centerY + 22, 18, Fade(LIGHTGRAY, textAlpha));
    }
    if (game.deadTimer >= 1.0f)
        DrawCenteredText("Rising at zone entrance... [Space]", centerY + 56, 18, Fade(GRAY, textAlpha));
}
} // namespace

void InitGameUI()
{
    static constexpr const char *FONT_CANDIDATES[3] = {
        "assets/fonts/theme.ttf",
        "assets/fonts/font.ttf",
        "C:/Windows/Fonts/georgia.ttf"};

    g_hasCustomFont = false;
    for (const char *path : FONT_CANDIDATES)
    {
        if (FileExists(path))
        {
            g_uiFont = LoadFontEx(path, 40, nullptr, 0);
            if (g_uiFont.texture.id != 0)
            {
                SetTextureFilter(g_uiFont.texture, TEXTURE_FILTER_BILINEAR);
                g_hasCustomFont = true;
                break;
            }
        }
    }
}

void UnloadGameUI()
{
    if (g_hasCustomFont && g_uiFont.texture.id != 0)
        UnloadFont(g_uiFont);
    g_uiFont = {};
    g_hasCustomFont = false;
}

void DrawGameUI(const Game &game)
{
    if (game.state == GameState::Paused)
        DrawFPS(12, 12);
    switch (game.state)
    {
    case GameState::Title:
        DrawTitleOverlay();
        break;
    case GameState::Intro:
        DrawIntroOverlay();
        break;
    case GameState::Playing:
        if (game.bossCutsceneTimer > 0.0f)
            DrawBossCutsceneOverlay(game);
        else
            DrawHUD(game);
        break;
    case GameState::Paused:
        DrawHUD(game);
        DrawPauseOverlay(game);
        break;
    case GameState::Crafting:
        DrawHUD(game);
        DrawCraftingOverlay(game);
        break;
    case GameState::ReadingLore:
        DrawHUD(game);
        DrawLoreOverlay(game);
        break;
    case GameState::Codex:
        DrawHUD(game);
        DrawCodexOverlay(game);
        break;
    case GameState::NpcDialogue:
        DrawHUD(game);
        DrawNpcDialogueOverlay(game);
        break;
    case GameState::Victory:
        DrawHUD(game);
        DrawVictoryOverlay(game);
        break;
    case GameState::DeadScene:
        DrawDeadSceneOverlay(game);
        break;
    }
}
