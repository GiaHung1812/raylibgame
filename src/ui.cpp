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
std::array<Texture2D, 4> g_realmPreviews{};

struct MenuRealmInfo
{
    const char *roman;
    const char *name;
    const char *tier;
    const char *desc;
};

constexpr std::array<MenuRealmInfo, 4> MENU_REALMS = {{
    {"I", "THE SUNKEN BASTION", "ACT I  ·  NAVAL PRISON",
     "Flooded royal cells beneath Oakhaven Harbor. Claim the Ember Staff, duel Captain Blackwake, and shatter Tide Anchor I."},
    {"II", "DROWNED ARISTOCRAT VAULTS", "ACT II  ·  NOBLE CATACOMBS",
     "Sunken court halls of locked iron gates, sliding rune switches, Skull Wizards, and Inquisitor Salazar guarding Tide Anchor II."},
    {"III", "THE ROYAL OSSUARY", "ACT III  ·  CURSED TREASURY",
     "Imperial vaults steeped in stolen gold and shadow. Detonate royal powder kegs, outwit Madame Bellamy, and shatter Tide Anchor III."},
    {"IV", "MOLTEN FLAGSHIP FOUNDRY", "ACT IV  ·  ADMIRAL'S KEEP",
     "A blazing volcanic cannon-foundry spanning molten chasms. Breach the inner sanctum and shatter the Grand Nighttide Anchor."},
}};

struct TitleMenuLayout
{
    int btnCount = 5;
    Rectangle buttons[6]{};
    int actionIds[6]{}; // 0=Continue, 1=NewGame, 2=RealmSelect, 3=Options, 4=Controls, 5=Quit
    Rectangle rightPanel{};
    Rectangle sensSlider{};
    Rectangle volSlider{};
    Rectangle visModeBtn{};
    Rectangle fullscreenBtn{};
};

TitleMenuLayout ComputeTitleMenuLayout(bool hasSave)
{
    TitleMenuLayout L{};
    int sw = GetScreenWidth();
    int sh = GetScreenHeight();

    float btnX = 62.0f;
    float btnW = 330.0f;
    float btnH = 46.0f;
    float gap = 11.0f;
    float startY = std::max(210.0f, static_cast<float>(sh) * 0.34f);

    int idx = 0;
    if (hasSave)
    {
        L.actionIds[idx++] = 0; // Continue Pilgrimage
        L.actionIds[idx++] = 1; // New Pilgrimage
    }
    else
    {
        L.actionIds[idx++] = 1; // Begin Pilgrimage
    }
    L.actionIds[idx++] = 2; // Realm Select
    L.actionIds[idx++] = 3; // Options
    L.actionIds[idx++] = 4; // Controls
    L.actionIds[idx++] = 5; // Quit
    L.btnCount = idx;

    for (int i = 0; i < L.btnCount; ++i)
        L.buttons[i] = {btnX, startY + static_cast<float>(i) * (btnH + gap), btnW, btnH};

    float panelW = std::min(460.0f, static_cast<float>(sw) * 0.38f);
    float panelH = 456.0f;
    float panelX = static_cast<float>(sw) - panelW - 58.0f;
    float panelY = std::max(122.0f, (static_cast<float>(sh) - panelH) * 0.52f);
    L.rightPanel = {panelX, panelY, panelW, panelH};

    L.sensSlider = {panelX + 34.0f, panelY + 122.0f, panelW - 68.0f, 18.0f};
    L.volSlider = {panelX + 34.0f, panelY + 206.0f, panelW - 68.0f, 18.0f};
    L.visModeBtn = {panelX + 34.0f, panelY + 272.0f, panelW - 68.0f, 44.0f};
    L.fullscreenBtn = {panelX + 34.0f, panelY + 334.0f, panelW - 68.0f, 44.0f};
    return L;
}

TitleMenuLayout ComputePauseMenuLayout()
{
    TitleMenuLayout L{};
    int sw = GetScreenWidth();
    int sh = GetScreenHeight();

    float btnX = 62.0f;
    float btnW = 330.0f;
    float btnH = 46.0f;
    float gap = 11.0f;
    float startY = std::max(210.0f, static_cast<float>(sh) * 0.34f);

    // 0=Resume, 1=Save, 2=Options, 3=Controls, 4=MainMenu, 5=Quit
    L.btnCount = 6;
    for (int i = 0; i < L.btnCount; ++i)
    {
        L.actionIds[i] = i;
        L.buttons[i] = {btnX, startY + static_cast<float>(i) * (btnH + gap), btnW, btnH};
    }

    float panelW = std::min(460.0f, static_cast<float>(sw) * 0.38f);
    float panelH = 456.0f;
    float panelX = static_cast<float>(sw) - panelW - 58.0f;
    float panelY = std::max(122.0f, (static_cast<float>(sh) - panelH) * 0.52f);
    L.rightPanel = {panelX, panelY, panelW, panelH};

    L.sensSlider = {panelX + 34.0f, panelY + 122.0f, panelW - 68.0f, 18.0f};
    L.volSlider = {panelX + 34.0f, panelY + 206.0f, panelW - 68.0f, 18.0f};
    L.visModeBtn = {panelX + 34.0f, panelY + 272.0f, panelW - 68.0f, 44.0f};
    L.fullscreenBtn = {panelX + 34.0f, panelY + 334.0f, panelW - 68.0f, 44.0f};
    return L;
}

