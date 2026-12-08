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
        if (enemy.state == EnemyState::Dead || enemy.type == EnemyType::Boss)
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
    static constexpr const char *SLOT_LABELS[4] = {"[1] Sword", "[2] Axe", "[3] Xbow", "[4] Staff"};
    const int slotW = 92;
    const int slotH = 30;
    const int gap = 6;
    const int totalW = slotW * 4 + gap * 3;
    const int startX = (screenW - totalW) / 2;
    const int startY = screenH - slotH - 12;

    for (int i = 0; i < 4; ++i)
    {
        int x = startX + i * (slotW + gap);
        bool active = (static_cast<int>(game.weapon.activeType) == i);
        Color bg = active ? Fade(Color{42, 34, 18, 255}, 0.88f) : Fade(BLACK, 0.58f);
        Color border = active ? GOLD : DARKGRAY;
        Color txtCol = active ? GOLD : LIGHTGRAY;

        DrawRectangle(x, startY, slotW, slotH, bg);
        DrawRectangleLines(x, startY, slotW, slotH, border);

        int tw = MeasureText(SLOT_LABELS[i], 14);
        DrawText(SLOT_LABELS[i], x + (slotW - tw) / 2, startY + 8, 14, txtCol);
    }

    // Show ammo / upgrade tags subtly above active hotbar
    if (game.weapon.activeType == WeaponType::Crossbow)
    {
        DrawCenteredText(TextFormat("Bolts: %d", GetItemCount(game.player, ItemType::Bolt)),
                         startY - 20, 16, YELLOW);
    }
    else if (game.weapon.activeType == WeaponType::EmberStaff && game.player.staffUpgradeLevel > 0)
    {
        DrawCenteredText(TextFormat("Ember Staff +%d", game.player.staffUpgradeLevel),
                         startY - 20, 15, ORANGE);
    }
    else if (IsMeleeWeapon(game.weapon) && game.player.meleeUpgradeLevel > 0)
    {
        DrawCenteredText(TextFormat("%s +%d", GetWeaponName(game.weapon.activeType), game.player.meleeUpgradeLevel),
                         startY - 20, 15, GOLD);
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
    else if (game.weapon.activeType == WeaponType::Crossbow && game.weapon.aimBlend > 0.35f)
    {
        int r = static_cast<int>(Lerp(16.0f, 8.0f, game.weapon.aimBlend));
        DrawLine(midX - r - 4, midY, midX - r + 2, midY, WHITE);
        DrawLine(midX + r - 2, midY, midX + r + 4, midY, WHITE);
        DrawLine(midX, midY - r - 4, midX, midY - r + 2, WHITE);
        DrawLine(midX, midY + r - 2, midX, midY + r + 4, WHITE);
    }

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

    // Health and Mana bars (bottom-left)
    const int barX = 16;
    const int barW = 220;
    const int hpBarH = 22;
    const int mpBarH = 14;
    const int mpBarY = screenH - 28;
    const int hpBarY = mpBarY - hpBarH - 5;

    float hpRatio = (player.maxHealth > 0.0f) ? Clamp(player.health / player.maxHealth, 0.0f, 1.0f) : 0.0f;
    DrawRectangle(barX, hpBarY, barW, hpBarH, Fade(BLACK, 0.65f));
    DrawRectangle(barX + 2, hpBarY + 2, static_cast<int>((barW - 4) * hpRatio), hpBarH - 4, RED);
    DrawRectangleLines(barX, hpBarY, barW, hpBarH, DARKGRAY);
    DrawText(TextFormat("HP: %.0f / %.0f", player.health, player.maxHealth), barX + 8, hpBarY + 3, 16, WHITE);

    float mpRatio = (player.maxMana > 0.0f) ? Clamp(player.mana / player.maxMana, 0.0f, 1.0f) : 0.0f;
    DrawRectangle(barX, mpBarY, barW, mpBarH, Fade(BLACK, 0.65f));
    DrawRectangle(barX + 2, mpBarY + 2, static_cast<int>((barW - 4) * mpRatio), mpBarH - 4, Color{48, 130, 235, 255});
    DrawRectangleLines(barX, mpBarY, barW, mpBarH, DARKGRAY);
    DrawText(TextFormat("MP: %.0f / %.0f", player.mana, player.maxMana), barX + 8, mpBarY + 1, 12, WHITE);

    // Compact 2-line inventory readout above HP bar
    DrawText(TextFormat("HP[H]:%d  MP[J]:%d  Key:%d  Fuel:%d",
                        GetItemCount(player, ItemType::HealthPotion),
                        GetItemCount(player, ItemType::ManaPotion),
                        GetItemCount(player, ItemType::Key),
                        GetItemCount(player, ItemType::Fuel)),
             barX, hpBarY - 38, 15, LIGHTGRAY);
    DrawText(TextFormat("Gold:%d  Bone:%d  Fang:%d  Bolt:%d",
                        GetItemCount(player, ItemType::Gold),
                        GetItemCount(player, ItemType::Bone),
                        GetItemCount(player, ItemType::Fang),
                        GetItemCount(player, ItemType::Bolt)),
             barX, hpBarY - 20, 15, Color{215, 200, 165, 255});

    // Weapon hotbar (bottom-center)
    DrawWeaponHotbar(game, screenW, screenH);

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

    // Current zone status (top-left)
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
    DrawRectangle(panelX, 10, panelW, 108, Fade(BLACK, 0.55f));
    DrawText(TextFormat("Day %d  %02d:%02d  [%s]", game.clock.dayCount, hours, minutes,
                        GetTimePhaseName(game.lighting.phase)),
             panelX + 10, 16, 17, phaseColor);
    DrawText(TextFormat("Weather: %s", weatherLabel), panelX + 10, 38, 16,
             (game.weather.type == WeatherType::Rain) ? SKYBLUE : LIGHTGRAY);
    DrawText(TextFormat("Braziers Lit: %d / %d", litBraziers, totalBraziers), panelX + 10, 58, 16,
             (totalBraziers > 0 && litBraziers == totalBraziers) ? GOLD : ORANGE);
    DrawText("[T] +2h   [R] Rain", panelX + 10, 78, 13, GRAY);
    DrawText("[F5] Save  [F9] Load", panelX + 10, 93, 13, LIGHTGRAY);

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
    DrawRectangle(0, 0, screenW, screenH, Fade(BLACK, 0.68f));

    const int boxW = 540;
    const int boxH = 390;
    const int bx = (screenW - boxW) / 2;
    const int by = (screenH - boxH) / 2;

    DrawRectangle(bx, by, boxW, boxH, Color{18, 20, 28, 245});
    DrawRectangleLines(bx, by, boxW, boxH, GOLD);

    DrawCenteredText("FIELD FORGE & ALCHEMY", by + 16, 26, GOLD);
    DrawCenteredText(TextFormat("Gold: %d   Bones: %d   Fangs: %d   Fuel: %d",
                                GetItemCount(game.player, ItemType::Gold),
                                GetItemCount(game.player, ItemType::Bone),
                                GetItemCount(game.player, ItemType::Fang),
                                GetItemCount(game.player, ItemType::Fuel)),
                     by + 50, 16, SKYBLUE);

    int count = GetCraftRecipeCount();
    for (int i = 0; i < count; ++i)
    {
        const CraftRecipe &r = GetCraftRecipe(i);
        bool maxed = IsCraftRecipeMaxed(game.player, i);
        bool canCraft = CanCraftRecipe(game.player, i);

        int ry = by + 84 + i * 44;
        Color rowBg = canCraft ? Color{34, 38, 48, 235} : Color{24, 24, 30, 210};
        Color border = canCraft ? Color{190, 155, 65, 220} : Color{60, 62, 72, 200};
        DrawRectangle(bx + 20, ry, boxW - 40, 36, rowBg);
        DrawRectangleLines(bx + 20, ry, boxW - 40, 36, border);

        const char *statusLabel = maxed ? "[MAX]" : (canCraft ? "READY" : "NEED");
        Color nameCol = maxed ? GRAY : (canCraft ? WHITE : LIGHTGRAY);
        Color costCol = maxed ? GRAY : (canCraft ? GOLD : Color{140, 110, 95, 255});

        DrawText(TextFormat("[%d] %s", i + 1, r.name), bx + 32, ry + 9, 17, nameCol);
        int cw = MeasureText(r.description, 15);
        DrawText(r.description, bx + boxW - cw - 86, ry + 10, 15, costCol);
        DrawText(statusLabel, bx + boxW - 76, ry + 10, 14, maxed ? GRAY : (canCraft ? GREEN : ORANGE));
    }

    DrawCenteredText("Press [1-6] to Craft  |  [C] or [RMB] to Close", by + boxH - 28, 16, LIGHTGRAY);
}