void DrawGothicFrame(Rectangle r, Color bg, Color border)
{
    DrawRectangleRec(r, bg);
    DrawRectangleLinesEx(r, 1.5f, border);
    Rectangle inner = {r.x + 5.0f, r.y + 5.0f, r.width - 10.0f, r.height - 10.0f};
    DrawRectangleLinesEx(inner, 1.0f, Fade(border, 0.35f));

    // Ornate golden corner diamond accents (NIGHTTIDE signature!)
    float cx[2] = {r.x + 5.0f, r.x + r.width - 5.0f};
    float cy[2] = {r.y + 5.0f, r.y + r.height - 5.0f};
    for (float x : cx)
        for (float y : cy)
            DrawPoly({x, y}, 4, 4.5f, 0.0f, border);
}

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
        Color dCol = door.isLocked ? GOLD : Color{180, 120, 72, 255};
        DrawRectangle(originX + door.gridX * cellPx, originY + door.gridY * cellPx, cellPx, cellPx, dCol);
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
        if (chest.isNightOnly && !game.lighting.isNight)
            continue;
        int gx = 0, gy = 0;
        WorldToGrid(grid, chest.position, gx, gy);
        if (!IsTileExplored(world, gx, gy))
            continue;
        Vector2 mp = worldToMap(chest.position);
        Color col = chest.isNightOnly ? Color{110, 230, 255, 255}
                                      : (chest.isSecret ? Color{225, 115, 255, 255} : GOLD);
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

    for (const auto &ta : world.tideAnchors)
    {
        if (ta.destroyed)
            continue;
        int gx = 0, gy = 0;
        WorldToGrid(grid, ta.position, gx, gy);
        if (!world.isOpenWorld && !IsTileExplored(world, gx, gy))
            continue;
        Vector2 mp = worldToMap(ta.position);
        float pulse = 4.5f + 1.4f * sinf(game.elapsedTime * 5.0f);
        DrawCircleV(mp, pulse, Fade(Color{175, 85, 255, 255}, 0.42f));
        DrawCircleV(mp, 2.8f, Color{225, 165, 255, 255});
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

void DrawOpenWorldCompass(const Game &game, int screenW)
{
    const World &world = GetActiveZone(game).world;
    if (!world.isOpenWorld)
        return;

    const int barW = 420;
    const int barH = 26;
    const int barX = (screenW - barW) / 2;
    const int barY = 10;

    DrawRectangle(barX, barY, barW, barH, Fade(Color{10, 12, 18, 255}, 0.72f));
    DrawRectangleLines(barX, barY, barW, barH, Fade(GOLD, 0.42f));
    // Center tick
    DrawLine(screenW / 2, barY, screenW / 2, barY + 5, GOLD);

    Vector3 fwd = GetCameraForward(game.camera);
    float camHeading = atan2f(fwd.x, -fwd.z); // 0 = North (-Z), +PI/2 = East (+X)
    constexpr float halfFov = 1.38f;          // ~79 deg half-span

    auto wrapAngle = [](float a) -> float
    {
        while (a > PI)
            a -= 2.0f * PI;
        while (a < -PI)
            a += 2.0f * PI;
        return a;
    };

    auto headingToX = [&](float targetHeading, int &outX) -> bool
    {
        float diff = wrapAngle(targetHeading - camHeading);
        if (fabsf(diff) > halfFov)
            return false;
        outX = screenW / 2 + static_cast<int>((diff / halfFov) * (barW * 0.46f));
        return true;
    };

    // Cardinal & intercardinal markers
    struct Cardinal
    {
        const char *label;
        float angle;
        bool major;
    };
    static constexpr Cardinal CARDINALS[8] = {
        {"N", 0.0f, true},
        {"NE", PI * 0.25f, false},
        {"E", PI * 0.5f, true},
        {"SE", PI * 0.75f, false},
        {"S", PI, true},
        {"SW", -PI * 0.75f, false},
        {"W", -PI * 0.5f, true},
        {"NW", -PI * 0.25f, false}};

    for (const auto &c : CARDINALS)
    {
        int cx = 0;
        if (headingToX(c.angle, cx))
        {
            int fs = c.major ? 14 : 11;
            int tw = UiMeasure(c.label, fs);
            Color col = (c.label[0] == 'N' && c.label[1] == '\0')
                            ? GOLD
                            : (c.major ? RAYWHITE : Color{155, 162, 178, 220});
            UiText(c.label, cx - tw / 2, barY + (c.major ? 6 : 8), fs, col);
        }
    }

    auto plotPoi = [&](Vector3 pos, Color col, int style)
    {
        float dx = pos.x - game.player.position.x;
        float dz = pos.z - game.player.position.z;
        if (dx * dx + dz * dz < 9.0f)
            return;
        float h = atan2f(dx, -dz);
        int px = 0;
        if (!headingToX(h, px))
            return;
        int py = barY + barH / 2;
        if (style == 0)
        {
            // Tide Anchor diamond
            DrawPoly({static_cast<float>(px), static_cast<float>(py)}, 4, 5.5f, 0.0f, col);
            DrawPolyLines({static_cast<float>(px), static_cast<float>(py)}, 4, 5.5f, 0.0f, WHITE);
        }
        else if (style == 1)
        {
            // North Lighthouse spire triangle
            DrawTriangle({static_cast<float>(px), static_cast<float>(py - 6)},
                         {static_cast<float>(px - 5), static_cast<float>(py + 5)},
                         {static_cast<float>(px + 5), static_cast<float>(py + 5)}, col);
        }
        else if (style == 2)
        {
            // Lit Brazier warm pip
            DrawCircle(px, py + 4, 3.0f, col);
        }
        else
        {
            // Staff Altar / Bloodstain star dot
            DrawCircle(px, py, 4.0f, col);
            DrawCircleLines(px, py, 5.0f, WHITE);
        }
    };

    // Plot Lit Braziers
    for (const auto &b : world.braziers)
    {
        if (b.isLit)
            plotPoi(b.position, ORANGE, 2);
    }
    // Plot Staff Altar if unclaimed
    if (world.hasStaffAltar && !world.staffAltarTaken)
        plotPoi(world.staffAltarPos, Color{255, 185, 65, 255}, 3);
    // Plot Bloodstain if active
    if (game.droppedGold.active && game.droppedGold.zoneIndex == game.currentZone)
        plotPoi(game.droppedGold.position, RED, 3);
    // Plot North Lighthouse beacon at (0, -73)
    int remAnchors = CountRemainingTideAnchors(world);
    plotPoi({0.0f, 0.0f, -73.0f}, (remAnchors == 0) ? GOLD : SKYBLUE, 1);
    // Plot Intact Tide Anchors (highest visibility!)
    for (const auto &ta : world.tideAnchors)
    {
        if (!ta.destroyed)
            plotPoi(ta.position, Color{205, 115, 255, 255}, 0);
    }

    // Compact Tide Anchor objective pill directly under compass
    const char *objLabel = (remAnchors > 0)
                               ? TextFormat("TIDE ANCHORS REMAINING: %d / 3   (Break East / West / South)", remAnchors)
                               : "NIGHTTIDE WARD SHATTERED — ASCEND NORTH LIGHTHOUSE";
    Color objCol = (remAnchors > 0) ? Color{215, 165, 255, 255} : GOLD;
    DrawCenteredText(objLabel, barY + barH + 5, 13, objCol);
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
    DrawOpenWorldCompass(game, screenW);

    // Top-center Named Mini-Boss Guardian Health Bar when active in the current zone!
    for (const auto &enemy : world.enemies)
    {
        if (enemy.isMiniBoss && enemy.state != EnemyState::Dead &&
            (enemy.state != EnemyState::Idle || enemy.health < enemy.maxHealth))
        {
            const int bw = 460;
            const int bh = 20;
            const int bx = (screenW - bw) / 2;
            const int by = world.isOpenWorld ? 82 : 52;
            float ratio = (enemy.maxHealth > 0.0f) ? Clamp(enemy.health / enemy.maxHealth, 0.0f, 1.0f) : 0.0f;
            const char *title = TextFormat("%s  [GUARDIAN]", GetEnemyDisplayName(enemy));
            Color barCol = Color{198, 56, 36, 255};
            Color titleCol = Color{255, 198, 92, 255};
            DrawCenteredText(title, by - 22, 18, titleCol);
            DrawRectangle(bx - 2, by - 2, bw + 4, bh + 4, Fade(BLACK, 0.80f));
            DrawRectangle(bx, by, static_cast<int>(bw * ratio), bh, barCol);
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

    if (IsMeleeWeapon(game.weapon) && game.weapon.chargeRatio > 0.04f)
    {
        // Charged Heavy Cinder Cleave gauge directly under crosshair!
        const int cw = 64;
        const int ch = 6;
        const int cx = midX - cw / 2;
        const int cy = midY + 18;
        bool ready = (game.weapon.chargeRatio >= 0.72f);
        DrawRectangle(cx - 1, cy - 1, cw + 2, ch + 2, Fade(BLACK, 0.75f));
        DrawRectangle(cx, cy, static_cast<int>(cw * game.weapon.chargeRatio), ch,
                      ready ? GOLD : Color{235, 118, 42, 255});
        DrawRectangleLines(cx - 1, cy - 1, cw + 2, ch + 2, ready ? GOLD : Fade(ORANGE, 0.75f));
        if (ready)
            DrawCenteredText("CINDER CLEAVE!", cy + 10, 13, GOLD);
    }
    else if (IsMeleeWeapon(game.weapon) && game.weapon.comboIndex > 0 && game.weapon.comboTimer <= game.weapon.comboResetTime)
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

    // Status toast notification (top-center, cleanly beneath Open-World Compass)
    if (game.statusToastTimer > 0.0f && !game.statusToast.empty())
    {
        float alpha = Clamp(game.statusToastTimer / 0.4f, 0.0f, 1.0f);
        int tw = MeasureText(game.statusToast.c_str(), 18);
        int toastY = world.isOpenWorld ? 56 : 16;
        DrawRectangle((screenW - tw) / 2 - 12, toastY, tw + 24, 30, Fade(BLACK, 0.72f * alpha));
        DrawCenteredText(game.statusToast.c_str(), toastY + 6, 18, Fade(GOLD, alpha));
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

    // Compact Ember Nova alt-fire badge when wielding Sacred Ember Staff!
    if (game.weapon.activeType == WeaponType::EmberStaff)
    {
        const int nx = dodgeX + dodgeW + 8;
        const int nw = 96;
        bool novaReady = (game.emberNovaCooldown <= 0.0f && player.mana >= 28.0f);
        float novaRatio = 1.0f - Clamp(game.emberNovaCooldown / 1.40f, 0.0f, 1.0f);
        DrawRectangle(nx, dodgeY, nw, dodgeH, Fade(Color{16, 12, 16, 255}, 0.72f));
        DrawRectangle(nx + 2, dodgeY + 2, static_cast<int>((nw - 4) * novaRatio), dodgeH - 4,
                      novaReady ? Fade(ORANGE, 0.52f) : Fade(GRAY, 0.28f));
        DrawRectangleLines(nx, dodgeY, nw, dodgeH, novaReady ? GOLD : Fade(DARKGRAY, 0.55f));
        UiText("[RMB] NOVA", nx + 9, dodgeY + 5, 13, novaReady ? GOLD : GRAY);
    }

    // Active Equipped Relics compact strip above survival pouch
    if (player.equippedRelics[0] >= 0 || player.equippedRelics[1] >= 0)
    {
        std::string rTxt = "Relics: ";
        if (player.equippedRelics[0] >= 0)
            rTxt += GetRelicName(player.equippedRelics[0]);
        if (player.equippedRelics[1] >= 0)
        {
            if (player.equippedRelics[0] >= 0)
                rTxt += "  ·  ";
            rTxt += GetRelicName(player.equippedRelics[1]);
        }
        UiText(rTxt.c_str(), barX, hpBarY - 40, 12, Color{240, 198, 92, 255});
    }

    // Clean 1-line survival pouch readout (Gold, Flasks, Key, Map/Codex hints)
    UiText(TextFormat("Gold: %d  |  [H] %d  [J] %d  Key: %d  |  [M] Map  [Tab] Relics",
                      GetItemCount(player, ItemType::Gold),
                      GetItemCount(player, ItemType::HealthPotion),
                      GetItemCount(player, ItemType::ManaPotion),
                      GetItemCount(player, ItemType::Key)),
           barX, hpBarY - 22, 13, Color{225, 208, 172, 255});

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
        DrawCenteredText("[E] Speak with Quartermaster Marrow", midY + 42, 19, Color{150, 230, 255, 255});
        break;
    case InteractHint::ChestCanOpen:
        DrawCenteredText("[E] Open Treasure Chest", midY + 42, 20, GOLD);
        break;
    case InteractHint::LoreTabletRead:
        DrawCenteredText("[E] Read Ancient Inscription", midY + 42, 19, Color{155, 225, 255, 255});
        break;
    case InteractHint::DoorCanOpenFree:
        DrawCenteredText("[E] Open Dungeon Door", midY + 42, 20, Color{245, 222, 175, 255});
        break;
    case InteractHint::DoorCanOpen:
        DrawCenteredText("[E] Unlock Iron Door (1 Key)", midY + 42, 20, YELLOW);
        break;
    case InteractHint::DoorNeedKey:
        DrawCenteredText("Locked Iron Door - Requires Brass Key", midY + 42, 19, ORANGE);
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

    // Cinematic Zone / Open-World Region Arrival Banner (upper-center fade-in / fade-out)
    if (game.zoneBannerTimer > 0.0f)
    {
        float alpha = 1.0f;
        if (game.zoneBannerTimer > 3.2f)
            alpha = Clamp((3.8f - game.zoneBannerTimer) / 0.6f, 0.0f, 1.0f);
        else if (game.zoneBannerTimer < 0.8f)
            alpha = Clamp(game.zoneBannerTimer / 0.8f, 0.0f, 1.0f);

        int by = screenH / 5;
        DrawRectangle(0, by - 14, screenW, 74, Fade(BLACK, 0.52f * alpha));
        if (world.isOpenWorld)
        {
            const char *title = game.currentRegionName.c_str();
            const char *sub = "Isle of Oakhaven — Break the 3 Tide Anchors, then ascend North";
            if (game.currentRegionName == "Sunken Crypt Ruins")
                sub = "Eastern Vaults — Claim the Ember Staff & Shatter Tide Anchor I";
            else if (game.currentRegionName == "Mire Woods")
                sub = "Western Timberlands — Watchtower Ruins & Tide Anchor II";
            else if (game.currentRegionName == "Abandoned Quarry")
                sub = "Southern Excavation — Mine Scaffolding & Tide Anchor III";
            else if (game.currentRegionName == "Old Lighthouse")
                sub = "Northern Headland — Domain of Ser Aldric, Warden of the Tide";
            else if (game.currentRegionName == "Oakhaven Sanctuary")
                sub = "Central Haven — Rest [B] & Forge [C] by the Last Ember";
            DrawCenteredText(title, by - 4, 30, Fade(GOLD, alpha));
            DrawCenteredText(sub, by + 32, 16, Fade(LIGHTGRAY, alpha));
        }
        else
        {
            const ZoneStoryInfo &info = GetZoneStoryInfo(game.currentZone);
            DrawCenteredText(TextFormat("%s  %s", info.romanNumeral, info.title), by - 4, 30, Fade(GOLD, alpha));
            DrawCenteredText(info.subtitle, by + 32, 16, Fade(LIGHTGRAY, alpha));
        }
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

    const char *regionLabel = world.isOpenWorld ? game.currentRegionName.c_str() : world.theme.name;
    const char *realmText = (game.ngPlusLevel > 0)
                                ? TextFormat("%s (NG+%d)  ·  %02d:%02d", regionLabel, game.ngPlusLevel, hours, minutes)
                                : TextFormat("%s  ·  %02d:%02d", regionLabel, hours, minutes);
    int rw = UiMeasure(realmText, 16);
    int pillW = std::max(210, rw + 28);
    int pillX = screenW - pillW - 14;
    DrawRectangle(pillX, 12, pillW, 46, Fade(Color{10, 12, 18, 255}, 0.62f));
    DrawRectangleLines(pillX, 12, pillW, 46, Fade(GOLD, 0.36f));
    UiText(realmText, pillX + (pillW - rw) / 2, 17, 16, phaseColor);

    const char *subHint = game.lighting.isNight
                              ? "NIGHTTIDE (+50% Gold · Phantom Chest)"
                              : "[Tab] Codex   ·   [ESC] Menu";
    int sw = UiMeasure(subHint, 12);
    UiText(subHint, pillX + (pillW - sw) / 2, 38, 12,
           game.lighting.isNight ? Color{210, 165, 255, 255} : Color{165, 175, 192, 255});

    if (!world.isOpenWorld)
    {
        int remGlobal = CountRemainingGlobalTideAnchors(game);
        const char *anchorTag = (remGlobal > 0)
                                    ? TextFormat("Tide Anchors: %d/3  (Boss Ward -%d%%)", remGlobal, remGlobal * 20)
                                    : "All Tide Anchors Broken — Boss Ward Shattered";
        int aw = UiMeasure(anchorTag, 13);
        int aPillW = std::max(pillW, aw + 22);
        int aPillX = screenW - aPillW - 14;
        DrawRectangle(aPillX, 62, aPillW, 24, Fade(Color{14, 12, 22, 255}, 0.68f));
        DrawRectangleLines(aPillX, 62, aPillW, 24,
                           (remGlobal > 0) ? Fade(Color{185, 105, 255, 255}, 0.50f) : Fade(GOLD, 0.55f));
        UiText(anchorTag, aPillX + (aPillW - aw) / 2, 67, 13,
               (remGlobal > 0) ? Color{215, 165, 255, 255} : GOLD);
    }

    // Always-on Fog-of-War Minimap (bottom-right)
    const int mapSize = 192;
    const int mapX = screenW - mapSize - 10;
    const int mapY = screenH - mapSize - 10;
    DrawMinimap(game, mapX, mapY, mapSize);

    if (game.playerInFirelight)
    {
        const char *wardText = game.lighting.isNight
                                   ? "FIRELIGHT (+25% Night DMG)  [B] Rest  [C] Craft"
                                   : "SANCTUARY FLAME  [B] Rest  [C] Craft";
        int w = MeasureText(wardText, 15);
        int wardY = mapY - 32;
        DrawRectangle(screenW - w - 26, wardY, w + 16, 26, Fade(BLACK, 0.68f));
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

    DrawCenteredText("CORSAIR'S FORGE", by + 16, 28, GOLD);
    DrawCenteredText(TextFormat("Plundered Gold: %d   |   Max HP: %.0f   |   Ward: -%d%% DMG",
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

    DrawCenteredText("Press [1-6] to Offer Gold  |  [C] or [RMB] to Step Back", by + boxH - 28, 16, LIGHTGRAY);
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
    DrawCenteredText("CROWN OF THE DROWNED ARMADA", topY + 54, 16, Color{150, 195, 235, 255});
    DrawLine(screenW / 2 - 220, topY + 84, screenW / 2 + 220, topY + 84, Fade(GOLD, 0.45f));

    int py = topY + 108;
    for (int i = 0; i < GetIntroParagraphCount(); ++i)
    {
        DrawWrappedCenteredText(GetIntroParagraph(i), screenW / 2, py, 640, 18, Color{225, 222, 214, 255});
        py += 82;
    }

    DrawCenteredText("PRESS [SPACE] OR CLICK TO DRAW YOUR BLADE", screenH - 72, 20, GOLD);
}

void DrawPauseOverlay(const Game &game)
{
    const int screenW = GetScreenWidth();
    const int screenH = GetScreenHeight();
    const TitleMenuLayout L = ComputePauseMenuLayout();
    const Vector2 mouse = GetMousePosition();

    // Match Main Menu directional dark vignette scrim over the paused 3D dungeon
    DrawRectangle(0, 0, screenW, screenH, Fade(Color{4, 5, 10, 255}, 0.52f));
    DrawRectangleGradientH(0, 0, static_cast<int>(screenW * 0.58f), screenH,
                           Fade(Color{6, 7, 12, 255}, 0.90f), Fade(Color{6, 7, 12, 255}, 0.16f));
    DrawRectangleGradientV(0, 0, screenW, 120, Fade(BLACK, 0.72f), Fade(BLACK, 0.0f));
    DrawRectangleGradientV(0, screenH - 100, screenW, 102, Fade(BLACK, 0.0f), Fade(BLACK, 0.80f));

    // Left Gothic Pause Emblem (matching Main Menu NIGHTTIDE header!)
    const int titleX = 62;
    const int titleY = std::max(54, static_cast<int>(screenH * 0.10f));
    UiText("PAUSED", titleX + 3, titleY + 3, 62, Fade(Color{135, 24, 32, 255}, 0.70f));
    UiText("PAUSED", titleX, titleY, 62, GOLD);
    DrawRectangle(titleX, titleY + 66, 330, 2, Fade(GOLD, 0.65f));
    DrawPoly({static_cast<float>(titleX) + 165.0f, static_cast<float>(titleY + 67)}, 4, 5.5f, 0.0f, GOLD);

    int zIdx = std::max(0, std::min(3, game.currentZone));
    const MenuRealmInfo &curRealm = MENU_REALMS[static_cast<size_t>(zIdx)];
    UiText(TextFormat("ACT %s  ·  %s", curRealm.roman, curRealm.name), titleX + 2, titleY + 78, 15,
           Color{215, 194, 158, 255});

    // Left vertical slide-right Gothic buttons (exact Main Menu button style!)
    for (int i = 0; i < L.btnCount; ++i)
    {
        Rectangle r = L.buttons[i];
        bool hovered = CheckCollisionPointRec(mouse, r);
        bool selected = (i == game.menuSelectedIdx) || hovered;
        if (selected)
            r.x += 10.0f;

        Color bg = selected ? Fade(Color{42, 28, 20, 255}, 0.92f) : Fade(Color{12, 14, 20, 255}, 0.80f);
        Color border = selected ? GOLD : Fade(Color{118, 108, 92, 255}, 0.55f);
        DrawRectangleRec(r, bg);
        DrawRectangleLinesEx(r, selected ? 1.8f : 1.0f, border);
        if (selected)
        {
            DrawRectangle(static_cast<int>(r.x), static_cast<int>(r.y), 5, static_cast<int>(r.height),
                          Color{215, 58, 42, 255});
            DrawPoly({r.x + r.width - 16.0f, r.y + r.height * 0.5f}, 4, 4.5f, 0.0f, GOLD);
        }

        const char *label = "";
        int act = L.actionIds[i];
        if (act == 0)
            label = "RESUME VOYAGE";
        else if (act == 1)
            label = "SAVE VOYAGE";
        else if (act == 2)
            label = (game.menuPanel == 1) ? "OPTIONS  [OPEN]" : "OPTIONS";
        else if (act == 3)
            label = (game.menuPanel == 2) ? "CONTROLS  [OPEN]" : "CONTROLS";
        else if (act == 4)
            label = "MAIN MENU";
        else
            label = "QUIT";

        Color txtCol = selected ? GOLD : Color{218, 212, 200, 255};
        if (act == 5 && selected)
            txtCol = Color{245, 115, 105, 255};
        UiText(label, static_cast<int>(r.x) + 18, static_cast<int>(r.y + (r.height - 19) * 0.5f), 19, txtCol);
    }

    // Right Contextual Panel (Voyage Status / Options Sliders / Controls Guide — identical to Main Menu!)
    Rectangle p = L.rightPanel;
    DrawGothicFrame(p, Fade(Color{11, 13, 19, 255}, 0.90f), Fade(GOLD, 0.62f));
    int px = static_cast<int>(p.x);
    int py = static_cast<int>(p.y);
    int pw = static_cast<int>(p.width);

    if (game.menuPanel == 1)
    {
        const char *hdr = "CAPTAIN'S OPTIONS";
        UiText(hdr, px + (pw - UiMeasure(hdr, 24)) / 2, py + 22, 24, GOLD);
        DrawLine(px + 30, py + 58, px + pw - 30, py + 58, Fade(GOLD, 0.40f));

        auto drawSlider = [&](Rectangle track, const char *name, const char *valText, float t, bool active)
        {
            UiText(name, static_cast<int>(track.x), static_cast<int>(track.y) - 26, 16, RAYWHITE);
            int vw = UiMeasure(valText, 16);
            UiText(valText, static_cast<int>(track.x + track.width) - vw, static_cast<int>(track.y) - 26, 16, GOLD);

            DrawRectangleRec(track, Color{24, 26, 36, 255});
            DrawRectangle(static_cast<int>(track.x), static_cast<int>(track.y),
                          static_cast<int>(track.width * Clamp(t, 0.0f, 1.0f)), static_cast<int>(track.height),
                          active ? Color{215, 155, 55, 255} : Color{168, 42, 48, 255});
            DrawRectangleLinesEx(track, 1.2f, active ? GOLD : Fade(GOLD, 0.55f));

            float knobX = track.x + track.width * Clamp(t, 0.0f, 1.0f);
            float knobY = track.y + track.height * 0.5f;
            DrawPoly({knobX, knobY}, 4, 9.0f, 0.0f, active ? WHITE : GOLD);
        };

        float sensT = Clamp((game.mouseSensitivity - 0.0010f) / (0.0060f - 0.0010f), 0.0f, 1.0f);
        int sensPct = static_cast<int>(roundf((game.mouseSensitivity / 0.0025f) * 100.0f));
        drawSlider(L.sensSlider, "Mouse Sensitivity", TextFormat("%d%%", sensPct), sensT, game.menuDraggingSlider == 1);

        float volT = Clamp(game.audio.masterVolume, 0.0f, 1.0f);
        int volPct = static_cast<int>(roundf(volT * 100.0f));
        drawSlider(L.volSlider, "Master Audio Volume", TextFormat("%d%%", volPct), volT, game.menuDraggingSlider == 2);

        auto drawOptBtn = [&](Rectangle br, const char *txt)
        {
            bool hov = CheckCollisionPointRec(mouse, br);
            DrawRectangleRec(br, hov ? Color{44, 34, 26, 245} : Color{22, 24, 34, 235});
            DrawRectangleLinesEx(br, 1.2f, hov ? GOLD : Fade(GOLD, 0.45f));
            int tw = UiMeasure(txt, 16);
            UiText(txt, static_cast<int>(br.x + (br.width - tw) * 0.5f), static_cast<int>(br.y) + 13, 16,
                   hov ? GOLD : RAYWHITE);
        };

        drawOptBtn(L.visModeBtn, TextFormat("Visual Style:  %s", GetVisualModeName(game.visualMode)));
        drawOptBtn(L.fullscreenBtn, IsWindowFullscreen() ? "Display:  Fullscreen  [Click to Toggle]"
                                                         : "Display:  Windowed  [Click to Toggle]");

        const char *foot = "Drag sliders with Mouse or click buttons";
        UiText(foot, px + (pw - UiMeasure(foot, 13)) / 2, py + static_cast<int>(p.height) - 34, 13, GRAY);
    }
    else if (game.menuPanel == 2)
    {
        const char *hdr = "COMBAT & CONTROLS";
        UiText(hdr, px + (pw - UiMeasure(hdr, 24)) / 2, py + 22, 24, GOLD);
        DrawLine(px + 30, py + 58, px + pw - 30, py + 58, Fade(GOLD, 0.40f));

        struct CtrlRow
        {
            const char *key;
            const char *desc;
        };
        static constexpr CtrlRow ROWS[11] = {
            {"W / A / S / D", "Move & Push Puzzle Crates"},
            {"SHIFT / SPACE", "Sprint  /  Jump"},
            {"Q  or  L-ALT", "Quickstep Dodge (evade Crimson strikes!)"},
            {"LMB  /  HOLD LMB", "3-Hit Combo / Charged Cleave"},
            {"RMB (Sword / Staff)", "Parry & Reflect Orbs / Nova"},
            {"E", "Open Doors / Chests / Inspect / Portal"},
            {"1  /  2", "Corsair's Longsword  /  Ember Staff"},
            {"H  /  J", "Crimson Rum (+38 HP) / Mana Vial (+55)"},
            {"B  /  C (Candlelight)", "Rest Checkpoint  /  Corsair's Forge"},
            {"M", "Open Full Cartographer's Dungeon Map"},
            {"TAB  /  ESC", "Corsair's Ledger & Relics  /  Pause"}};

        int ry = py + 76;
        for (const auto &row : ROWS)
        {
            UiText(row.key, px + 28, ry, 15, GOLD);
            UiText(row.desc, px + 178, ry, 14, Color{220, 218, 210, 255});
            ry += 31;
        }
    }
    else
    {
        // Default Right Panel: Current Realm Blueprint & Voyage Status
        UiText(curRealm.tier, px + (pw - UiMeasure(curRealm.tier, 13)) / 2, py + 20, 13, Color{165, 205, 235, 255});
        const char *rTitle = TextFormat("%s.  %s", curRealm.roman, curRealm.name);
        UiText(rTitle, px + (pw - UiMeasure(rTitle, 23)) / 2, py + 40, 23, GOLD);
        DrawLine(px + 34, py + 72, px + pw - 34, py + 72, Fade(GOLD, 0.40f));

        int mapBox = 176;
        int mx = px + (pw - mapBox) / 2;
        int my = py + 86;
        DrawRectangle(mx - 4, my - 4, mapBox + 8, mapBox + 8, Color{6, 8, 12, 255});
        DrawRectangleLines(mx - 4, my - 4, mapBox + 8, mapBox + 8, Fade(GOLD, 0.65f));
        Texture2D previewTex = g_realmPreviews[static_cast<size_t>(zIdx)];
        if (previewTex.id != 0)
        {
            Rectangle src = {0.0f, 0.0f, static_cast<float>(previewTex.width), static_cast<float>(previewTex.height)};
            Rectangle dst = {static_cast<float>(mx), static_cast<float>(my), static_cast<float>(mapBox), static_cast<float>(mapBox)};
            DrawTexturePro(previewTex, src, dst, {0.0f, 0.0f}, 0.0f, WHITE);
        }

        int sy = my + mapBox + 20;
        const char *statLine1 = TextFormat("HP: %.0f / %.0f     |     MP: %.0f / %.0f",
                                           game.player.health, game.player.maxHealth,
                                           game.player.mana, game.player.maxMana);
        UiText(statLine1, px + (pw - UiMeasure(statLine1, 16)) / 2, sy, 16, RAYWHITE);
        sy += 28;
        auto goldIt = game.player.inventory.find(ItemType::Gold);
        int goldCount = (goldIt != game.player.inventory.end()) ? goldIt->second : 0;
        const char *statLine2 = TextFormat("Gold: %d   |   Foes Slain: %d   |   Relics: %d / %d",
                                           goldCount,
                                           game.totalKills, CountOwnedRelics(game.player), RELIC_COUNT);
        UiText(statLine2, px + (pw - UiMeasure(statLine2, 15)) / 2, sy, 15, GOLD);
        sy += 34;
        const char *obj = GetCurrentObjectiveText(game.currentZone, game.highestZoneReached, game.bossDefeated, game.ngPlusLevel);
        DrawWrappedCenteredText(obj, px + pw / 2, sy, pw - 56, 14, Color{200, 210, 224, 255});
    }

    // Bottom status bar (matching Main Menu!)
    if (game.statusToastTimer > 0.0f && !game.statusToast.empty())
        DrawCenteredText(game.statusToast.c_str(), screenH - 72, 18, GOLD);
    const char *verStr = "ESC to Resume   |   Mouse or [W/S] + [ENTER]";
    UiText(verStr, 62, screenH - 34, 13, Color{155, 160, 174, 220});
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

    DrawCenteredText("CORSAIR'S LEDGER & RELICS VAULT", by + 14, 24, GOLD);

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

    // Right panel: Selected Lore detail (top) + Ancient Relics Equip Vault (bottom)
    const int detX = listX + listW + 18;
    const int detY = listY + 16;
    const int detW = boxW - (detX - bx) - 20;
    const int detH = 166;
    DrawRectangle(detX, detY, detW, detH, Color{18, 20, 28, 240});
    DrawRectangleLines(detX, detY, detW, detH, Color{120, 185, 235, 190});

    int selId = std::max(0, std::min(static_cast<int>(LORE_ENTRY_COUNT) - 1, game.codexSelectedLore));
    if (IsLoreDiscovered(game, selId))
    {
        const LoreEntry &entry = GetLoreEntry(selId);
        DrawText(entry.title, detX + 14, detY + 10, 18, GOLD);
        DrawText(GetZoneStoryInfo(entry.zoneIndex).title, detX + 14, detY + 32, 12, SKYBLUE);
        DrawLine(detX + 14, detY + 48, detX + detW - 14, detY + 48, Fade(GOLD, 0.35f));
        DrawWrappedCenteredText(entry.body, detX + detW / 2, detY + 56, detW - 32, 14, RAYWHITE);
    }
    else
    {
        const LoreEntry &entry = GetLoreEntry(selId);
        DrawWrappedCenteredText("INSCRIPTION NOT YET UNCOVERED", detX + detW / 2, detY + 52, detW - 40, 16, GRAY);
        DrawWrappedCenteredText(
            TextFormat("Explore %s to locate this glowing stone tablet (+15 Gold).",
                       GetZoneStoryInfo(entry.zoneIndex).title),
            detX + detW / 2, detY + 84, detW - 44, 14, LIGHTGRAY);
    }

    // Ancient Relics Vault (press [1]..[5] to equip up to 2 Relics!)
    const int relY = detY + detH + 10;
    const int relH = 182;
    DrawRectangle(detX, relY, detW, relH, Color{20, 18, 26, 245});
    DrawRectangleLines(detX, relY, detW, relH, GOLD);
    DrawText(TextFormat("ANCIENT RELICS (%d / %d)  —  Press [1]-[5] to Equip (Max 2)",
                        CountOwnedRelics(game.player), RELIC_COUNT),
             detX + 12, relY + 8, 13, GOLD);
    for (int i = 0; i < RELIC_COUNT; ++i)
    {
        int ry = relY + 28 + i * 29;
        bool owned = HasRelic(game.player, static_cast<RelicId>(i));
        bool eq = IsRelicEquipped(game.player, static_cast<RelicId>(i));
        Color rowBg = eq ? Color{56, 36, 16, 240} : Color{24, 24, 34, 210};
        DrawRectangle(detX + 10, ry, detW - 20, 26, rowBg);
        DrawRectangleLines(detX + 10, ry, detW - 20, 26, eq ? GOLD : (owned ? Color{130, 130, 150, 200} : Color{45, 45, 58, 180}));
        const char *badge = eq ? "[EQUIPPED]" : (owned ? "[OWNED]" : "[LOCKED]");
        Color badgeCol = eq ? GOLD : (owned ? SKYBLUE : DARKGRAY);
        DrawText(TextFormat("[%d] %s", i + 1, owned ? GetRelicName(i) : "???"), detX + 16, ry + 6, 13,
                 owned ? (eq ? GOLD : WHITE) : GRAY);
        DrawText(badge, detX + 178, ry + 6, 11, badgeCol);
        if (owned)
            DrawText(GetRelicDescription(i), detX + 252, ry + 7, 10, Color{215, 210, 198, 255});
    }

    DrawCenteredText(TextFormat("Foes Slain: %d  |  Blade +%d  Staff +%d  Armor -%d%%   ·   [1-5] Equip Relic   ·   [Tab/ESC] Close",
                                game.totalKills, game.player.meleeUpgradeLevel, game.player.staffUpgradeLevel,
                                game.player.armorUpgradeLevel * 10),
                     by + boxH - 24, 13, LIGHTGRAY);
}

void DrawFullMapOverlay(const Game &game)
{
    const World &world = GetActiveZone(game).world;
    const NavGrid &g = world.navGrid;
    const int sw = GetScreenWidth();
    const int sh = GetScreenHeight();

    DrawRectangle(0, 0, sw, sh, Fade(Color{6, 7, 12, 255}, 0.88f));

    const int boxW = std::min(880, sw - 64);
    const int boxH = std::min(620, sh - 54);
    const int bx = (sw - boxW) / 2;
    const int by = (sh - boxH) / 2;
    DrawGothicFrame({static_cast<float>(bx), static_cast<float>(by),
                     static_cast<float>(boxW), static_cast<float>(boxH)},
                    Color{12, 13, 20, 248}, Fade(GOLD, 0.72f));

    DrawCenteredText(TextFormat("CARTOGRAPHER'S MAP  —  %s", world.theme.name), by + 16, 22, GOLD);
    DrawLine(bx + 30, by + 48, bx + boxW - 30, by + 48, Fade(GOLD, 0.35f));

    const int mapAreaX = bx + 28;
    const int mapAreaY = by + 58;
    const int mapAreaW = boxW - 56;
    const int mapAreaH = boxH - 122;

    if (g.width > 0 && g.height > 0 && world.wallGrid.size() == static_cast<size_t>(g.width * g.height))
    {
        float cell = fminf(static_cast<float>(mapAreaW) / static_cast<float>(g.width),
                           static_cast<float>(mapAreaH) / static_cast<float>(g.height));
        cell = Clamp(cell, 4.0f, 22.0f);
        const int drawW = static_cast<int>(cell * g.width);
        const int drawH = static_cast<int>(cell * g.height);
        const int ox = mapAreaX + (mapAreaW - drawW) / 2;
        const int oy = mapAreaY + (mapAreaH - drawH) / 2;

        DrawRectangle(ox - 4, oy - 4, drawW + 8, drawH + 8, Color{6, 7, 11, 255});
        DrawRectangleLines(ox - 4, oy - 4, drawW + 8, drawH + 8, Fade(GOLD, 0.45f));

        // 1. Explored dungeon rooms & masonry walls
        for (int y = 0; y < g.height; ++y)
        {
            for (int x = 0; x < g.width; ++x)
            {
                if (!IsTileExplored(world, x, y))
                    continue;
                bool isWall = (world.wallGrid[static_cast<size_t>(y * g.width + x)] != 0);
                Color col = isWall ? Color{78, 82, 96, 255} : Color{28, 30, 42, 255};
                DrawRectangle(ox + static_cast<int>(x * cell), oy + static_cast<int>(y * cell),
                              static_cast<int>(ceilf(cell)), static_cast<int>(ceilf(cell)), col);
            }
        }

        // 2. Molten Lava tiles (glowing crimson-orange on explored tiles)
        for (const auto &fl : world.modFloors)
        {
            if (!fl.isLava)
                continue;
            int gx = 0, gy = 0;
            WorldToGrid(g, fl.position, gx, gy);
            if (IsTileExplored(world, gx, gy))
            {
                DrawRectangle(ox + static_cast<int>(gx * cell), oy + static_cast<int>(gy * cell),
                              static_cast<int>(ceilf(cell)), static_cast<int>(ceilf(cell)),
                              Color{215, 76, 26, 235});
            }
        }

        auto worldToMap = [&](Vector3 p) -> Vector2
        {
            float fx = (p.x / fmaxf(g.blockSize, 0.01f)) + static_cast<float>(g.width) * 0.5f + 0.5f;
            float fz = (p.z / fmaxf(g.blockSize, 0.01f)) + static_cast<float>(g.height) * 0.5f + 0.5f;
            return {static_cast<float>(ox) + fx * cell, static_cast<float>(oy) + fz * cell};
        };

        // 3. Doors (Gold = Locked, Warm Brown = Unlocked closed)
        for (const auto &d : world.doors)
        {
            int gx = 0, gy = 0;
            WorldToGrid(g, d.position, gx, gy);
            if (!IsTileExplored(world, gx, gy) || d.isOpen)
                continue;
            Vector2 mp = worldToMap(d.position);
            DrawRectangle(static_cast<int>(mp.x - cell * 0.4f), static_cast<int>(mp.y - cell * 0.4f),
                          std::max(5, static_cast<int>(cell * 0.8f)), std::max(5, static_cast<int>(cell * 0.8f)),
                          d.isLocked ? GOLD : Color{165, 110, 62, 255});
        }

        // 4. Unopened Chests
        for (const auto &c : world.chests)
        {
            if (c.isOpen || (c.isNightOnly && !game.lighting.isNight))
                continue;
            int gx = 0, gy = 0;
            WorldToGrid(g, c.position, gx, gy);
            if (!IsTileExplored(world, gx, gy))
                continue;
            Vector2 mp = worldToMap(c.position);
            DrawRectangle(static_cast<int>(mp.x - 4), static_cast<int>(mp.y - 4), 8, 8,
                          c.isSecret ? Color{150, 235, 255, 255} : GOLD);
        }

        // 5. Tide Anchors (always visible as pulsing purple crystal diamond!)
        for (const auto &ta : world.tideAnchors)
        {
            if (ta.destroyed)
                continue;
            Vector2 mp = worldToMap(ta.position);
            DrawPoly(mp, 4, 7.5f, 0.0f, Color{210, 95, 255, 255});
            DrawPolyLines(mp, 4, 9.0f, 0.0f, WHITE);
        }

        // 6. Portals (Cyan = Next Realm, Violet = Return)
        for (const auto &pr : world.portals)
        {
            int gx = 0, gy = 0;
            WorldToGrid(g, pr.position, gx, gy);
            if (!IsTileExplored(world, gx, gy))
                continue;
            Vector2 mp = worldToMap(pr.position);
            DrawCircleV(mp, 6.5f, pr.isReturn ? Color{165, 90, 255, 255} : SKYBLUE);
            DrawCircleLines(static_cast<int>(mp.x), static_cast<int>(mp.y), 8.0f, WHITE);
        }

        // 7. Dropped Gold Bloodstain
        if (game.droppedGold.active && game.droppedGold.zoneIndex == game.currentZone)
        {
            Vector2 mp = worldToMap(game.droppedGold.position);
            DrawPoly(mp, 4, 7.5f, 0.0f, GOLD);
            DrawPolyLines(mp, 4, 9.5f, 0.0f, RED);
        }

        // 9. Living Boss / Mini-Boss markers (pulsing crimson skull rings!)
        for (const auto &e : world.enemies)
        {
            if (e.state == EnemyState::Dead || (!e.isMiniBoss && e.type != EnemyType::Boss))
                continue;
            Vector2 mp = worldToMap(e.position);
            DrawCircleV(mp, 6.5f, Color{235, 34, 48, 255});
            DrawCircleLines(static_cast<int>(mp.x), static_cast<int>(mp.y), 9.0f, GOLD);
        }

        // 10. Player position + facing cone arrow
        Vector2 pp = worldToMap(game.player.position);
        Vector3 fwd = GetCameraForward(game.camera);
        Vector2 tip = {pp.x + fwd.x * 13.0f, pp.y + fwd.z * 13.0f};
        DrawLineEx(pp, tip, 2.5f, WHITE);
        DrawCircleV(pp, 5.5f, Color{90, 225, 255, 255});
        DrawCircleLines(static_cast<int>(pp.x), static_cast<int>(pp.y), 6.0f, WHITE);
    }

    // Legend Strip at bottom
    const int legY = by + boxH - 52;
    DrawLine(bx + 30, legY - 8, bx + boxW - 30, legY - 8, Fade(GOLD, 0.30f));
    DrawCenteredText("Cyan: You  |  Gold Box: Locked Door / Chest  |  Purple: Tide Anchor  |  Red Ring: Boss/Guardian  |  Orange: Lava",
                     legY, 13, Color{215, 210, 198, 255});
    DrawCenteredText("Press [M] or [ESC] to Close Map", by + boxH - 26, 14, GOLD);
}

void DrawTitleOverlay(const Game &game)
{
    const int screenW = GetScreenWidth();
    const int screenH = GetScreenHeight();
    const bool hasSave = HasSaveFile();
    const TitleMenuLayout L = ComputeTitleMenuLayout(hasSave);
    const Vector2 mouse = GetMousePosition();

    // Cinematic directional dark vignette scrim: rich dark backdrop on left, clear candlelit 3D crypt peeking through!
    DrawRectangleGradientH(0, 0, static_cast<int>(screenW * 0.56f), screenH,
                           Fade(Color{6, 7, 12, 255}, 0.86f), Fade(Color{6, 7, 12, 255}, 0.14f));
    DrawRectangleGradientV(0, 0, screenW, 130, Fade(BLACK, 0.68f), Fade(BLACK, 0.0f));
    DrawRectangleGradientV(0, screenH - 110, screenW, 112, Fade(BLACK, 0.0f), Fade(BLACK, 0.78f));

    // Atmospheric drifting golden ember motes rising across the title screen!
    for (int i = 0; i < 28; ++i)
    {
        float fi = static_cast<float>(i);
        float speed = 0.055f + 0.025f * static_cast<float>(i % 4);
        float phase = fmodf(game.elapsedTime * speed + fi * 0.173f, 1.0f);
        float ex = fmodf(fi * 97.3f + sinf(game.elapsedTime * 0.9f + fi) * 34.0f + screenW, static_cast<float>(screenW));
        float ey = static_cast<float>(screenH) * (1.05f - phase * 1.15f);
        float alpha = sinf(phase * PI) * 0.72f;
        float sz = 1.6f + static_cast<float>(i % 3) * 0.9f;
        Color col = (i % 3 == 0) ? Color{255, 215, 115, 255} : Color{235, 125, 48, 255};
        DrawCircleV({ex, ey}, sz, Fade(col, alpha));
    }

    // Left Gothic Title Emblem
    const int titleX = 62;
    const int titleY = std::max(54, static_cast<int>(screenH * 0.10f));
    // Subtle crimson-gold glow behind title
    UiText("NIGHTTIDE", titleX + 3, titleY + 3, 62, Fade(Color{135, 24, 32, 255}, 0.70f));
    UiText("NIGHTTIDE", titleX, titleY, 62, GOLD);
    DrawRectangle(titleX, titleY + 66, 330, 2, Fade(GOLD, 0.65f));
    DrawPoly({static_cast<float>(titleX) + 165.0f, static_cast<float>(titleY + 67)}, 4, 5.5f, 0.0f, GOLD);
    UiText("CROWN OF THE DROWNED ARMADA", titleX + 2, titleY + 78, 15, Color{215, 194, 158, 255});

    // Interactive Marooned-style vertical button stack (with Gothic slide-right hover & crimson-gold accent!)
    int selZone = std::max(0, std::min(3, game.menuSelectedZone));
    for (int i = 0; i < L.btnCount; ++i)
    {
        Rectangle r = L.buttons[i];
        bool hovered = CheckCollisionPointRec(mouse, r);
        bool selected = (i == game.menuSelectedIdx) || hovered;
        if (selected)
            r.x += 10.0f;

        Color bg = selected ? Fade(Color{42, 28, 20, 255}, 0.92f) : Fade(Color{12, 14, 20, 255}, 0.78f);
        Color border = selected ? GOLD : Fade(Color{118, 108, 92, 255}, 0.55f);
        DrawRectangleRec(r, bg);
        DrawRectangleLinesEx(r, selected ? 1.8f : 1.0f, border);
        if (selected)
        {
            DrawRectangle(static_cast<int>(r.x), static_cast<int>(r.y), 5, static_cast<int>(r.height),
                          Color{215, 58, 42, 255});
            DrawPoly({r.x + r.width - 16.0f, r.y + r.height * 0.5f}, 4, 4.5f, 0.0f, GOLD);
        }

        const char *label = "";
        int act = L.actionIds[i];
        if (act == 0)
            label = "CONTINUE VOYAGE";
        else if (act == 1)
            label = hasSave ? "NEW VOYAGE" : "BEGIN VOYAGE";
        else if (act == 2)
            label = TextFormat("ACT %s:  < %s >", MENU_REALMS[static_cast<size_t>(selZone)].roman,
                               MENU_REALMS[static_cast<size_t>(selZone)].name);
        else if (act == 3)
            label = (game.menuPanel == 1) ? "OPTIONS  [OPEN]" : "OPTIONS";
        else if (act == 4)
            label = (game.menuPanel == 2) ? "CONTROLS  [OPEN]" : "CONTROLS";
        else
            label = "QUIT";

        Color txtCol = selected ? GOLD : Color{218, 212, 200, 255};
        if (act == 5 && selected)
            txtCol = Color{245, 115, 105, 255};
        int fontSize = (act == 2) ? 16 : 19;
        UiText(label, static_cast<int>(r.x) + 18, static_cast<int>(r.y + (r.height - fontSize) * 0.5f), fontSize, txtCol);
    }

    // Right Contextual Panel (Realm Blueprint Chronicle / Interactive Options Sliders / Controls Guide)
    Rectangle p = L.rightPanel;
    DrawGothicFrame(p, Fade(Color{11, 13, 19, 255}, 0.88f), Fade(GOLD, 0.62f));
    int px = static_cast<int>(p.x);
    int py = static_cast<int>(p.y);
    int pw = static_cast<int>(p.width);

    if (game.menuPanel == 1)
    {
        // OPTIONS PANEL (Draggable Mouse Sliders + Visual Preset + Fullscreen)
        const char *hdr = "CAPTAIN'S OPTIONS";
        UiText(hdr, px + (pw - UiMeasure(hdr, 24)) / 2, py + 22, 24, GOLD);
        DrawLine(px + 30, py + 58, px + pw - 30, py + 58, Fade(GOLD, 0.40f));

        auto drawSlider = [&](Rectangle track, const char *name, const char *valText, float t, bool active)
        {
            UiText(name, static_cast<int>(track.x), static_cast<int>(track.y) - 26, 16, RAYWHITE);
            int vw = UiMeasure(valText, 16);
            UiText(valText, static_cast<int>(track.x + track.width) - vw, static_cast<int>(track.y) - 26, 16, GOLD);

            DrawRectangleRec(track, Color{24, 26, 36, 255});
            DrawRectangle(static_cast<int>(track.x), static_cast<int>(track.y),
                          static_cast<int>(track.width * Clamp(t, 0.0f, 1.0f)), static_cast<int>(track.height),
                          active ? Color{215, 155, 55, 255} : Color{168, 42, 48, 255});
            DrawRectangleLinesEx(track, 1.2f, active ? GOLD : Fade(GOLD, 0.55f));

            float knobX = track.x + track.width * Clamp(t, 0.0f, 1.0f);
            float knobY = track.y + track.height * 0.5f;
            DrawPoly({knobX, knobY}, 4, 9.0f, 0.0f, active ? WHITE : GOLD);
        };

        float sensT = Clamp((game.mouseSensitivity - 0.0010f) / (0.0060f - 0.0010f), 0.0f, 1.0f);
        int sensPct = static_cast<int>(roundf((game.mouseSensitivity / 0.0025f) * 100.0f));
        drawSlider(L.sensSlider, "Mouse Sensitivity", TextFormat("%d%%", sensPct), sensT, game.menuDraggingSlider == 1);

        float volT = Clamp(game.audio.masterVolume, 0.0f, 1.0f);
        int volPct = static_cast<int>(roundf(volT * 100.0f));
        drawSlider(L.volSlider, "Master Audio Volume", TextFormat("%d%%", volPct), volT, game.menuDraggingSlider == 2);

        auto drawOptBtn = [&](Rectangle br, const char *txt)
        {
            bool hov = CheckCollisionPointRec(mouse, br);
            DrawRectangleRec(br, hov ? Color{44, 34, 26, 245} : Color{22, 24, 34, 235});
            DrawRectangleLinesEx(br, 1.2f, hov ? GOLD : Fade(GOLD, 0.45f));
            int tw = UiMeasure(txt, 16);
            UiText(txt, static_cast<int>(br.x + (br.width - tw) * 0.5f), static_cast<int>(br.y) + 13, 16,
                   hov ? GOLD : RAYWHITE);
        };

        drawOptBtn(L.visModeBtn, TextFormat("Visual Style:  %s", GetVisualModeName(game.visualMode)));
        drawOptBtn(L.fullscreenBtn, IsWindowFullscreen() ? "Display:  Fullscreen  [Click to Toggle]"
                                                         : "Display:  Windowed  [Click to Toggle]");

        const char *foot = "Drag sliders with Mouse or click buttons";
        UiText(foot, px + (pw - UiMeasure(foot, 13)) / 2, py + static_cast<int>(p.height) - 34, 13, GRAY);
    }
    else if (game.menuPanel == 2)
    {
        // CONTROLS & COMBAT GUIDE PANEL
        const char *hdr = "COMBAT & CONTROLS";
        UiText(hdr, px + (pw - UiMeasure(hdr, 24)) / 2, py + 22, 24, GOLD);
        DrawLine(px + 30, py + 58, px + pw - 30, py + 58, Fade(GOLD, 0.40f));

        struct CtrlRow
        {
            const char *key;
            const char *desc;
        };
        static constexpr CtrlRow ROWS[11] = {
            {"W / A / S / D", "Move & Push Puzzle Crates"},
            {"SHIFT / SPACE", "Sprint  /  Jump"},
            {"Q  or  L-ALT", "Quickstep Dodge (evade Crimson strikes!)"},
            {"LMB  /  HOLD LMB", "3-Hit Combo / Charged Cinder Cleave"},
            {"RMB (Sword / Staff)", "Parry & Reflect Orbs / Ember Nova"},
            {"E", "Open Doors / Chests / Talk / Portal"},
            {"1  /  2", "Corsair's Longsword  /  Ember Staff"},
            {"H  /  J", "Crimson Rum (+38 HP) / Mana Vial (+55)"},
            {"B  /  C (Candlelight)", "Rest Checkpoint  /  Corsair's Forge"},
            {"M", "Open Full Cartographer's Dungeon Map"},
            {"TAB  /  ESC", "Corsair's Ledger & Relics  /  Pause"}};

        int ry = py + 76;
        for (const auto &row : ROWS)
        {
            UiText(row.key, px + 28, ry, 15, GOLD);
            UiText(row.desc, px + 178, ry, 14, Color{220, 218, 210, 255});
            ry += 31;
        }
    }
    else
    {
        // DEFAULT PANEL: REALM CHRONICLE & LIVE DUNGEON BLUEPRINT PREVIEW!
        const MenuRealmInfo &ri = MENU_REALMS[static_cast<size_t>(selZone)];
        UiText(ri.tier, px + (pw - UiMeasure(ri.tier, 13)) / 2, py + 20, 13, Color{165, 205, 235, 255});
        const char *rTitle = TextFormat("%s.  %s", ri.roman, ri.name);
        UiText(rTitle, px + (pw - UiMeasure(rTitle, 23)) / 2, py + 40, 23, GOLD);
        DrawLine(px + 34, py + 72, px + pw - 34, py + 72, Fade(GOLD, 0.40f));

        // Crisp Marooned-style pixel-art dungeon blueprint preview inside an aged obsidian-gold frame!
        int mapBox = 186;
        int mx = px + (pw - mapBox) / 2;
        int my = py + 86;
        DrawRectangle(mx - 4, my - 4, mapBox + 8, mapBox + 8, Color{6, 8, 12, 255});
        DrawRectangleLines(mx - 4, my - 4, mapBox + 8, mapBox + 8, Fade(GOLD, 0.65f));
        Texture2D previewTex = g_realmPreviews[static_cast<size_t>(selZone)];
        if (previewTex.id != 0)
        {
            Rectangle src = {0.0f, 0.0f, static_cast<float>(previewTex.width), static_cast<float>(previewTex.height)};
            Rectangle dst = {static_cast<float>(mx), static_cast<float>(my), static_cast<float>(mapBox), static_cast<float>(mapBox)};
            DrawTexturePro(previewTex, src, dst, {0.0f, 0.0f}, 0.0f, WHITE);
        }

        DrawWrappedCenteredText(ri.desc, px + pw / 2, my + mapBox + 18, pw - 56, 15, Color{222, 216, 204, 255});

        // Bottom signature NIGHTTIDE seal bar
        const char *sealText = "Plunder Gold  ·  Shatter 3 Tide Anchors  ·  Claim the Admiral's Crown";
        UiText(sealText, px + (pw - UiMeasure(sealText, 12)) / 2, py + static_cast<int>(p.height) - 30, 12,
               Fade(GOLD, 0.85f));
    }

    // Bottom status bar
    const char *verStr = "NIGHTTIDE  ·  Dark Pirate × Royal Gothic Dungeon RPG   |   Mouse or [W/S] + [ENTER]";
    UiText(verStr, 62, screenH - 34, 13, Color{155, 160, 174, 220});
}

void DrawBossCutsceneOverlay(const Game &game)
{
    int screenH = GetScreenHeight();
    float alpha = Clamp(sinf((1.0f - Clamp(game.bossCutsceneTimer / 2.6f, 0.0f, 1.0f)) * PI) * 1.45f, 0.0f, 1.0f);
    DrawCenteredText("LORD-ADMIRAL SER ALDRIC", screenH - 170, 40, Fade(GOLD, alpha));
    DrawCenteredText("SOVEREIGN OF THE DROWNED ARMADA", screenH - 122, 20, Fade(Color{195, 215, 235, 255}, alpha));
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
    DrawCenteredText("THE DROWNED CROWN IS YOURS", centerY - 144, 44, GOLD);
    DrawCenteredText(TextFormat("CORSAIR RANK: %c   %s", rank,
                                game.ngPlusLevel > 0 ? TextFormat("[VOYAGE NG+%d]", game.ngPlusLevel) : "[FIRST VOYAGE]"),
                     centerY - 90, 24, rankCol);
    DrawWrappedCenteredText(
        "The Grand Nighttide Anchor shatters beneath your blade. As the Drowned Armada's curse breaks across the Molten Foundry, the black tide ebbs from Oakhaven Harbor — and the Crownless Corsair reigns supreme.",
        screenW / 2, centerY - 48, 640, 18, SKYBLUE);
    DrawCenteredText(TextFormat("Days Survived: %d   |   Deaths: %d   |   Relics Claimed: %d / %d",
                                game.clock.dayCount, game.deathCount, CountOwnedRelics(game.player), RELIC_COUNT),
                     centerY + 34, 18, WHITE);
    DrawCenteredText(TextFormat("Foes Slain: %d   |   Ledger Lore: %d / %d   |   Secrets Found: %d",
                                game.totalKills, loreFound, static_cast<int>(LORE_ENTRY_COUNT), game.secretsFound),
                     centerY + 62, 17, GOLD);
    DrawCenteredText(TextFormat("[G] Sail into NIGHTTIDE NG+%d (Keep Upgrades & Relics, Deadlier Foes)", game.ngPlusLevel + 1),
                     centerY + 104, 21, Color{255, 170, 75, 255});
    DrawCenteredText("[SPACE] Keep Plundering   |   [ENTER] Fresh New Voyage", centerY + 136, 18, LIGHTGRAY);
    (void)totalLit;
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

    static constexpr const char *PREVIEW_PATHS[4] = {
        "assets/maps/marooned_d1.png",
        "assets/maps/marooned_d2.png",
        "assets/maps/marooned_d3.png",
        "assets/maps/marooned_d4.png"};
    for (size_t i = 0; i < 4; ++i)
    {
        g_realmPreviews[i] = {};
        if (FileExists(PREVIEW_PATHS[i]))
        {
            g_realmPreviews[i] = LoadTexture(PREVIEW_PATHS[i]);
            if (g_realmPreviews[i].id != 0)
                SetTextureFilter(g_realmPreviews[i], TEXTURE_FILTER_POINT);
        }
    }
}

void UnloadGameUI()
{
    for (auto &t : g_realmPreviews)
    {
        if (t.id != 0)
            UnloadTexture(t);
        t = {};
    }
    if (g_hasCustomFont && g_uiFont.texture.id != 0)
        UnloadFont(g_uiFont);
    g_uiFont = {};
    g_hasCustomFont = false;
}

void RenderLoadingScreenFrame(float progress01, const char *title, const char *stageText, int tipIndex)
{
    (void)title;
    (void)stageText;
    (void)tipIndex;
    if (!IsWindowReady())
        return;

    const int sw = GetScreenWidth();
    const int sh = GetScreenHeight();
    const float p = Clamp(progress01, 0.0f, 1.0f);

    BeginDrawing();
    ClearBackground(Color{7, 8, 13, 255});
    DrawRectangleGradientV(0, 0, sw, sh, Color{10, 11, 18, 255}, Color{16, 11, 16, 255});

    // Clean, minimal Gothic Loading screen — just "Loading..." and a sleek progress bar
    int cy = sh / 2;
    DrawCenteredText("Loading...", cy - 34, 34, GOLD);

    const int barW = std::min(380, sw - 160);
    const int barH = 10;
    const int bx = (sw - barW) / 2;
    const int by = cy + 16;
    DrawRectangle(bx - 2, by - 2, barW + 4, barH + 4, Color{12, 13, 20, 255});
    DrawRectangleLines(bx - 2, by - 2, barW + 4, barH + 4, Fade(GOLD, 0.65f));

    int fillW = static_cast<int>(static_cast<float>(barW) * p);
    if (fillW > 0)
    {
        DrawRectangleGradientH(bx, by, fillW, barH, Color{150, 28, 36, 255}, Color{240, 180, 62, 255});
    }

    EndDrawing();
}

void UpdateTitleMenuUI(Game &game)
{
    const bool hasSave = HasSaveFile();
    const TitleMenuLayout L = ComputeTitleMenuLayout(hasSave);
    const Vector2 mouse = GetMousePosition();

    if (game.menuSelectedIdx < 0 || game.menuSelectedIdx >= L.btnCount)
        game.menuSelectedIdx = 0;

    // 1. Keyboard vertical navigation
    if (IsKeyPressed(KEY_DOWN) || IsKeyPressed(KEY_S))
    {
        game.menuSelectedIdx = (game.menuSelectedIdx + 1) % L.btnCount;
        PlaySfx(game.audio, SfxId::Pickup, 0.35f);
    }
    else if (IsKeyPressed(KEY_UP) || IsKeyPressed(KEY_W))
    {
        game.menuSelectedIdx = (game.menuSelectedIdx + L.btnCount - 1) % L.btnCount;
        PlaySfx(game.audio, SfxId::Pickup, 0.35f);
    }

    // 2. Mouse hover tracks selection cleanly
    static int prevHover = -1;
    int curHover = -1;
    for (int i = 0; i < L.btnCount; ++i)
    {
        if (CheckCollisionPointRec(mouse, L.buttons[i]))
        {
            curHover = i;
            game.menuSelectedIdx = i;
            break;
        }
    }
    if (curHover >= 0 && curHover != prevHover)
        PlaySfx(game.audio, SfxId::Pickup, 0.25f);
    prevHover = curHover;

    // 3. Interactive Right-Panel Options Sliders & Buttons
    if (game.menuPanel == 1)
    {
        Rectangle sensHit = {L.sensSlider.x, L.sensSlider.y - 12.0f, L.sensSlider.width, L.sensSlider.height + 24.0f};
        Rectangle volHit = {L.volSlider.x, L.volSlider.y - 12.0f, L.volSlider.width, L.volSlider.height + 24.0f};

        if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT))
        {
            if (CheckCollisionPointRec(mouse, sensHit))
                game.menuDraggingSlider = 1;
            else if (CheckCollisionPointRec(mouse, volHit))
                game.menuDraggingSlider = 2;
            else if (CheckCollisionPointRec(mouse, L.visModeBtn))
            {
                game.visualMode = (game.visualMode + 1) % 3;
                PlaySfx(game.audio, SfxId::Pickup, 0.45f);
            }
            else if (CheckCollisionPointRec(mouse, L.fullscreenBtn))
            {
                ToggleFullscreen();
                PlaySfx(game.audio, SfxId::Pickup, 0.45f);
            }
        }
        if (!IsMouseButtonDown(MOUSE_BUTTON_LEFT))
            game.menuDraggingSlider = 0;

        if (game.menuDraggingSlider == 1)
        {
            float t = Clamp((mouse.x - L.sensSlider.x) / fmaxf(1.0f, L.sensSlider.width), 0.0f, 1.0f);
            game.mouseSensitivity = Lerp(0.0010f, 0.0060f, t);
            game.camera.mouseSensitivity = game.mouseSensitivity;
        }
        else if (game.menuDraggingSlider == 2)
        {
            float t = Clamp((mouse.x - L.volSlider.x) / fmaxf(1.0f, L.volSlider.width), 0.0f, 1.0f);
            SetAudioMasterVolume(game.audio, t);
        }
    }

    // 4. Left / Right keyboard support for Realm Select
    int activeAction = L.actionIds[game.menuSelectedIdx];
    if (activeAction == 2)
    {
        if (IsKeyPressed(KEY_RIGHT) || IsKeyPressed(KEY_D))
        {
            game.menuSelectedZone = (game.menuSelectedZone + 1) % 4;
            game.menuPanel = 0;
            PlaySfx(game.audio, SfxId::Pickup, 0.40f);
        }
        else if (IsKeyPressed(KEY_LEFT) || IsKeyPressed(KEY_A))
        {
            game.menuSelectedZone = (game.menuSelectedZone + 3) % 4;
            game.menuPanel = 0;
            PlaySfx(game.audio, SfxId::Pickup, 0.40f);
        }
    }

    // 5. Execute button on Click or Enter/Space
    bool activate = IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_SPACE) ||
                    (curHover >= 0 && IsMouseButtonPressed(MOUSE_BUTTON_LEFT));
    if (activate)
    {
        PlaySfx(game.audio, SfxId::Craft, 0.65f);
        switch (activeAction)
        {
        case 0: // Continue saved pilgrimage
            LaunchGameFromMenu(game, true, game.menuSelectedZone);
            break;
        case 1: // Begin / New pilgrimage in selected realm
            LaunchGameFromMenu(game, false, game.menuSelectedZone);
            break;
        case 2: // Cycle selected Realm & focus Realm Preview panel
            game.menuSelectedZone = (game.menuSelectedZone + 1) % 4;
            game.menuPanel = 0;
            break;
        case 3: // Toggle Options panel
            game.menuPanel = (game.menuPanel == 1) ? 0 : 1;
            break;
        case 4: // Toggle Controls panel
            game.menuPanel = (game.menuPanel == 2) ? 0 : 2;
            break;
        case 5: // Quit
            game.shouldQuit = true;
            break;
        default:
            break;
        }
    }
}

void UpdatePauseMenuUI(Game &game)
{
    if (IsKeyPressed(KEY_ESCAPE))
    {
        game.menuDraggingSlider = 0;
        DisableCursor();
        PollInputEvents();
        game.state = GameState::Playing;
        return;
    }

    const TitleMenuLayout L = ComputePauseMenuLayout();
    const Vector2 mouse = GetMousePosition();

    if (game.menuSelectedIdx < 0 || game.menuSelectedIdx >= L.btnCount)
        game.menuSelectedIdx = 0;

    // 1. Keyboard vertical navigation
    if (IsKeyPressed(KEY_DOWN) || IsKeyPressed(KEY_S))
    {
        game.menuSelectedIdx = (game.menuSelectedIdx + 1) % L.btnCount;
        PlaySfx(game.audio, SfxId::Pickup, 0.35f);
    }
    else if (IsKeyPressed(KEY_UP) || IsKeyPressed(KEY_W))
    {
        game.menuSelectedIdx = (game.menuSelectedIdx + L.btnCount - 1) % L.btnCount;
        PlaySfx(game.audio, SfxId::Pickup, 0.35f);
    }

    // 2. Mouse hover tracks selection cleanly
    static int prevPauseHover = -1;
    int curHover = -1;
    for (int i = 0; i < L.btnCount; ++i)
    {
        if (CheckCollisionPointRec(mouse, L.buttons[i]))
        {
            curHover = i;
            game.menuSelectedIdx = i;
            break;
        }
    }
    if (curHover >= 0 && curHover != prevPauseHover)
        PlaySfx(game.audio, SfxId::Pickup, 0.25f);
    prevPauseHover = curHover;

    // 3. Interactive Right-Panel Options Sliders & Buttons
    if (game.menuPanel == 1)
    {
        Rectangle sensHit = {L.sensSlider.x, L.sensSlider.y - 12.0f, L.sensSlider.width, L.sensSlider.height + 24.0f};
        Rectangle volHit = {L.volSlider.x, L.volSlider.y - 12.0f, L.volSlider.width, L.volSlider.height + 24.0f};

        if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT))
        {
            if (CheckCollisionPointRec(mouse, sensHit))
                game.menuDraggingSlider = 1;
            else if (CheckCollisionPointRec(mouse, volHit))
                game.menuDraggingSlider = 2;
            else if (CheckCollisionPointRec(mouse, L.visModeBtn))
            {
                game.visualMode = (game.visualMode + 1) % 3;
                PlaySfx(game.audio, SfxId::Pickup, 0.45f);
            }
            else if (CheckCollisionPointRec(mouse, L.fullscreenBtn))
            {
                ToggleFullscreen();
                PlaySfx(game.audio, SfxId::Pickup, 0.45f);
            }
        }
        if (!IsMouseButtonDown(MOUSE_BUTTON_LEFT))
            game.menuDraggingSlider = 0;

        if (game.menuDraggingSlider == 1)
        {
            float t = Clamp((mouse.x - L.sensSlider.x) / fmaxf(1.0f, L.sensSlider.width), 0.0f, 1.0f);
            game.mouseSensitivity = Lerp(0.0010f, 0.0060f, t);
            game.camera.mouseSensitivity = game.mouseSensitivity;
        }
        else if (game.menuDraggingSlider == 2)
        {
            float t = Clamp((mouse.x - L.volSlider.x) / fmaxf(1.0f, L.volSlider.width), 0.0f, 1.0f);
            SetAudioMasterVolume(game.audio, t);
        }
    }

    // 4. Execute button on Click or Enter/Space
    bool activate = IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_SPACE) ||
                    (curHover >= 0 && IsMouseButtonPressed(MOUSE_BUTTON_LEFT));
    if (activate)
    {
        int activeAction = L.actionIds[game.menuSelectedIdx];
        switch (activeAction)
        {
        case 0: // Resume Voyage
            PlaySfx(game.audio, SfxId::Pickup, 0.45f);
            game.menuDraggingSlider = 0;
            DisableCursor();
            PollInputEvents();
            game.state = GameState::Playing;
            break;
        case 1: // Save Voyage
            if (SaveGameState(game))
            {
                PlaySfx(game.audio, SfxId::Craft, 0.70f);
                game.statusToast = "Voyage Saved!";
                game.statusToastTimer = 1.8f;
            }
            break;
        case 2: // Toggle Options panel
            PlaySfx(game.audio, SfxId::Pickup, 0.40f);
            game.menuPanel = (game.menuPanel == 1) ? 0 : 1;
            break;
        case 3: // Toggle Controls panel
            PlaySfx(game.audio, SfxId::Pickup, 0.40f);
            game.menuPanel = (game.menuPanel == 2) ? 0 : 2;
            break;
        case 4: // Return to Main Menu
            PlaySfx(game.audio, SfxId::Craft, 0.55f);
            game.menuSelectedIdx = 0;
            game.menuPanel = 0;
            game.menuDraggingSlider = 0;
            EnableCursor();
            game.state = GameState::Title;
            break;
        case 5: // Quit
            game.shouldQuit = true;
            break;
        default:
            break;
        }
    }
}

void DrawGameUI(const Game &game)
{
    if (game.state == GameState::Paused)
        DrawFPS(12, 12);
    switch (game.state)
    {
    case GameState::Title:
        DrawTitleOverlay(game);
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
    case GameState::FullMap:
        DrawHUD(game);
        DrawFullMapOverlay(game);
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