void DrawTitleOverlay()
{
    int screenW = GetScreenWidth();
    int screenH = GetScreenHeight();
    DrawRectangle(0, 0, screenW, screenH, Fade(BLACK, 0.72f));

    int centerY = screenH / 2;
    DrawCenteredText("NIGHTTIDE", centerY - 104, 56, GOLD);
    DrawCenteredText("WASD: Move | Shift: Sprint | Space: Jump | E: Interact | H/J: HP/MP Potion", centerY - 20, 17, SKYBLUE);
    DrawCenteredText("1-4: Weapons (Sword / Axe / Crossbow / Staff) | LMB: Attack | RMB: Parry / Aim", centerY + 6, 17, GOLD);
    DrawCenteredText("Light Braziers & Press [C] in Firelight to Craft | [F5] Save  [F9] Load", centerY + 32, 16, ORANGE);
    if (HasSaveFile())
    {
        DrawCenteredText("PRESS ENTER OR CLICK TO CONTINUE SAVED RUN", centerY + 78, 22, GREEN);
        DrawCenteredText("PRESS [N] TO START A NEW GAME", centerY + 110, 18, WHITE);
    }
    else
    {
        DrawCenteredText("PRESS ENTER OR CLICK TO START", centerY + 82, 24, WHITE);
    }
}

void DrawVictoryOverlay(const Game &game)
{
    int screenW = GetScreenWidth();
    int screenH = GetScreenHeight();
    DrawRectangle(0, 0, screenW, screenH, Fade(BLACK, 0.78f));

    int clearedCount = 0;
    int totalLit = 0;
    for (const auto &z : game.zones)
    {
        if (z.cleared)
            clearedCount++;
        if (z.initialized)
            totalLit += CountLitBraziers(z.world);
    }

    int centerY = screenH / 2;
    DrawCenteredText("VICTORY", centerY - 100, 60, GOLD);
    DrawCenteredText("The Warden of the Tide has fallen. The lighthouse burns again.", centerY - 26, 20, SKYBLUE);
    DrawCenteredText(TextFormat("Days Survived: %d   |   Zones Cleared: %d / %d   |   Braziers Lit: %d",
                                game.clock.dayCount, clearedCount, static_cast<int>(game.zones.size()), totalLit),
                     centerY + 14, 18, WHITE);
    DrawCenteredText("[SPACE] Keep Exploring   |   [ENTER] New Run", centerY + 74, 22, ORANGE);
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
    case GameState::Crafting:
        DrawHUD(game);
        DrawCraftingOverlay(game);
        break;
    case GameState::Victory:
        DrawHUD(game);
        DrawVictoryOverlay(game);
        break;
    case GameState::DeadScene:
        DrawDeadSceneOverlay(game.deadTimer);
        break;
    }
}
