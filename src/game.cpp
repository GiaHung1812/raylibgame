#include "game.h"
#include <raymath.h>
#include <rlgl.h>
#include <algorithm>
#include <array>
#include <cmath>
#include "collisions.h"
#include "crafting.h"
#include "item.h"
#include "save.h"
#include "ui.h"

namespace
{
constexpr float PARRY_WINDOW_SEC = 0.26f;
constexpr float RIPOSTE_WINDOW_SEC = 1.05f;
constexpr float FIREBALL_MANA_COST = 20.0f;
constexpr float EMBER_NOVA_MANA_COST = 28.0f;

float RandSpark(float minVal, float maxVal)
{
    float u = static_cast<float>(GetRandomValue(0, 10000)) / 10000.0f;
    return minVal + (maxVal - minVal) * u;
}

void ShowToast(Game &game, const char *msg, float duration = 2.0f)
{
    game.statusToast = msg;
    game.statusToastTimer = duration;
}

void ShowDialogue(Game &game, const char *line, float duration = 4.5f)
{
    game.dialogueText = line;
    game.dialogueTimer = duration;
}

void SpawnFloatingNumber(Game &game, Vector3 worldPos, const char *text, Color color,
                         float scale = 1.0f, float duration = 0.85f)
{
    FloatingNumber fn{};
    fn.worldPos = {worldPos.x + RandSpark(-0.14f, 0.14f),
                   worldPos.y + RandSpark(0.05f, 0.22f),
                   worldPos.z + RandSpark(-0.14f, 0.14f)};
    fn.text = text;
    fn.color = color;
    fn.maxLife = duration;
    fn.life = duration;
    fn.scale = scale;
    game.floatingNumbers.push_back(fn);
}

void UpdateFloatingNumbers(std::vector<FloatingNumber> &nums, float dt)
{
    for (auto &n : nums)
    {
        n.life -= dt;
        float progress = 1.0f - Clamp(n.life / fmaxf(n.maxLife, 0.01f), 0.0f, 1.0f);
        n.worldPos.y += (1.15f * (1.0f - progress * 0.65f)) * dt;
    }

    size_t write = 0;
    for (size_t i = 0; i < nums.size(); ++i)
    {
        if (nums[i].life > 0.0f)
            nums[write++] = nums[i];
    }
    nums.resize(write);
}

void SpawnWoodSplinters(Game &game, Vector3 origin)
{
    for (int i = 0; i < 16; ++i)
    {
        CombatSpark sp{};
        sp.position = origin;
        Vector3 dir = {RandSpark(-1.0f, 1.0f), RandSpark(0.25f, 1.25f), RandSpark(-1.0f, 1.0f)};
        if (Vector3LengthSqr(dir) > 0.0001f)
            dir = Vector3Normalize(dir);
        sp.velocity = Vector3Scale(dir, RandSpark(2.0f, 5.4f));
        sp.maxLife = RandSpark(0.55f, 1.05f);
        sp.life = sp.maxLife;
        sp.color = (i % 3 == 0) ? Color{82, 54, 30, 255} : Color{138, 94, 52, 255};
        sp.size = RandSpark(0.036f, 0.056f);
        sp.style = SparkStyle::WoodShard;
        sp.angle = RandSpark(0.0f, 360.0f);
        sp.spinSpeed = RandSpark(-700.0f, 700.0f);
        sp.gravity = 13.0f;
        game.sparks.push_back(sp);
    }
}

void SpawnExplosionSparks(Game &game, Vector3 origin, int count, float minSpeed, float maxSpeed, Color primary)
{
    for (int i = 0; i < count; ++i)
    {
        CombatSpark sp;
        sp.position = origin;
        Vector3 dir = {RandSpark(-1.0f, 1.0f), RandSpark(-0.2f, 1.0f), RandSpark(-1.0f, 1.0f)};
        if (Vector3LengthSqr(dir) > 0.0001f)
            dir = Vector3Normalize(dir);
        sp.velocity = Vector3Scale(dir, RandSpark(minSpeed, maxSpeed));
        sp.maxLife = RandSpark(0.22f, 0.42f);
        sp.life = sp.maxLife;
        sp.color = (i % 3 == 0) ? YELLOW : primary;
        game.sparks.push_back(sp);
    }
}

void SpawnSteelSparks(Game &game, bool isParry)
{
    const Camera3D &cam = game.camera.playerCamera;
    Vector3 camForward = Vector3Normalize(Vector3Subtract(cam.target, cam.position));
    Vector3 camRight = Vector3Normalize(Vector3CrossProduct(camForward, {0.0f, 1.0f, 0.0f}));
    Vector3 camUp = Vector3CrossProduct(camRight, camForward);

    Vector3 origin = Vector3Add(cam.position, Vector3Scale(camForward, 0.80f));
    origin = Vector3Add(origin, Vector3Scale(camRight, -0.04f));
    origin = Vector3Add(origin, Vector3Scale(camUp, -0.04f));

    int count = isParry ? 20 : 8;
    for (int i = 0; i < count; ++i)
    {
        CombatSpark sp;
        sp.position = origin;
        float speed = isParry ? RandSpark(2.4f, 6.2f) : RandSpark(1.4f, 3.6f);
        Vector3 dir = Vector3Add(Vector3Scale(camRight, RandSpark(-1.0f, 1.0f)),
                                 Vector3Scale(camUp, RandSpark(-0.4f, 1.0f)));
        dir = Vector3Add(dir, Vector3Scale(camForward, RandSpark(0.2f, 0.9f)));
        if (Vector3LengthSqr(dir) > 0.0001f)
            dir = Vector3Normalize(dir);

        sp.velocity = Vector3Scale(dir, speed);
        sp.maxLife = isParry ? RandSpark(0.20f, 0.36f) : RandSpark(0.14f, 0.24f);
        sp.life = sp.maxLife;
        sp.color = (i % 3 == 0) ? WHITE : (isParry ? GOLD : ORANGE);
        game.sparks.push_back(sp);
    }
}

void SpawnHitBurst(Game &game, Vector3 origin, Vector3 impactDir, EnemyType enemyType, bool heavy)
{
    Vector3 sprayDir = (Vector3LengthSqr(impactDir) > 0.0001f) ? Vector3Normalize(impactDir) : Vector3{0.0f, 1.0f, 0.0f};
    auto randConeDir = [&](float upMin, float upMax) -> Vector3
    {
        Vector3 jitter = {RandSpark(-0.92f, 0.92f), RandSpark(upMin, upMax), RandSpark(-0.92f, 0.92f)};
        Vector3 dir = Vector3Add(Vector3Scale(sprayDir, RandSpark(0.25f, 0.95f)), jitter);
        return (Vector3LengthSqr(dir) > 0.0001f) ? Vector3Normalize(dir) : Vector3{0.0f, 1.0f, 0.0f};
    };

    if (enemyType == EnemyType::Skeleton)
    {
        // Flying 3D tumbling bones + pale bone-dust bursts (zero blood!)
        int boneCount = heavy ? 9 : 6;
        for (int i = 0; i < boneCount; ++i)
        {
            CombatSpark sp{};
            sp.position = origin;
            sp.velocity = Vector3Scale(randConeDir(0.35f, 1.15f), RandSpark(heavy ? 2.4f : 1.7f, heavy ? 5.2f : 3.9f));
            sp.maxLife = RandSpark(0.85f, 1.45f);
            sp.life = sp.maxLife;
            sp.color = (i % 3 == 0) ? Color{210, 198, 170, 255} : Color{240, 232, 208, 255};
            sp.size = heavy ? RandSpark(0.036f, 0.052f) : RandSpark(0.028f, 0.044f);
            sp.style = SparkStyle::BoneShard;
            sp.angle = RandSpark(0.0f, 360.0f);
            sp.spinSpeed = RandSpark(-680.0f, 680.0f);
            sp.gravity = 12.5f;
            game.sparks.push_back(sp);
        }
        int dustCount = heavy ? 10 : 6;
        for (int i = 0; i < dustCount; ++i)
        {
            CombatSpark sp{};
            sp.position = origin;
            sp.velocity = Vector3Scale(randConeDir(0.1f, 0.8f), RandSpark(0.9f, 2.5f));
            sp.maxLife = RandSpark(0.26f, 0.48f);
            sp.life = sp.maxLife;
            sp.color = Color{195, 186, 165, 220};
            sp.size = RandSpark(0.035f, 0.06f);
            sp.style = SparkStyle::SpectralWisp;
            sp.gravity = 1.5f;
            game.sparks.push_back(sp);
        }
        return;
    }

    if (enemyType == EnemyType::ShadowWraith)
    {
        // Swirling rising spectral violet/black shadow wisps (zero blood!)
        int count = heavy ? 22 : 14;
        for (int i = 0; i < count; ++i)
        {
            CombatSpark sp{};
            sp.position = {origin.x + RandSpark(-0.12f, 0.12f), origin.y + RandSpark(-0.12f, 0.12f), origin.z + RandSpark(-0.12f, 0.12f)};
            sp.velocity = Vector3Scale(randConeDir(0.25f, 1.1f), RandSpark(1.0f, heavy ? 3.8f : 2.8f));
            sp.maxLife = RandSpark(0.42f, 0.82f);
            sp.life = sp.maxLife;
            if (i % 4 == 0)
                sp.color = Color{235, 160, 255, 255};
            else if (i % 2 == 0)
                sp.color = Color{155, 65, 235, 240};
            else
                sp.color = Color{48, 22, 82, 235};
            sp.size = heavy ? RandSpark(0.055f, 0.095f) : RandSpark(0.042f, 0.075f);
            sp.style = SparkStyle::SpectralWisp;
            sp.angle = RandSpark(0.0f, 360.0f);
            sp.spinSpeed = RandSpark(-260.0f, 260.0f);
            sp.gravity = -1.9f; // Floats & curls upward like cursed smoke
            game.sparks.push_back(sp);
        }
        return;
    }

    if (enemyType == EnemyType::CursedGuard || enemyType == EnemyType::CryptBrute)
    {
        // Armored knight / Crypt Brute: steel clang sparks + dark-iron armor chips + heavy crimson blood spray
        int sparkCount = heavy ? 11 : 7;
        for (int i = 0; i < sparkCount; ++i)
        {
            CombatSpark sp{};
            sp.position = origin;
            sp.velocity = Vector3Scale(randConeDir(0.2f, 1.0f), RandSpark(2.6f, 6.2f));
            sp.maxLife = RandSpark(0.18f, 0.34f);
            sp.life = sp.maxLife;
            sp.color = (i % 3 == 0) ? WHITE : GOLD;
            sp.size = 0.022f;
            sp.style = SparkStyle::Spark;
            sp.gravity = 11.5f;
            game.sparks.push_back(sp);
        }
        int shardCount = heavy ? 5 : 3;
        for (int i = 0; i < shardCount; ++i)
        {
            CombatSpark sp{};
            sp.position = origin;
            sp.velocity = Vector3Scale(randConeDir(0.3f, 1.1f), RandSpark(1.8f, 4.4f));
            sp.maxLife = RandSpark(0.65f, 1.15f);
            sp.life = sp.maxLife;
            sp.color = Color{72, 74, 84, 255};
            sp.size = RandSpark(0.032f, 0.048f);
            sp.style = SparkStyle::ArmorShard;
            sp.angle = RandSpark(0.0f, 360.0f);
            sp.spinSpeed = RandSpark(-720.0f, 720.0f);
            sp.gravity = 13.5f;
            game.sparks.push_back(sp);
        }
        int bloodCount = heavy ? 14 : 9;
        for (int i = 0; i < bloodCount; ++i)
        {
            CombatSpark sp{};
            sp.position = origin;
            sp.velocity = Vector3Scale(randConeDir(0.15f, 0.95f), RandSpark(1.5f, heavy ? 4.8f : 3.6f));
            sp.maxLife = RandSpark(0.75f, 1.45f);
            sp.life = sp.maxLife;
            sp.color = (i % 3 == 0) ? Color{125, 10, 18, 255} : Color{198, 20, 30, 255};
            sp.size = heavy ? RandSpark(0.032f, 0.048f) : RandSpark(0.026f, 0.038f);
            sp.style = SparkStyle::BloodDrop;
            sp.gravity = 12.0f;
            game.sparks.push_back(sp);
        }
        return;
    }

    if (enemyType == EnemyType::AshCultist)
    {
        // Occult Hexer: violet-amber arcane sparks + crimson blood spray
        int sparkCount = heavy ? 14 : 9;
        for (int i = 0; i < sparkCount; ++i)
        {
            CombatSpark sp{};
            sp.position = origin;
            sp.velocity = Vector3Scale(randConeDir(0.2f, 1.0f), RandSpark(1.6f, 4.8f));
            sp.maxLife = RandSpark(0.32f, 0.65f);
            sp.life = sp.maxLife;
            sp.color = (i % 3 == 0) ? Color{255, 165, 62, 255} : Color{195, 85, 245, 245};
            sp.size = RandSpark(0.036f, 0.068f);
            sp.style = SparkStyle::SpectralWisp;
            sp.gravity = -1.2f;
            game.sparks.push_back(sp);
        }
        int bloodCount = heavy ? 12 : 8;
        for (int i = 0; i < bloodCount; ++i)
        {
            CombatSpark sp{};
            sp.position = origin;
            sp.velocity = Vector3Scale(randConeDir(0.15f, 0.95f), RandSpark(1.4f, 4.2f));
            sp.maxLife = RandSpark(0.75f, 1.40f);
            sp.life = sp.maxLife;
            sp.color = Color{188, 22, 34, 255};
            sp.size = RandSpark(0.026f, 0.038f);
            sp.style = SparkStyle::BloodDrop;
            sp.gravity = 12.0f;
            game.sparks.push_back(sp);
        }
        return;
    }

    if (enemyType == EnemyType::Boss)
    {
        // Warden of the Tide: abyssal sea-mist wisps + cursed iron shards + crimson-gold embers
        int mistCount = heavy ? 12 : 8;
        for (int i = 0; i < mistCount; ++i)
        {
            CombatSpark sp{};
            sp.position = origin;
            sp.velocity = Vector3Scale(randConeDir(0.2f, 1.0f), RandSpark(1.2f, 3.6f));
            sp.maxLife = RandSpark(0.48f, 0.88f);
            sp.life = sp.maxLife;
            sp.color = (i % 2 == 0) ? Color{42, 130, 155, 230} : Color{32, 24, 58, 235};
            sp.size = RandSpark(0.06f, 0.11f);
            sp.style = SparkStyle::SpectralWisp;
            sp.gravity = -1.4f;
            game.sparks.push_back(sp);
        }
        int emberCount = heavy ? 12 : 8;
        for (int i = 0; i < emberCount; ++i)
        {
            CombatSpark sp{};
            sp.position = origin;
            sp.velocity = Vector3Scale(randConeDir(0.2f, 1.0f), RandSpark(2.2f, 5.8f));
            sp.maxLife = RandSpark(0.35f, 0.70f);
            sp.life = sp.maxLife;
            sp.color = (i % 3 == 0) ? GOLD : Color{225, 36, 76, 255};
            sp.size = RandSpark(0.030f, 0.045f);
            sp.style = (i % 2 == 0) ? SparkStyle::BloodDrop : SparkStyle::ArmorShard;
            sp.angle = RandSpark(0.0f, 360.0f);
            sp.spinSpeed = RandSpark(-600.0f, 600.0f);
            sp.gravity = 11.5f;
            game.sparks.push_back(sp);
        }
        return;
    }

    // Default (Goblin & fleshy creatures): visceral crimson blood spray that splatters onto the floor!
    int bloodCount = heavy ? 22 : 14;
    for (int i = 0; i < bloodCount; ++i)
    {
        CombatSpark sp{};
        sp.position = origin;
        sp.velocity = Vector3Scale(randConeDir(0.18f, 1.05f), RandSpark(heavy ? 1.8f : 1.3f, heavy ? 5.2f : 4.0f));
        sp.maxLife = RandSpark(0.85f, 1.65f);
        sp.life = sp.maxLife;
        if (i % 4 == 0)
            sp.color = Color{118, 12, 16, 255};
        else if (i % 5 == 0)
            sp.color = Color{155, 22, 20, 255};
        else
            sp.color = Color{210, 20, 28, 255};
        sp.size = heavy ? RandSpark(0.030f, 0.046f) : RandSpark(0.024f, 0.038f);
        sp.style = SparkStyle::BloodDrop;
        sp.gravity = 12.2f;
        game.sparks.push_back(sp);
    }
}

void SpawnSlashArc(Game &game, Vector3 hitPoint, const Camera3D &cam,
                   WeaponType weaponType, SwordAttackType attackType, bool wasRiposte)
{
    Vector3 camFwd = Vector3Normalize(Vector3Subtract(cam.target, cam.position));
    Vector3 camRight = Vector3Normalize(Vector3CrossProduct(camFwd, {0.0f, 1.0f, 0.0f}));
    Vector3 camUp = Vector3CrossProduct(camRight, camFwd);

    SlashArc arc{};
    // Nudge slightly toward the camera so the arc gleams cleanly over the enemy sprite
    arc.center = Vector3Subtract(hitPoint, Vector3Scale(camFwd, 0.12f));
    arc.maxLife = wasRiposte ? 0.28f : 0.22f;
    arc.life = arc.maxLife;

    if (attackType == SwordAttackType::Thrust || wasRiposte)
    {
        arc.isThrust = true;
        arc.axisA = camRight;
        arc.axisB = camUp;
        arc.radius = wasRiposte ? 0.56f : 0.42f;
        arc.thickness = wasRiposte ? 0.09f : 0.065f;
        arc.coreColor = WHITE;
        arc.glowColor = wasRiposte ? GOLD : Color{255, 220, 130, 255};
    }
    else
    {
        (void)weaponType;
        bool isCleave = (attackType == SwordAttackType::CinderCleave);
        arc.isThrust = false;
        float dirSign = (attackType == SwordAttackType::LeftSlash) ? 1.0f : -1.0f;
        arc.axisA = Vector3Normalize(Vector3Add(Vector3Scale(camRight, dirSign * 0.86f),
                                                Vector3Scale(camUp, isCleave ? -0.18f : -0.50f)));
        arc.axisB = Vector3Normalize(Vector3Add(Vector3Scale(camFwd, -0.55f),
                                                Vector3Scale(camUp, 0.35f)));
        arc.radius = isCleave ? 0.96f : 0.64f;
        arc.thickness = isCleave ? 0.125f : 0.075f;
        arc.coreColor = isCleave ? Color{255, 248, 195, 255} : WHITE;
        arc.glowColor = isCleave ? Color{255, 118, 32, 255} : Color{235, 240, 255, 255};
    }

    game.slashArcs.push_back(arc);
}

void UpdateSlashArcs(std::vector<SlashArc> &arcs, float dt)
{
    for (auto &a : arcs)
        a.life -= dt;

    size_t write = 0;
    for (size_t i = 0; i < arcs.size(); ++i)
    {
        if (arcs[i].life > 0.0f)
            arcs[write++] = arcs[i];
    }
    arcs.resize(write);
}

void UpdateNovaWaves(std::vector<NovaWave> &waves, float dt)
{
    for (auto &w : waves)
        w.life -= dt;
    size_t write = 0;
    for (size_t i = 0; i < waves.size(); ++i)
        if (waves[i].life > 0.0f)
            waves[write++] = waves[i];
    waves.resize(write);
}

void DrawNovaWaves3D(const std::vector<NovaWave> &waves)
{
    if (waves.empty())
        return;
    rlDisableDepthMask();
    for (const auto &w : waves)
    {
        float u = 1.0f - Clamp(w.life / fmaxf(w.maxLife, 0.01f), 0.0f, 1.0f);
        float alpha = (1.0f - u) * (1.0f - u * 0.35f);
        float r = Lerp(0.45f, w.maxRadius, 1.0f - (1.0f - u) * (1.0f - u));
        DrawCylinder({w.origin.x, w.origin.y + 0.12f, w.origin.z}, r, r * 1.06f, 0.10f, 28,
                     Fade(w.color, alpha * 0.45f));
        DrawCylinderWires({w.origin.x, w.origin.y + 0.22f, w.origin.z}, r, r, 0.22f, 28,
                          Fade(GOLD, alpha * 0.92f));
        DrawSphere({w.origin.x, w.origin.y + 0.5f, w.origin.z}, r * 0.38f, Fade(w.color, alpha * 0.24f));
    }
    rlEnableDepthMask();
}

void DrawSlashArcs3D(const std::vector<SlashArc> &arcs)
{
    if (arcs.empty())
        return;

    rlDisableDepthMask();
    rlDisableBackfaceCulling();

    for (const auto &arc : arcs)
    {
        float alpha = Clamp(arc.life / arc.maxLife, 0.0f, 1.0f);
        float expand = 1.0f + (1.0f - alpha) * 0.22f;

        if (arc.isThrust)
        {
            // Sharp 4-point piercing impact flash
            float r = arc.radius * expand;
            float w = arc.thickness * alpha;
            Vector3 dirs[2] = {arc.axisA, arc.axisB};
            Vector3 perps[2] = {arc.axisB, arc.axisA};
            for (int k = 0; k < 2; ++k)
            {
                Vector3 tip1 = Vector3Add(arc.center, Vector3Scale(dirs[k], r));
                Vector3 tip2 = Vector3Subtract(arc.center, Vector3Scale(dirs[k], r));
                Vector3 side1 = Vector3Add(arc.center, Vector3Scale(perps[k], w));
                Vector3 side2 = Vector3Subtract(arc.center, Vector3Scale(perps[k], w));
                Color gCol = Fade(arc.glowColor, alpha * 0.85f);
                DrawTriangle3D(tip1, side1, side2, gCol);
                DrawTriangle3D(tip2, side2, side1, gCol);

                Vector3 cSide1 = Vector3Add(arc.center, Vector3Scale(perps[k], w * 0.42f));
                Vector3 cSide2 = Vector3Subtract(arc.center, Vector3Scale(perps[k], w * 0.42f));
                Color cCol = Fade(arc.coreColor, alpha);
                DrawTriangle3D(tip1, cSide1, cSide2, cCol);
                DrawTriangle3D(tip2, cSide2, cSide1, cCol);
            }
            continue;
        }

        // Tapered curved melee slash ribbon (outer colored glow + inner white-hot blade line)
        constexpr int SEGMENTS = 8;
        Vector3 normal = Vector3Normalize(Vector3CrossProduct(arc.axisA, arc.axisB));
        if (Vector3LengthSqr(normal) < 0.0001f)
            normal = {0.0f, 1.0f, 0.0f};

        for (int i = 0; i < SEGMENTS; ++i)
        {
            float u0 = static_cast<float>(i) / static_cast<float>(SEGMENTS);
            float u1 = static_cast<float>(i + 1) / static_cast<float>(SEGMENTS);
            float a0 = Lerp(-1.15f, 1.15f, u0);
            float a1 = Lerp(-1.15f, 1.15f, u1);

            Vector3 p0 = Vector3Add(arc.center,
                                    Vector3Add(Vector3Scale(arc.axisA, sinf(a0) * arc.radius * expand),
                                               Vector3Scale(arc.axisB, (cosf(a0) - 0.55f) * arc.radius * 0.55f)));
            Vector3 p1 = Vector3Add(arc.center,
                                    Vector3Add(Vector3Scale(arc.axisA, sinf(a1) * arc.radius * expand),
                                               Vector3Scale(arc.axisB, (cosf(a1) - 0.55f) * arc.radius * 0.55f)));

            float w0 = arc.thickness * sinf(u0 * PI) * alpha;
            float w1 = arc.thickness * sinf(u1 * PI) * alpha;

            Vector3 o0a = Vector3Add(p0, Vector3Scale(normal, w0));
            Vector3 o0b = Vector3Subtract(p0, Vector3Scale(normal, w0));
            Vector3 o1a = Vector3Add(p1, Vector3Scale(normal, w1));
            Vector3 o1b = Vector3Subtract(p1, Vector3Scale(normal, w1));

            Color gCol = Fade(arc.glowColor, alpha * 0.80f);
            DrawTriangle3D(o0a, o1a, o0b, gCol);
            DrawTriangle3D(o1a, o1b, o0b, gCol);

            Vector3 c0a = Vector3Add(p0, Vector3Scale(normal, w0 * 0.40f));
            Vector3 c0b = Vector3Subtract(p0, Vector3Scale(normal, w0 * 0.40f));
            Vector3 c1a = Vector3Add(p1, Vector3Scale(normal, w1 * 0.40f));
            Vector3 c1b = Vector3Subtract(p1, Vector3Scale(normal, w1 * 0.40f));

            Color cCol = Fade(arc.coreColor, alpha);
            DrawTriangle3D(c0a, c1a, c0b, cCol);
            DrawTriangle3D(c1a, c1b, c0b, cCol);
        }
    }

    rlEnableBackfaceCulling();
    rlEnableDepthMask();
}

void UpdateSparks(std::vector<CombatSpark> &sparks, const World &world, float dt)
{
    for (auto &sp : sparks)
    {
        sp.life -= dt;
        if (sp.landed && sp.style == SparkStyle::BloodDrop)
            continue; // Blood splat stays flat on the ground surface until it fades out

        sp.velocity.y -= sp.gravity * dt;
        sp.position = Vector3Add(sp.position, Vector3Scale(sp.velocity, dt));
        sp.angle += sp.spinSpeed * dt;

        if (sp.style == SparkStyle::SpectralWisp)
        {
            // Gentle curling drift as shadow smoke rises
            sp.velocity.x *= (1.0f - Clamp(dt * 2.2f, 0.0f, 0.5f));
            sp.velocity.z *= (1.0f - Clamp(dt * 2.2f, 0.0f, 0.5f));
            continue;
        }

        float groundY = GetWorldSupportHeight(world, sp.position.x, sp.position.z, sp.position.y, 0.05f) + 0.015f;
        if (sp.position.y < groundY)
        {
            sp.position.y = groundY;
            if (sp.style == SparkStyle::BloodDrop)
            {
                sp.landed = true;
                sp.velocity = {0.0f, 0.0f, 0.0f};
            }
            else if (sp.style == SparkStyle::BoneShard || sp.style == SparkStyle::ArmorShard)
            {
                // Bones & armor chips clatter and bounce realistically across the floor!
                sp.velocity.y = fabsf(sp.velocity.y) * 0.40f;
                sp.velocity.x *= 0.62f;
                sp.velocity.z *= 0.62f;
                sp.spinSpeed *= 0.55f;
                if (fabsf(sp.velocity.y) < 0.35f)
                {
                    sp.velocity.y = 0.0f;
                    sp.spinSpeed = 0.0f;
                    sp.landed = true;
                }
            }
            else
            {
                sp.velocity.y = fabsf(sp.velocity.y) * 0.25f;
                sp.velocity.x *= 0.6f;
                sp.velocity.z *= 0.6f;
            }
        }
    }

    size_t write = 0;
    for (size_t i = 0; i < sparks.size(); ++i)
    {
        if (sparks[i].life > 0.0f)
            sparks[write++] = sparks[i];
    }
    sparks.resize(write);
}

void DrawSparks3D(const std::vector<CombatSpark> &sparks)
{
    for (const auto &sp : sparks)
    {
        float lifeRatio = Clamp(sp.life / fmaxf(sp.maxLife, 0.01f), 0.0f, 1.0f);
        float alpha = (lifeRatio < 0.35f) ? (lifeRatio / 0.35f) : 1.0f;
        Color col = Fade(sp.color, alpha);

        switch (sp.style)
        {
        case SparkStyle::BloodDrop:
            if (sp.landed)
            {
                // Flat crimson blood splatter puddle flush on the stone/hill surface
                float r = sp.size * 2.6f;
                DrawCylinder({sp.position.x, sp.position.y - 0.008f, sp.position.z}, r, r * 1.15f, 0.003f, 8, Fade(sp.color, alpha * 0.82f));
            }
            else
            {
                // Streaking wet droplet in mid-air
                Vector3 tail = Vector3Subtract(sp.position, Vector3Scale(sp.velocity, 0.032f));
                DrawLine3D(sp.position, tail, col);
                DrawSphere(sp.position, sp.size * 0.72f, col);
            }
            break;

        case SparkStyle::BoneShard:
        {
            // Miniature 3D tumbling bone (shaft + twin ivory knuckle ends)
            float len = sp.size * 4.4f;
            float thick = sp.size * 0.72f;
            rlPushMatrix();
            rlTranslatef(sp.position.x, sp.position.y, sp.position.z);
            rlRotatef(sp.angle, 0.65f, 1.0f, 0.35f);
            DrawCube({0.0f, 0.0f, 0.0f}, len, thick, thick, col);
            DrawCube({-len * 0.48f, 0.0f, 0.0f}, thick * 1.45f, thick * 1.55f, thick * 1.35f, col);
            DrawCube({len * 0.48f, 0.0f, 0.0f}, thick * 1.45f, thick * 1.55f, thick * 1.35f, col);
            rlPopMatrix();
            break;
        }

        case SparkStyle::ArmorShard:
        {
            // Angular spinning iron armor flake
            rlPushMatrix();
            rlTranslatef(sp.position.x, sp.position.y, sp.position.z);
            rlRotatef(sp.angle, 1.0f, 0.5f, 0.4f);
            DrawCube({0.0f, 0.0f, 0.0f}, sp.size * 2.2f, sp.size * 0.45f, sp.size * 1.5f, col);
            rlPopMatrix();
            break;
        }

        case SparkStyle::SpectralWisp:
        {
            // Expanding, fading shadow/mist wisp orb
            float grow = 1.0f + (1.0f - lifeRatio) * 0.9f;
            DrawSphere(sp.position, sp.size * grow, Fade(sp.color, alpha * 0.72f));
            break;
        }

        case SparkStyle::WoodShard:
        {
            rlPushMatrix();
            rlTranslatef(sp.position.x, sp.position.y, sp.position.z);
            rlRotatef(sp.angle, 0.8f, 1.0f, 0.4f);
            DrawCube({0.0f, 0.0f, 0.0f}, sp.size * 3.2f, sp.size * 0.45f, sp.size * 0.85f, col);
            rlPopMatrix();
            break;
        }

        case SparkStyle::Spark:
        default:
        {
            Vector3 tail = Vector3Subtract(sp.position, Vector3Scale(sp.velocity, 0.028f));
            DrawLine3D(sp.position, tail, col);
            DrawCube(sp.position, sp.size, sp.size, sp.size, col);
            break;
        }
        }
    }
}

constexpr std::array<ZoneConfig, 4> ZONES = {{
    {"assets/maps/marooned_d1.png",
     {"The Sunken Bastion", {18, 22, 36, 255}, {72, 76, 86, 255}, {132, 136, 148, 255}, {58, 62, 74, 255}, false, 0},
     -1, 1},
    {"assets/maps/marooned_d2.png",
     {"Drowned Aristocrat Vaults", {14, 28, 30, 255}, {64, 84, 80, 255}, {118, 138, 134, 255}, {48, 64, 66, 255}, false, 1},
     0, 2},
    {"assets/maps/marooned_d3.png",
     {"The Royal Ossuary", {20, 14, 28, 255}, {70, 62, 64, 255}, {128, 114, 118, 255}, {56, 48, 52, 255}, false, 2},
     1, 3},
    {"assets/maps/marooned_d4.png",
     {"Molten Flagship Foundry", {32, 14, 14, 255}, {82, 58, 52, 255}, {140, 110, 102, 255}, {72, 46, 42, 255}, false, 3},
     2, -1},
}};

void EnterZone(Game &game, int zoneIndex, bool viaReturnPortal)
{
    if (zoneIndex < 0 || zoneIndex >= static_cast<int>(ZONES.size()))
        return;

    bool showZoneLoading = (!game.zones[static_cast<size_t>(zoneIndex)].initialized &&
                            game.worldAssets.ready &&
                            game.state == GameState::Playing);
    if (showZoneLoading)
    {
        RenderLoadingScreenFrame(0.35f, ZONES[static_cast<size_t>(zoneIndex)].theme.name,
                                 "Breaching the Royal Fortress vaults...", zoneIndex);
    }

    EnsureZoneInitialized(game, zoneIndex);
    ZoneState &zone = game.zones[static_cast<size_t>(zoneIndex)];
    game.currentZone = zoneIndex;
    if (zoneIndex > game.highestZoneReached)
        game.highestZoneReached = zoneIndex;
    game.projectiles.clear();
    game.zoneBannerTimer = 3.8f;

    Vector3 targetPos = zone.spawnPos;
    if (viaReturnPortal)
    {
        // Returning from a deeper zone: arrive at this zone's forward portal
        for (const auto &portal : zone.world.portals)
        {
            if (!portal.isReturn)
            {
                targetPos = portal.position;
                break;
            }
        }
    }

    game.player.position = targetPos;
    game.player.velocity = {0.0f, 0.0f, 0.0f};
    game.currentRegionName = zone.world.isOpenWorld ? GetOpenWorldRegionName(targetPos) : zone.world.theme.name;
    game.fadeBlack = 1.0f;
    InitGameCamera(game.camera, GetPlayerEyePosition(game.player));
    game.camera.yaw = zone.world.spawnYawRad;
    Vector3 startFwd = {sinf(game.camera.yaw), 0.0f, -cosf(game.camera.yaw)};
    game.camera.playerCamera.target = Vector3Add(game.camera.playerCamera.position, startFwd);
    game.camera.mouseSensitivity = game.mouseSensitivity;
    RevealMinimapAround(zone.world, targetPos, 9.0f);

    if (showZoneLoading)
    {
        RenderLoadingScreenFrame(1.0f, ZONES[static_cast<size_t>(zoneIndex)].theme.name,
                                 "The Ember Burns...", zoneIndex);
    }
}

void RespawnInCurrentZone(Game &game)
{
    ZoneState &zone = GetActiveZone(game);

    game.player.position = zone.world.hasRestBrazier ? zone.world.lastRestBrazierPos : zone.spawnPos;
    game.currentRegionName = zone.world.isOpenWorld ? GetOpenWorldRegionName(game.player.position) : zone.world.theme.name;
    game.player.velocity = {0.0f, 0.0f, 0.0f};
    game.player.health = game.player.maxHealth;
    game.player.mana = game.player.maxMana;
    game.player.isGrounded = false;
    game.player.isSprinting = false;
    game.player.isBlocking = false;
    game.player.parryTimer = 0.0f;
    game.player.dodgeTimer = 0.0f;
    game.player.dodgeInvulnTimer = 0.0f;
    game.player.dodgeCooldown = 0.0f;
    game.player.bobTimer = 0.0f;
    game.player.bobOffset = 0.0f;
    game.player.damageFlashTimer = 0.0f;
    game.player.blockFlashTimer = 0.0f;
    game.player.parryFlashTimer = 0.0f;

    WeaponType keptWeapon = game.weapon.activeType;
    ResetWeapon(game.weapon);
    game.weapon.activeType = keptWeapon;

    InitGameCamera(game.camera, GetPlayerEyePosition(game.player));
    game.camera.yaw = zone.world.spawnYawRad;
    Vector3 respawnFwd = {sinf(game.camera.yaw), 0.0f, -cosf(game.camera.yaw)};
    game.camera.playerCamera.target = Vector3Add(game.camera.playerCamera.position, respawnFwd);
    game.camera.mouseSensitivity = game.mouseSensitivity;
    game.hitIndicatorTimer = 0.0f;
    game.hitStopTimer = 0.0f;
    game.riposteWindowTimer = 0.0f;
    game.footstepTimer = 0.0f;
    game.sparks.clear();
    game.slashArcs.clear();
    game.floatingNumbers.clear();
    game.novaWaves.clear();
    game.projectiles.clear();
    game.swordCharging = false;
    game.swordChargeHold = 0.0f;
    game.emberNovaCooldown = 0.0f;
    game.interactHint = InteractHint::None;
    game.fadeBlack = 1.0f;
    game.bossCutsceneTimer = 0.0f;
    game.letterboxAmount = 0.0f;

    // Dark-fantasy Souls loop: zone guardians return when you fall (doors, braziers, chests, Tide Anchors & defeated Boss stay!)
    RespawnZoneEnemies(zone.world, game.ngPlusLevel);
    if (game.bossDefeated)
    {
        zone.world.enemies.erase(
            std::remove_if(zone.world.enemies.begin(), zone.world.enemies.end(),
                           [](const Enemy &e) { return e.type == EnemyType::Boss; }),
            zone.world.enemies.end());
    }
    zone.cleared = zone.world.enemies.empty();
}

void OnTideAnchorDestroyed(Game &game, Vector3 anchorPos)
{
    World &world = GetActiveZone(game).world;
    game.player.inventory[ItemType::Gold] += 100;
    game.secretsFound += 1;
    if (!world.isOpenWorld && game.currentZone >= 0 && game.currentZone < 3)
        game.tideAnchorsBroken[static_cast<size_t>(game.currentZone)] = true;

    SpawnExplosionSparks(game, {anchorPos.x, anchorPos.y + 1.8f, anchorPos.z}, 36, 2.5f, 7.6f, Color{195, 110, 255, 255});
    SpawnExplosionSparks(game, {anchorPos.x, anchorPos.y + 1.8f, anchorPos.z}, 20, 1.8f, 5.8f, GOLD);
    SpawnFloatingNumber(game, {anchorPos.x, anchorPos.y + 2.4f, anchorPos.z}, "ANCHOR SHATTERED! +100g", Color{215, 145, 255, 255}, 1.45f, 1.6f);
    AddCameraKick(game.camera, 3.0f, 0.0f);
    game.screenAberration = 0.85f;
    PlaySfx(game.audio, SfxId::BossRoar, 0.85f, 0.06f);

    // Ambush! A Shadow Wraith & Cursed Guard erupt from the shattered Anchor!
    static constexpr float OFFSETS[2][2] = {{-2.2f, 1.6f}, {2.2f, -1.6f}};
    static constexpr EnemyType AMBUSH_TYPES[2] = {EnemyType::ShadowWraith, EnemyType::CursedGuard};
    for (int i = 0; i < 2; ++i)
    {
        float sx = anchorPos.x + OFFSETS[i][0];
        float sz = anchorPos.z + OFFSETS[i][1];
        float sy = GetWorldGroundHeight(world, sx, sz);
        Enemy ambusher;
        InitEnemy(ambusher, {sx, sy, sz}, AMBUSH_TYPES[i]);
        if (game.ngPlusLevel > 0)
            ApplyEnemyNgPlusScaling(ambusher, game.ngPlusLevel);
        if (!CheckWorldCollision(GetEnemyAABB(ambusher), world.obstacles))
        {
            ambusher.state = EnemyState::Chase;
            ambusher.lastKnownPlayerPos = game.player.position;
            ambusher.hasLastKnownPos = true;
            world.enemies.push_back(ambusher);
        }
    }

    if (!world.isOpenWorld && game.currentZone == 3 && !game.bossDefeated)
    {
        game.bossDefeated = true;
        PlaySfx(game.audio, SfxId::SecretReveal, 0.95f);
        PlaySfx(game.audio, SfxId::ChestOpen, 0.95f);
        ShowToast(game, "GRAND NIGHTTIDE ANCHOR SHATTERED! The Armada's curse is broken!", 4.5f);
        SaveGameState(game);
        game.state = GameState::Victory;
        return;
    }

    int rem = CountRemainingGlobalTideAnchors(game);
    if (rem <= 0)
    {
        PlaySfx(game.audio, SfxId::SecretReveal, 0.95f);
        ShowToast(game, "ALL 3 TIDE ANCHORS SHATTERED! Enter the Molten Foundry to break the Grand Anchor!", 4.4f);
        ShowDialogue(game, "The black tide recedes — ascend into the Molten Foundry and shatter the Grand Nighttide Anchor!", 5.0f);
    }
    else
    {
        ShowToast(game, TextFormat("TIDE ANCHOR SHATTERED! +100 Gold (%d remaining in Acts I-III)", rem), 3.4f);
    }
    SaveGameState(game);
}

void OnMiniBossDefeated(Game &game, int miniBossId, Vector3 killPos)
{
    RelicId reward = RelicId::CrimsonFang;
    const char *title = "MINI-BOSS VANQUISHED!";
    if (miniBossId == 1)
    {
        reward = RelicId::CrimsonFang;
        title = "CAPTAIN BLACKWAKE VANQUISHED!";
    }
    else if (miniBossId == 2)
    {
        reward = RelicId::CinderSigil;
        title = "INQUISITOR SALAZAR VANQUISHED!";
    }
    else if (miniBossId == 3)
    {
        reward = RelicId::WardensCrest;
        title = "MADAME BELLAMY VANQUISHED!";
    }

    int unlockedIdx = -1;
    if (UnlockRelic(game.player, reward))
        unlockedIdx = static_cast<int>(reward);
    else
        unlockedIdx = GrantNextUnownedRelic(game.player);

    game.novaWaves.push_back({killPos, 0.52f, 0.52f, 5.5f, GOLD});
    SpawnExplosionSparks(game, {killPos.x, killPos.y + 1.2f, killPos.z}, 36, 2.4f, 7.6f, GOLD);
    PlaySfx(game.audio, SfxId::SecretReveal, 0.95f);

    if (unlockedIdx >= 0)
    {
        SpawnFloatingNumber(game, {killPos.x, killPos.y + 2.2f, killPos.z},
                            TextFormat("RELIC: %s!", GetRelicName(unlockedIdx)), GOLD, 1.5f, 1.8f);
        ShowToast(game, TextFormat("%s Claimed Relic: %s [Tab]!", title, GetRelicName(unlockedIdx)), 4.6f);
    }
    else
    {
        game.player.inventory[ItemType::Gold] += 150;
        ShowToast(game, TextFormat("%s +150 Gold Bounty!", title), 3.6f);
    }
    SaveGameState(game);
}

void OnEnemyKilled(Game &game, Vector3 killPos, bool wasElite, bool wasMiniBoss = false, int miniBossId = 0)
{
    game.totalKills += 1;
    PlaySfx3D(game.audio, SfxId::EnemyKill, killPos, game.camera.playerCamera, 0.92f);
    SpawnExplosionSparks(game, {killPos.x, killPos.y + 1.0f, killPos.z},
                         wasElite ? 28 : 14, 2.0f, wasElite ? 6.8f : 4.8f,
                         wasElite ? GOLD : ORANGE);

    // Ember Siphon on Kill: aggressive execution restores HP & Mana and adds visceral combat punch!
    float healAmt = wasMiniBoss ? 40.0f : (wasElite ? 24.0f : 10.0f);
    HealPlayer(game.player, healAmt);
    RestoreMana(game.player, wasElite ? 30.0f : 15.0f);
    game.screenAberration = fmaxf(game.screenAberration, wasElite ? 0.55f : 0.22f);
    game.hitStopTimer = fmaxf(game.hitStopTimer, wasElite ? 0.095f : 0.042f);
    AddCameraKick(game.camera, wasElite ? 2.1f : 0.85f, RandSpark(-0.6f, 0.6f));

    // Gold-Drinker Coin Relic: +35% bonus Gold + brief Haste surge on kill!
    if (IsRelicEquipped(game.player, RelicId::GoldDrinker))
    {
        int coinBonus = wasMiniBoss ? 65 : (wasElite ? 28 : 12);
        game.player.inventory[ItemType::Gold] += coinBonus;
        game.player.hasteTimer = 2.6f;
        SpawnFloatingNumber(game, {killPos.x, killPos.y + 1.95f, killPos.z},
                            TextFormat("+%dg HASTE!", coinBonus), GOLD, 1.12f, 1.05f);
    }

    // Nighttide Risk/Reward: +50% Gold bounty for slaying foes under the Nighttide moon!
    if (game.lighting.isNight)
    {
        int bonusGold = wasElite ? 45 : 14;
        game.player.inventory[ItemType::Gold] += bonusGold;
        SpawnFloatingNumber(game, {killPos.x, killPos.y + 1.65f, killPos.z},
                            TextFormat("+%dg NIGHTTIDE", bonusGold), Color{195, 155, 255, 255}, 1.12f, 1.15f);
    }

    if (wasMiniBoss)
    {
        OnMiniBossDefeated(game, miniBossId, killPos);
    }
    else if (wasElite)
    {
        ShowToast(game, "ELITE CHAMPION EXECUTED! Ember Siphoned (+24 HP)!", 2.8f);
    }
}

void DetonateOilBarrel(Game &game, Vector3 origin, int depth = 0)
{
    if (depth > 4)
        return;

    World &world = GetActiveZone(game).world;
    constexpr float BLAST_RADIUS = 4.8f;

    game.novaWaves.push_back({origin, 0.44f, 0.44f, BLAST_RADIUS, Color{255, 86, 28, 255}});
    SpawnExplosionSparks(game, {origin.x, origin.y + 0.7f, origin.z}, 34, 2.6f, 8.2f, ORANGE);
    SpawnWoodSplinters(game, {origin.x, origin.y + 0.6f, origin.z});
    SpawnFloatingNumber(game, {origin.x, origin.y + 1.5f, origin.z}, "BOOM!", ORANGE, 1.5f, 1.15f);
    AddCameraKick(game.camera, 2.6f, RandSpark(-1.4f, 1.4f));
    game.screenAberration = fmaxf(game.screenAberration, 0.72f);
    PlaySfx3D(game.audio, SfxId::Explosion, origin, game.camera.playerCamera, 0.98f);

    // Blast all nearby enemies (deals 95 DMG + Burn + massive knockback!)
    for (auto &enemy : world.enemies)
    {
        if (enemy.state == EnemyState::Dead)
            continue;
        float dist = Vector3Distance(enemy.position, origin);
        if (dist <= BLAST_RADIUS)
        {
            float atten = 1.0f - Clamp(dist / BLAST_RADIUS, 0.0f, 1.0f) * 0.45f;
            float dmg = 95.0f * atten;
            bool wasElite = enemy.isElite;
            bool wasMini = enemy.isMiniBoss;
            int mbId = enemy.miniBossId;
            EnemyType eType = enemy.type;
            float actual = 0.0f;
            if (DamageEnemy(enemy, dmg, -1, origin, 13.5f, true, true, &actual, true))
            {
                ApplyBurnToEnemy(enemy, 4.0f);
                SpawnHitBurst(game, {enemy.position.x, enemy.position.y + 1.0f, enemy.position.z},
                              {0.0f, 1.0f, 0.0f}, eType, true);
                SpawnFloatingNumber(game, {enemy.position.x, enemy.position.y + 1.6f, enemy.position.z},
                                    TextFormat("%.0f BLAST!", actual), ORANGE, 1.32f, 1.1f);
                if (enemy.state == EnemyState::Dead)
                {
                    DropEnemyLoot(world.pickups, enemy, game.ngPlusLevel);
                    OnEnemyKilled(game, enemy.position, wasElite, wasMini, mbId);
                }
            }
        }
    }

    // Risk-reward: hurts player if standing right next to the barrel when it blows!
    float pDist = Vector3Distance(game.player.position, origin);
    if (pDist <= 3.1f)
    {
        if (DamagePlayer(game.player, 22.0f * (1.0f - pDist / 3.8f), origin) == DamageResult::Hit)
            PlaySfx(game.audio, SfxId::PlayerHurt, 0.80f);
    }

    // Chain-detonate adjacent Explosive Oil Barrels!
    std::vector<Vector3> chainPositions;
    for (auto &bp : world.breakables)
    {
        if (bp.isBroken)
            continue;
        if (Vector3Distance(bp.position, origin) <= BLAST_RADIUS)
        {
            bp.isBroken = true;
            if (bp.isExplosive)
                chainPositions.push_back(bp.position);
            else
                SpawnWoodSplinters(game, {bp.position.x, bp.position.y + 0.45f, bp.position.z});
        }
    }
    for (const auto &cp : chainPositions)
        DetonateOilBarrel(game, cp, depth + 1);
}

bool TryRecoverDroppedGold(Game &game, float maxDist)
{
    if (!game.droppedGold.active || game.droppedGold.zoneIndex != game.currentZone)
        return false;

    float dx = game.droppedGold.position.x - game.player.position.x;
    float dz = game.droppedGold.position.z - game.player.position.z;
    if (dx * dx + dz * dz > maxDist * maxDist)
        return false;

    int amt = game.droppedGold.amount;
    Vector3 pos = game.droppedGold.position;
    game.player.inventory[ItemType::Gold] += amt;
    game.droppedGold.active = false;
    game.droppedGold.amount = 0;

    SpawnExplosionSparks(game, {pos.x, 0.8f, pos.z}, 22, 1.8f, 5.4f, GOLD);
    SpawnFloatingNumber(game, {pos.x, 1.2f, pos.z}, TextFormat("+%d GOLD", amt), GOLD, 1.35f, 1.15f);
    PlaySfx(game.audio, SfxId::ChestOpen, 0.85f);
    ShowToast(game, TextFormat("LOST GOLD RECOVERED! (+%d Gold)", amt), 2.5f);
    return true;
}

void HandleWeaponAction(Game &game)
{
    World &world = GetActiveZone(game).world;
    const Camera3D &cam = game.camera.playerCamera;
    Vector3 rayDir = Vector3Normalize(Vector3Subtract(cam.target, cam.position));

    // Magic projectile launch (Sacred Ember Staff)
    if (!IsMeleeWeapon(game.weapon))
    {
        Vector3 camRight = Vector3Normalize(Vector3CrossProduct(rayDir, {0.0f, 1.0f, 0.0f}));
        Vector3 camUp = Vector3CrossProduct(camRight, rayDir);
        Vector3 spawnOrigin = Vector3Add(cam.position, Vector3Scale(rayDir, 0.55f));
        spawnOrigin = Vector3Add(spawnOrigin, Vector3Scale(camRight, 0.14f));
        spawnOrigin = Vector3Add(spawnOrigin, Vector3Scale(camUp, -0.06f));

        if (game.weapon.activeType == WeaponType::EmberStaff)
        {
            if (game.weapon.isCastingNova)
            {
                // Alt-Fire EMBER NOVA: explosive 5.2m fiery shockwave pushing back surrounding foes!
                Vector3 novaCenter = game.player.position;
                constexpr float NOVA_R = 5.2f;
                game.novaWaves.push_back({novaCenter, 0.42f, 0.42f, NOVA_R, ORANGE});
                SpawnExplosionSparks(game, {novaCenter.x, novaCenter.y + 1.0f, novaCenter.z}, 30, 2.4f, 7.6f, ORANGE);
                AddCameraKick(game.camera, 2.2f, 0.0f);
                game.screenAberration = fmaxf(game.screenAberration, 0.48f);
                PlaySfx(game.audio, SfxId::Explosion, 0.92f);

                float novaDmg = 44.0f * GetStaffDamageMultiplier(game.player);
                if (IsRelicEquipped(game.player, RelicId::CinderSigil))
                    novaDmg *= 1.25f;

                for (auto &enemy : world.enemies)
                {
                    if (enemy.state == EnemyState::Dead)
                        continue;
                    float dist = Vector3Distance(enemy.position, novaCenter);
                    if (dist <= NOVA_R && HasLineOfSight(cam.position, enemy.position, world.obstacles))
                    {
                        bool wasElite = enemy.isElite;
                        bool wasMini = enemy.isMiniBoss;
                        int mbId = enemy.miniBossId;
                        EnemyType eType = enemy.type;
                        float actual = 0.0f;
                        if (DamageEnemy(enemy, novaDmg, game.weapon.attackId, novaCenter, 14.5f, true, true, &actual, true))
                        {
                            Vector3 eMid = {enemy.position.x, enemy.position.y + enemy.height * 0.55f, enemy.position.z};
                            SpawnHitBurst(game, eMid, Vector3Subtract(eMid, novaCenter), eType, true);
                            SpawnFloatingNumber(game, eMid, TextFormat("%.0f NOVA!", actual), ORANGE, 1.25f, 1.0f);
                            if (enemy.state == EnemyState::Dead)
                            {
                                DropEnemyLoot(world.pickups, enemy, game.ngPlusLevel);
                                OnEnemyKilled(game, enemy.position, wasElite, wasMini, mbId);
                            }
                        }
                    }
                }

                // Detonate any Explosive Oil Barrels caught inside Ember Nova!
                std::vector<Vector3> barrelBlasts;
                for (auto &bp : world.breakables)
                {
                    if (bp.isBroken || !bp.isExplosive)
                        continue;
                    if (Vector3Distance(bp.position, novaCenter) <= NOVA_R)
                    {
                        bp.isBroken = true;
                        barrelBlasts.push_back(bp.position);
                    }
                }
                for (const auto &bpos : barrelBlasts)
                    DetonateOilBarrel(game, bpos, 0);
            }
            else
            {
                float dmg = GetWeaponDamage(game.weapon) * GetStaffDamageMultiplier(game.player);
                SpawnProjectile(game.projectiles, ProjectileKind::Fireball, spawnOrigin, rayDir,
                                dmg, GetWeaponKnockback(game.weapon), game.weapon.attackId);
                AddCameraKick(game.camera, 1.6f, 0.0f);
            }
        }
        return;
    }

    // Melee attack (Sword = single precise hit, Battleaxe = up to 2-target cleave)
    Ray attackRay = {cam.position, rayDir};
    const float meleeRange = GetWeaponRange(game.weapon);
    RayCollision wallHit = RaycastWorld(attackRay, meleeRange, world.obstacles);
    float maxHitDist = wallHit.hit ? wallHit.distance : meleeRange;

    struct EnemyCandidate
    {
        Enemy *enemy;
        float dist;
        Vector3 hitPoint;
    };
    std::vector<EnemyCandidate> hits;

    // 1. Direct raycast hits first
    for (auto &enemy : world.enemies)
    {
        if (enemy.state == EnemyState::Dead)
            continue;

        AABB box = GetEnemyAABB(enemy);
        RayCollision hit = GetRayCollisionBox(attackRay, {box.min, box.max});
        if (hit.hit && hit.distance >= 0.0f && hit.distance <= maxHitDist)
            hits.push_back({&enemy, hit.distance, hit.point});
    }

    // 2. For Battleaxe cleave, also allow a close front-cone secondary target
    int maxTargets = GetWeaponMaxTargets(game.weapon);
    if (maxTargets > 1 && static_cast<int>(hits.size()) < maxTargets)
    {
        for (auto &enemy : world.enemies)
        {
            if (enemy.state == EnemyState::Dead)
                continue;
            bool already = false;
            for (const auto &c : hits)
                if (c.enemy == &enemy)
                    already = true;
            if (already)
                continue;

            Vector3 center = {enemy.position.x, enemy.position.y + enemy.height * 0.5f, enemy.position.z};
            Vector3 toEnemy = Vector3Subtract(center, cam.position);
            float dist = Vector3Length(toEnemy);
            if (dist <= meleeRange && dist > 0.01f)
            {
                Vector3 dir = Vector3Scale(toEnemy, 1.0f / dist);
                float minDot = (game.weapon.currentAttack == SwordAttackType::CinderCleave) ? 0.52f : 0.76f;
                if (Vector3DotProduct(dir, rayDir) >= minDot &&
                    HasLineOfSight(cam.position, enemy.position, world.obstacles))
                {
                    hits.push_back({&enemy, dist, center});
                }
            }
        }
    }

    std::sort(hits.begin(), hits.end(),
              [](const EnemyCandidate &a, const EnemyCandidate &b)
              { return a.dist < b.dist; });

    int applied = 0;
    float baseDamage = GetWeaponDamage(game.weapon) * GetMeleeDamageMultiplier(game.player);
    float knockbackForce = GetWeaponKnockback(game.weapon);

    for (const auto &c : hits)
    {
        if (applied >= maxTargets)
            break;

        float damage = baseDamage;
        bool inFire = IsPointInBrazierLight(world, c.enemy->position);
        if (game.lighting.isNight && inFire)
            damage *= 1.25f;

        bool wasStaggered = (c.enemy->staggerTimer > 0.0f);
        bool wasElite = c.enemy->isElite;
        bool wasMiniBoss = c.enemy->isMiniBoss;
        int mbId = c.enemy->miniBossId;
        EnemyType hitType = c.enemy->type;
        bool isCleave = (game.weapon.currentAttack == SwordAttackType::CinderCleave);
        bool heavyOrBreak = wasStaggered || isCleave ||
                            (game.weapon.currentAttack == SwordAttackType::Thrust);

        if (isCleave && IsRelicEquipped(game.player, RelicId::CinderSigil))
            damage *= 1.25f;
        if (wasStaggered && IsRelicEquipped(game.player, RelicId::CrimsonFang))
            damage *= 1.45f;

        float actualDmg = 0.0f;
        bool wasGuarded = false;
        bool wasGuardBroken = false;
        if (DamageEnemy(*c.enemy, damage, game.weapon.attackId, game.player.position, knockbackForce,
                        inFire, isCleave, &actualDmg, heavyOrBreak, &wasGuarded, &wasGuardBroken))
        {
            if (wasGuarded)
            {
                SpawnExplosionSparks(game, c.hitPoint, 10, 1.8f, 4.6f, SKYBLUE);
                SpawnFloatingNumber(game, c.hitPoint, TextFormat("%.0f GUARDED", actualDmg), SKYBLUE, 1.05f);
            }
            else if (wasGuardBroken)
            {
                SpawnHitBurst(game, c.hitPoint, rayDir, hitType, true);
                SpawnExplosionSparks(game, c.hitPoint, 16, 2.2f, 5.8f, GOLD);
                SpawnFloatingNumber(game, c.hitPoint, TextFormat("%.0f GUARD BREAK!", actualDmg), GOLD, 1.38f, 1.1f);
            }
            else
            {
                SpawnHitBurst(game, c.hitPoint, rayDir, hitType, heavyOrBreak);
                if (wasStaggered)
                    SpawnFloatingNumber(game, c.hitPoint, TextFormat("%.0f RIPOSTE!", actualDmg), GOLD, 1.38f, 1.05f);
                else if (hitType == EnemyType::ShadowWraith && inFire)
                    SpawnFloatingNumber(game, c.hitPoint, TextFormat("%.0f WEAK!", actualDmg), ORANGE, 1.12f);
                else
                    SpawnFloatingNumber(game, c.hitPoint, TextFormat("%.0f", actualDmg), WHITE, 0.98f);
            }

            if (applied == 0)
            {
                game.lastHitPoint = c.hitPoint;
                game.hitIndicatorTimer = 0.25f;
                game.hitStopTimer = (wasStaggered || wasGuardBroken) ? 0.075f : (heavyOrBreak ? 0.055f : 0.032f);
                if (wasStaggered || wasGuardBroken)
                    AddCameraKick(game.camera, 1.3f, RandSpark(-0.7f, 0.7f));
                SpawnSlashArc(game, c.hitPoint, cam, game.weapon.activeType,
                              game.weapon.currentAttack, wasStaggered || wasGuardBroken);
                SfxId hitSfx = wasGuarded
                                   ? SfxId::ShieldClang
                                   : ((wasStaggered || wasGuardBroken)
                                          ? SfxId::CritHit
                                          : ((hitType == EnemyType::Skeleton) ? SfxId::BoneHit : SfxId::HitFlesh));
                PlaySfx3D(game.audio, hitSfx, c.hitPoint, cam, 0.90f);
            }

            // Stain Ashen Longsword blade with blood on fleshy hits & kills!
            if (game.weapon.activeType == WeaponType::Sword && !wasGuarded &&
                (hitType == EnemyType::Goblin || hitType == EnemyType::CursedGuard || hitType == EnemyType::Boss))
            {
                AddWeaponBlood(game.weapon, (c.enemy->state == EnemyState::Dead) ? 0.34f : 0.16f);
            }

            if (c.enemy->state == EnemyState::Dead)
            {
                DropEnemyLoot(world.pickups, *c.enemy, game.ngPlusLevel);
                OnEnemyKilled(game, c.enemy->position, wasElite, wasMiniBoss, mbId);
            }
            applied++;
        }
    }

    // Strike Cursed Tide Anchors in Open World (melee or Fireball breaks them!)
    if (applied == 0)
    {
        Vector3 anchorHitPos{};
        int anchorRes = DamageTideAnchorRay(world, attackRay, meleeRange, baseDamage, anchorHitPos);
        if (anchorRes == 2)
        {
            OnTideAnchorDestroyed(game, anchorHitPos);
            return;
        }
        else if (anchorRes == 1)
        {
            SpawnExplosionSparks(game, anchorHitPos, 16, 1.8f, 5.2f, Color{195, 115, 255, 255});
            SpawnFloatingNumber(game, anchorHitPos, TextFormat("%.0f", baseDamage), Color{210, 145, 255, 255}, 1.15f);
            AddCameraKick(game.camera, 1.0f, RandSpark(-0.5f, 0.5f));
            PlaySfx3D(game.audio, SfxId::HitWall, anchorHitPos, cam, 0.88f);
            return;
        }
    }

    // Smash breakable wooden crates & barrels (or detonate Explosive Oil Barrels!)
    if (applied == 0)
    {
        Vector3 cratePos{};
        bool wasExplosive = false;
        if (DamageBreakableRay(world, attackRay, meleeRange, cratePos, game.ngPlusLevel, &wasExplosive))
        {
            if (wasExplosive)
            {
                DetonateOilBarrel(game, {cratePos.x, cratePos.y - 0.45f, cratePos.z}, 0);
            }
            else
            {
                SpawnWoodSplinters(game, cratePos);
                AddCameraKick(game.camera, 0.9f, RandSpark(-0.5f, 0.5f));
                PlaySfx3D(game.audio, SfxId::CrateBreak, cratePos, cam, 0.90f);
            }
            return;
        }
    }

    if (applied == 0 && wallHit.hit)
    {
        Vector3 secretHitPos{};
        int secretRes = DamageSecretWallRay(world, attackRay, meleeRange, 1, secretHitPos);
        if (secretRes == 2)
        {
            game.secretsFound += 1;
            SpawnExplosionSparks(game, secretHitPos, 28, 2.2f, 6.4f, GOLD);
            SpawnFloatingNumber(game, secretHitPos, "SECRET!", GOLD, 1.35f, 1.2f);
            PlaySfx3D(game.audio, SfxId::SecretReveal, secretHitPos, cam, 0.95f);
            AddCameraKick(game.camera, 1.8f, 0.0f);
            ShowToast(game, "SECRET WALL SHATTERED! Hidden Vault Revealed!", 2.8f);
        }
        else if (secretRes == 1)
        {
            SpawnExplosionSparks(game, secretHitPos, 14, 1.6f, 4.8f, GOLD);
            SpawnFloatingNumber(game, secretHitPos, "CRACK!", ORANGE, 1.12f);
            PlaySfx3D(game.audio, SfxId::HitWall, secretHitPos, cam, 0.85f);
        }
        else
        {
            game.lastHitPoint = wallHit.point;
            game.hitIndicatorTimer = 0.20f;
            if (!world.isModularDungeon && world.theme.styleId == 1)
            {
                // Striking forest tree trunks sprays bark splinters instead of metal-on-stone sparks!
                SpawnWoodSplinters(game, wallHit.point);
                PlaySfx3D(game.audio, SfxId::CrateBreak, wallHit.point, cam, 0.42f);
            }
            else
            {
                SpawnExplosionSparks(game, wallHit.point, 10, 1.5f, 4.4f, ORANGE);
                PlaySfx3D(game.audio, SfxId::HitWall, wallHit.point, cam, 0.65f);
            }
        }
    }
}

void UpdateInteractHint(Game &game)
{
    const World &world = GetActiveZone(game).world;

    if (game.droppedGold.active && game.droppedGold.zoneIndex == game.currentZone &&
        Vector3Distance(game.droppedGold.position, game.player.position) <= 2.4f)
    {
        game.interactHint = InteractHint::BloodstainRecover;
    }
    else if (IsNearStaffAltar(world, game.player.position))
    {
        game.interactHint = InteractHint::StaffAltarClaim;
    }
    else if (FindNearestClosedChest(world, game.player.position, 2.4f, game.lighting.isNight) != nullptr)
    {
        game.interactHint = InteractHint::ChestCanOpen;
    }
    else if (FindNearestLoreTablet(world, game.player.position) != nullptr)
    {
        game.interactHint = InteractHint::LoreTabletRead;
    }
    else if (const Door *door = FindNearestClosedDoor(world, game.player.position); door != nullptr)
    {
        if (!door->isLocked)
            game.interactHint = InteractHint::DoorCanOpenFree;
        else
            game.interactHint = (GetItemCount(game.player, ItemType::Key) > 0)
                                    ? InteractHint::DoorCanOpen
                                    : InteractHint::DoorNeedKey;
    }
    else if (FindNearestPortal(world, game.player.position) != nullptr)
    {
        game.interactHint = InteractHint::Portal;
    }
    else
    {
        game.interactHint = InteractHint::None;
    }
}

void UpdateCrafting(Game &game)
{
    if (IsKeyPressed(KEY_C) || IsMouseButtonPressed(MOUSE_BUTTON_RIGHT))
    {
        game.state = GameState::Playing;
        return;
    }

    static constexpr int RECIPE_KEYS[8] = {
        KEY_ONE, KEY_TWO, KEY_THREE, KEY_FOUR, KEY_FIVE, KEY_SIX, KEY_SEVEN, KEY_EIGHT};
    int count = GetCraftRecipeCount();
    for (int i = 0; i < count && i < 8; ++i)
    {
        if (IsKeyPressed(RECIPE_KEYS[i]))
        {
            if (TryCraftRecipe(game.player, i))
            {
                PlaySfx(game.audio, SfxId::Craft, 0.85f);
                ShowToast(game, TextFormat("Forged: %s", GetCraftRecipe(i).name), 1.8f);
            }
            else if (IsCraftRecipeMaxed(game.player, i))
            {
                ShowToast(game, "Already at MAX upgrade level!", 1.5f);
            }
            else
            {
                ShowToast(game, TextFormat("Need %d Gold!", GetCraftRecipeGoldCost(game.player, i)), 1.5f);
            }
        }
    }
}

void UpdateReadingLore(Game &game)
{
    if (IsKeyPressed(KEY_E) || IsKeyPressed(KEY_SPACE) || IsKeyPressed(KEY_ENTER) ||
        IsKeyPressed(KEY_ESCAPE) || IsMouseButtonPressed(MOUSE_BUTTON_RIGHT) || IsMouseButtonPressed(MOUSE_BUTTON_LEFT))
    {
        game.activeLoreId = -1;
        game.state = GameState::Playing;
    }
}

void UpdateNpcDialogue(Game &game)
{
    if (IsKeyPressed(KEY_E) || IsKeyPressed(KEY_SPACE) || IsKeyPressed(KEY_ENTER) ||
        IsKeyPressed(KEY_ESCAPE) || IsMouseButtonPressed(MOUSE_BUTTON_RIGHT) || IsMouseButtonPressed(MOUSE_BUTTON_LEFT))
    {
        game.state = GameState::Playing;
    }
}

void UpdateCodex(Game &game)
{
    if (IsKeyPressed(KEY_TAB) || IsKeyPressed(KEY_ESCAPE) || IsMouseButtonPressed(MOUSE_BUTTON_RIGHT))
    {
        game.state = GameState::Playing;
        return;
    }

    if (IsKeyPressed(KEY_UP) || IsKeyPressed(KEY_W))
        game.codexSelectedLore = (game.codexSelectedLore + static_cast<int>(LORE_ENTRY_COUNT) - 1) %
                                 static_cast<int>(LORE_ENTRY_COUNT);
    else if (IsKeyPressed(KEY_DOWN) || IsKeyPressed(KEY_S))
        game.codexSelectedLore = (game.codexSelectedLore + 1) % static_cast<int>(LORE_ENTRY_COUNT);

    // Toggle-equip owned Relics (up to 2 active!) with keys [1]..[5]
    static constexpr int RELIC_KEYS[RELIC_COUNT] = {KEY_ONE, KEY_TWO, KEY_THREE, KEY_FOUR, KEY_FIVE};
    for (int i = 0; i < RELIC_COUNT; ++i)
    {
        if (IsKeyPressed(RELIC_KEYS[i]))
        {
            if (ToggleEquipRelic(game.player, i))
            {
                PlaySfx(game.audio, SfxId::Craft, 0.65f);
                ShowToast(game, TextFormat("Relic Toggled: %s", GetRelicName(i)), 1.6f);
            }
            else
            {
                ShowToast(game, "Relic Locked — Defeat Mini-Bosses or find Secret Chests!", 1.8f);
            }
        }
    }
}

void UpdatePaused(Game &game)
{
    UpdatePauseMenuUI(game);
}

void UpdateGameAmbientAudio(Game &game, float dt)
{
    if (game.state == GameState::Title || game.state == GameState::Paused)
    {
        UpdateAmbientAudio(game.audio, false, false, 0.0f, 999.0f, false, 1, dt);
        return;
    }

    const World &world = GetActiveZone(game).world;
    float nearestBrazierDist = 999.0f;
    for (const auto &b : world.braziers)
    {
        if (!b.isLit)
            continue;
        float d = Vector3Distance(game.player.position, b.position);
        if (d < nearestBrazierDist)
            nearestBrazierDist = d;
    }

    float nearestPortalDist = 999.0f;
    for (const auto &pr : world.portals)
    {
        float d = Vector3Distance(game.player.position, pr.position);
        if (d < nearestPortalDist)
            nearestPortalDist = d;
    }

    bool guardianActive = false;
    for (const auto &e : world.enemies)
    {
        if (e.isMiniBoss && e.state != EnemyState::Dead && e.state != EnemyState::Idle)
        {
            guardianActive = true;
            break;
        }
    }

    UpdateAmbientAudio(game.audio, true, world.theme.isOutdoor, game.weather.intensity,
                       nearestBrazierDist, guardianActive, 1, dt, nearestPortalDist);
}

void UpdatePlaying(Game &game, float dt)
{
    ZoneState &zone = GetActiveZone(game);
    World &world = zone.world;
    UpdateWorldAnimations(world, dt);

    // Cinematic Boss Intro Cutscene (smooth camera pan to Ser Aldric + letterbox framing!)
    if (game.bossCutsceneTimer > 0.0f)
    {
        game.bossCutsceneTimer = fmaxf(0.0f, game.bossCutsceneTimer - dt);
        Vector3 eye = GetPlayerEyePosition(game.player);
        game.camera.playerCamera.position = eye;
        game.camera.playerCamera.target = Vector3Lerp(game.camera.playerCamera.target,
                                                      game.bossCutsceneTarget, Clamp(dt * 4.2f, 0.0f, 1.0f));
        Vector3 lookDir = Vector3Normalize(Vector3Subtract(game.camera.playerCamera.target, eye));
        game.camera.yaw = atan2f(lookDir.x, -lookDir.z);
        game.camera.pitch = asinf(Clamp(lookDir.y, -0.95f, 0.95f));
        UpdateSparks(game.sparks, world, dt);
        UpdateFloatingNumbers(game.floatingNumbers, dt);
        if (game.dialogueTimer > 0.0f)
            game.dialogueTimer = fmaxf(0.0f, game.dialogueTimer - dt);
        return;
    }

    UpdateGameCamera(game.camera, GetPlayerEyePosition(game.player), dt);
    UpdateSparks(game.sparks, world, dt);
    UpdateSlashArcs(game.slashArcs, dt);
    UpdateNovaWaves(game.novaWaves, dt);
    UpdateFloatingNumbers(game.floatingNumbers, dt);
    if (game.emberNovaCooldown > 0.0f)
        game.emberNovaCooldown = fmaxf(0.0f, game.emberNovaCooldown - dt);

    if (game.zoneBannerTimer > 0.0f)
        game.zoneBannerTimer = fmaxf(0.0f, game.zoneBannerTimer - dt);
    if (game.dialogueTimer > 0.0f)
        game.dialogueTimer = fmaxf(0.0f, game.dialogueTimer - dt);

    if (game.riposteWindowTimer > 0.0f)
        game.riposteWindowTimer = fmaxf(0.0f, game.riposteWindowTimer - dt);
    if (game.screenAberration > 0.0f)
        game.screenAberration = fmaxf(0.0f, game.screenAberration - dt * 2.8f);
    if (game.lightningFlash > 0.0f)
        game.lightningFlash = fmaxf(0.0f, game.lightningFlash - dt * 2.2f);

    // Outdoor storm lightning flashes (Mire Woods & Old Lighthouse during Rain)
    if (world.theme.isOutdoor && game.weather.intensity > 0.45f)
    {
        game.lightningCooldown -= dt;
        if (game.lightningCooldown <= 0.0f)
        {
            game.lightningFlash = 1.0f;
            game.screenAberration = fmaxf(game.screenAberration, 0.35f);
            game.lightningCooldown = 8.5f + RandSpark(0.0f, 11.5f);
            PlaySfx(game.audio, SfxId::Thunder, 0.65f, 0.08f);
        }
    }
    else
    {
        game.lightningCooldown = fminf(game.lightningCooldown, 5.0f);
    }

    // Live visual shader preset toggle [F8] (Hybrid Glow+PS1 / Modern Glow / Heavy PS1 Retro)
    if (IsKeyPressed(KEY_F8))
    {
        game.visualMode = (game.visualMode + 1) % 3;
        PlaySfx(game.audio, SfxId::Pickup, 0.45f);
        ShowToast(game, TextFormat("Visual Style: %s", GetVisualModeName(game.visualMode)), 2.2f);
    }

    if (game.hitStopTimer > 0.0f)
    {
        game.hitStopTimer -= dt;
        return;
    }

    // Pause Menu [ESC] & Journey Codex [Tab]
    if (IsKeyPressed(KEY_ESCAPE))
    {
        game.player.isBlocking = false;
        SetWeaponBlocking(game.weapon, false);
        SetWeaponAiming(game.weapon, false);
        game.menuSelectedIdx = 0;
        game.menuPanel = 0;
        game.menuDraggingSlider = 0;
        EnableCursor();
        game.state = GameState::Paused;
        return;
    }
    if (IsKeyPressed(KEY_TAB))
    {
        game.player.isBlocking = false;
        game.swordCharging = false;
        game.weapon.chargeRatio = 0.0f;
        SetWeaponBlocking(game.weapon, false);
        SetWeaponAiming(game.weapon, false);
        PlaySfx(game.audio, SfxId::PageTurn, 0.72f);
        game.state = GameState::Codex;
        return;
    }
    if (IsKeyPressed(KEY_M))
    {
        game.player.isBlocking = false;
        game.swordCharging = false;
        game.weapon.chargeRatio = 0.0f;
        SetWeaponBlocking(game.weapon, false);
        SetWeaponAiming(game.weapon, false);
        PlaySfx(game.audio, SfxId::PageTurn, 0.72f);
        game.state = GameState::FullMap;
        return;
    }

    // Automatically recover Dropped Gold Bloodstain if player walks right onto it
    TryRecoverDroppedGold(game, 1.35f);

    // Open Field Forge Crafting at any lit Brazier
    if (IsKeyPressed(KEY_C))
    {
        if (game.playerInFirelight)
        {
            game.player.isBlocking = false;
            SetWeaponBlocking(game.weapon, false);
            SetWeaponAiming(game.weapon, false);
            game.state = GameState::Crafting;
            return;
        }
        ShowToast(game, "Stand near a lit Brazier to Craft!", 2.0f);
    }

    // Rest at Lit Brazier [B]: Full HP/MP + Refill Flasks + Checkpoint (Souls-style enemy reset!)
    if (IsKeyPressed(KEY_B))
    {
        if (game.playerInFirelight)
        {
            game.player.health = game.player.maxHealth;
            game.player.mana = game.player.maxMana;
            if (game.player.inventory[ItemType::HealthPotion] < 2)
                game.player.inventory[ItemType::HealthPotion] = 2;
            if (game.player.inventory[ItemType::ManaPotion] < 1)
                game.player.inventory[ItemType::ManaPotion] = 1;
            world.hasRestBrazier = true;
            world.lastRestBrazierPos = game.player.position;
            RespawnZoneEnemies(world, game.ngPlusLevel);
            if (game.bossDefeated)
            {
                world.enemies.erase(
                    std::remove_if(world.enemies.begin(), world.enemies.end(),
                                   [](const Enemy &e) { return e.type == EnemyType::Boss; }),
                    world.enemies.end());
            }
            game.fadeBlack = 0.72f;
            PlaySfx(game.audio, SfxId::BrazierLight, 0.90f);
            SaveGameState(game);
            ShowToast(game, "Rested by the Brazier — HP/MP Restored, Flasks Refilled & Checkpoint Set!", 2.8f);
        }
        else
        {
            ShowToast(game, "Stand near a lit Brazier to Rest [B]!", 1.8f);
        }
    }

    // Story-driven 2-weapon switching: [1] Ashen Longsword, [2] Sacred Ember Staff (once discovered!)
    auto trySwitch = [&](WeaponType next)
    {
        if (game.weapon.activeType != next)
        {
            SwitchWeapon(game.weapon, next);
            game.player.isBlocking = false;
            game.player.parryTimer = 0.0f;
            game.riposteWindowTimer = 0.0f;
        }
    };
    if (IsKeyPressed(KEY_ONE))
        trySwitch(WeaponType::Sword);
    else if (IsKeyPressed(KEY_TWO))
    {
        if (game.player.hasEmberStaff)
            trySwitch(WeaponType::EmberStaff);
        else
            ShowToast(game, "Find the Sacred Ember Staff on the Crypt Altar!", 2.0f);
    }

    // Immediate Riposte on LMB right after a successful Parry
    bool triggeredRiposte = false;
    if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT) && game.riposteWindowTimer > 0.0f && IsMeleeWeapon(game.weapon))
    {
        game.riposteWindowTimer = 0.0f;
        game.player.isBlocking = false;
        game.player.parryTimer = 0.0f;
        if (StartWeaponRiposte(game.weapon))
        {
            triggeredRiposte = true;
            PlaySfx(game.audio, SfxId::SwingThrust, 0.85f);
        }
    }

    // RMB: Block/Parry for Ashen Longsword; EMBER NOVA alt-fire for Ember Staff!
    if (!triggeredRiposte)
    {
        if (IsMeleeWeapon(game.weapon))
        {
            SetWeaponAiming(game.weapon, false);
            bool wantBlock = IsMouseButtonDown(MOUSE_BUTTON_RIGHT);
            bool wasBlocking = game.player.isBlocking;
            SetWeaponBlocking(game.weapon, wantBlock);
            game.player.isBlocking = (game.weapon.state == WeaponState::Blocking);
            if (game.player.isBlocking)
            {
                game.swordCharging = false;
                game.weapon.chargeRatio = 0.0f;
            }
            if (!wasBlocking && game.player.isBlocking)
            {
                float win = PARRY_WINDOW_SEC * (IsRelicEquipped(game.player, RelicId::WardensCrest) ? 1.25f : 1.0f);
                game.player.parryTimer = win;
            }
            else if (!game.player.isBlocking)
                game.player.parryTimer = 0.0f;
        }
        else
        {
            SetWeaponBlocking(game.weapon, false);
            game.player.isBlocking = false;
            game.player.parryTimer = 0.0f;
            SetWeaponAiming(game.weapon, false);

            if (IsMouseButtonPressed(MOUSE_BUTTON_RIGHT) && game.weapon.state == WeaponState::Idle &&
                game.emberNovaCooldown <= 0.0f)
            {
                if (!ConsumeMana(game.player, EMBER_NOVA_MANA_COST))
                {
                    ShowToast(game, "Need 28 Mana for Ember Nova! Drink Mana Flask [J]", 1.8f);
                }
                else if (StartStaffEmberNova(game.weapon))
                {
                    game.emberNovaCooldown = 1.40f;
                    PlaySfx(game.audio, SfxId::FireballCast, 0.92f);
                }
            }
        }
    }

    // Smooth camera FOV zoom when aiming Crossbow
    float targetFov = Lerp(60.0f, 42.0f, game.weapon.aimBlend);
    game.camera.playerCamera.fovy = Lerp(game.camera.playerCamera.fovy, targetFov, Clamp(dt * 12.0f, 0.0f, 1.0f));

    Vector3 moveDir = {0.0f, 0.0f, 0.0f};
    Vector3 forward = GetCameraForward(game.camera);
    Vector3 right = GetCameraRight(game.camera);

    if (IsKeyDown(KEY_W))
        moveDir = Vector3Add(moveDir, forward);
    if (IsKeyDown(KEY_S))
        moveDir = Vector3Subtract(moveDir, forward);
    if (IsKeyDown(KEY_D))
        moveDir = Vector3Add(moveDir, right);
    if (IsKeyDown(KEY_A))
        moveDir = Vector3Subtract(moveDir, right);

    bool jumpPressed = IsKeyPressed(KEY_SPACE);
    bool sprintHeld = IsKeyDown(KEY_LEFT_SHIFT) && !game.weapon.isAiming;

    // Quickstep Dodge [Q] or [L-Alt] (0.26s i-frames + snappy directional camera roll + Ash-Step Ring blast!)
    if (IsKeyPressed(KEY_Q) || IsKeyPressed(KEY_LEFT_ALT))
    {
        Vector3 departPos = game.player.position;
        if (TryStartPlayerDodge(game.player, moveDir, forward))
        {
            SetWeaponBlocking(game.weapon, false);
            game.swordCharging = false;
            game.weapon.chargeRatio = 0.0f;
            float sideDot = Vector3DotProduct(game.player.dodgeDir, right);
            float roll = (fabsf(sideDot) > 0.25f) ? (-sideDot * 4.5f) : 0.0f;
            AddCameraKick(game.camera, -1.2f, roll);
            PlaySfx(game.audio, SfxId::Dodge, 0.72f);

            // Ash-Step Ring Relic: leave an explosive fiery ember shockwave at your departure point!
            if (IsRelicEquipped(game.player, RelicId::AshStepRing))
            {
                constexpr float ASH_R = 3.6f;
                game.novaWaves.push_back({departPos, 0.36f, 0.36f, ASH_R, Color{255, 118, 36, 255}});
                SpawnExplosionSparks(game, {departPos.x, departPos.y + 0.6f, departPos.z}, 20, 1.8f, 5.8f, ORANGE);
                PlaySfx3D(game.audio, SfxId::Explosion, departPos, game.camera.playerCamera, 0.76f);
                for (auto &enemy : world.enemies)
                {
                    if (enemy.state == EnemyState::Dead)
                        continue;
                    if (Vector3Distance(enemy.position, departPos) <= ASH_R)
                    {
                        bool wasElite = enemy.isElite;
                        bool wasMini = enemy.isMiniBoss;
                        int mbId = enemy.miniBossId;
                        float actual = 0.0f;
                        if (DamageEnemy(enemy, 32.0f, -1, departPos, 7.5f, true, true, &actual, true))
                        {
                            SpawnFloatingNumber(game, {enemy.position.x, enemy.position.y + 1.4f, enemy.position.z},
                                                TextFormat("%.0f ASH!", actual), ORANGE, 1.15f);
                            if (enemy.state == EnemyState::Dead)
                            {
                                DropEnemyLoot(world.pickups, enemy, game.ngPlusLevel);
                                OnEnemyKilled(game, enemy.position, wasElite, wasMini, mbId);
                            }
                        }
                    }
                }
            }
        }
    }

    float supportY = GetWorldSupportHeight(world, game.player.position.x, game.player.position.z,
                                           game.player.position.y, 0.28f);
    UpdatePlayer(game.player, moveDir, jumpPressed, sprintHeld, dt, world.obstacles, supportY);

    // Keep player smoothly inside the Open-World island shoreline
    if (world.isOpenWorld)
    {
        float rSq = game.player.position.x * game.player.position.x +
                    game.player.position.z * game.player.position.z;
        constexpr float maxIslandR = 82.0f;
        if (rSq > maxIslandR * maxIslandR)
        {
            float r = sqrtf(rSq);
            game.player.position.x = (game.player.position.x / r) * maxIslandR;
            game.player.position.z = (game.player.position.z / r) * maxIslandR;
        }
    }

    // Interactive Dungeon Puzzles (Pushable Crates & Floor Pressure Switches)
    PuzzleUpdateResult puzzleRes = UpdateWorldPuzzles(world, game.player, dt);
    if (puzzleRes.switchActivated)
    {
        game.secretsFound += 1;
        SpawnExplosionSparks(game, {puzzleRes.rewardPos.x, puzzleRes.rewardPos.y + 0.8f, puzzleRes.rewardPos.z},
                             28, 2.0f, 6.2f, GOLD);
        SpawnFloatingNumber(game, {puzzleRes.rewardPos.x, puzzleRes.rewardPos.y + 1.3f, puzzleRes.rewardPos.z},
                            "PUZZLE SOLVED!", GOLD, 1.35f, 1.3f);
        PlaySfx3D(game.audio, SfxId::SwitchPress, puzzleRes.rewardPos, game.camera.playerCamera, 0.92f);
        PlaySfx(game.audio, SfxId::SecretReveal, 0.80f);
        ShowToast(game, "ANCIENT MECHANISM UNLOCKED! A Relic Chest materialized nearby!", 3.2f);
    }

    // LMB attack / Charged Cinder Cleave (hold LMB on Ashen Longsword) / Fireball Cast
    if (!triggeredRiposte && !game.player.isBlocking)
    {
        if (game.weapon.activeType == WeaponType::EmberStaff)
        {
            game.swordCharging = false;
            game.weapon.chargeRatio = 0.0f;
            if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT) && game.weapon.state == WeaponState::Idle)
            {
                if (!ConsumeMana(game.player, FIREBALL_MANA_COST))
                {
                    ShowToast(game, "Not enough Mana! Drink Mana Flask [J]", 1.8f);
                }
                else if (StartWeaponSwing(game.weapon))
                {
                    PlaySfx(game.audio, SfxId::FireballCast, 0.82f);
                }
            }
        }
        else if (game.weapon.state == WeaponState::Idle)
        {
            if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT))
            {
                game.swordCharging = true;
                game.swordChargeHold = 0.0f;
                game.weapon.chargeRatio = 0.0f;
            }
            if (game.swordCharging)
            {
                if (IsMouseButtonDown(MOUSE_BUTTON_LEFT))
                {
                    game.swordChargeHold += dt;
                    game.weapon.chargeRatio = Clamp((game.swordChargeHold - 0.14f) / 0.34f, 0.0f, 1.0f);
                }
                else
                {
                    // Release LMB: full charge unleashes blazing Cinder Cleave, quick tap performs combo slash!
                    bool doCleave = (game.weapon.chargeRatio >= 0.72f);
                    game.swordCharging = false;
                    game.swordChargeHold = 0.0f;
                    game.weapon.chargeRatio = 0.0f;
                    if (doCleave && StartWeaponChargedCleave(game.weapon))
                    {
                        PlaySfx(game.audio, SfxId::SwingThrust, 0.92f);
                    }
                    else if (StartWeaponSwing(game.weapon))
                    {
                        SfxId swingSfx = (game.weapon.currentAttack == SwordAttackType::Thrust)
                                             ? SfxId::SwingThrust
                                             : SfxId::SwingLight;
                        PlaySfx(game.audio, swingSfx, 0.72f);
                    }
                }
            }
        }
        else
        {
            game.swordCharging = false;
            game.weapon.chargeRatio = 0.0f;
        }
    }
    else
    {
        game.swordCharging = false;
        game.weapon.chargeRatio = 0.0f;
    }

    bool isMoving = game.player.isGrounded &&
                    (game.player.velocity.x * game.player.velocity.x +
                         game.player.velocity.z * game.player.velocity.z >
                     0.01f);

    if (isMoving)
    {
        game.footstepTimer -= dt;
        if (game.footstepTimer <= 0.0f)
        {
            PlaySfx(game.audio, SfxId::Footstep, 0.32f, 0.12f);
            game.footstepTimer = game.player.isSprinting ? 0.42f : 0.56f;
        }
    }
    else
    {
        game.footstepTimer = 0.12f;
    }

    if (IsKeyPressed(KEY_T))
        AdvanceWorldClock(game.clock, 2.0f);
    if (IsKeyPressed(KEY_R))
        ToggleWeather(game.weather);
    if (IsKeyPressed(KEY_F5))
    {
        if (SaveGameState(game))
        {
            PlaySfx(game.audio, SfxId::Craft, 0.70f);
            ShowToast(game, "Game Saved! [F9 to Load]", 2.0f);
        }
        else
        {
            ShowToast(game, "Failed to Save Game!", 2.0f);
        }
    }
    if (IsKeyPressed(KEY_F9))
    {
        if (LoadGameState(game))
        {
            PlaySfx(game.audio, SfxId::Pickup, 0.75f);
            ShowToast(game, "Game Loaded!", 2.0f);
            return;
        }
        ShowToast(game, "No Save File Found!", 1.8f);
    }

    UpdateAtmosphere(game.clock, game.weather, game.player.position, world.theme.isOutdoor, dt);
    game.lighting = ComputeAtmosphereLighting(game.clock, game.weather, world.theme.skyColor, world.theme.isOutdoor);

    // Rising Nighttide Ocean: surges up gently during Nighttide and recedes at Dawn!
    float targetWater = game.lighting.isNight ? 0.28f : -0.35f;
    game.waterLevel = Lerp(game.waterLevel, targetWater, Clamp(dt * 0.55f, 0.0f, 1.0f));

    // Open-World seamless region arrival banner when crossing between landmarks
    if (world.isOpenWorld)
    {
        const char *reg = GetOpenWorldRegionName(game.player.position);
        if (game.currentRegionName != reg)
        {
            game.currentRegionName = reg;
            game.zoneBannerTimer = 3.1f;
        }
    }

    for (auto &z : game.zones)
    {
        if (z.initialized)
            UpdateBraziers(z.world, game.weather.intensity, dt);
    }

    if (UpdateWeapon(game.weapon, isMoving, game.player.isSprinting, dt))
        HandleWeaponAction(game);

    bool rainingOutdoors = world.theme.isOutdoor && (game.weather.type == WeatherType::Rain || game.weather.intensity > 0.35f);
    ProjectileEvents projEvents = UpdateProjectiles(game.projectiles, world, game.player,
                                                    game.lighting.isNight, rainingOutdoors, dt,
                                                    CountRemainingGlobalTideAnchors(game));
    if (projEvents.fireballBurst)
    {
        SpawnExplosionSparks(game, projEvents.eventPos, 18, 2.0f, 6.2f, ORANGE);
        PlaySfx3D(game.audio, SfxId::Explosion, projEvents.eventPos, game.camera.playerCamera, 0.88f);
        Vector3 cratePos{};
        if (DamageBreakableRadius(world, projEvents.eventPos, 3.0f, cratePos, game.ngPlusLevel))
        {
            SpawnWoodSplinters(game, cratePos);
            PlaySfx3D(game.audio, SfxId::CrateBreak, cratePos, game.camera.playerCamera, 0.85f);
        }
    }
    if (projEvents.brazierIgnited)
    {
        RevealMinimapAround(world, projEvents.brazierPos, 9.0f);
        ShowToast(game, "Brazier Ignited by Fireball!", 2.0f);
    }
    if (projEvents.targetIgnited)
    {
        game.secretsFound += 1;
        SpawnExplosionSparks(game, projEvents.targetPos, 30, 2.2f, 6.4f, GOLD);
        SpawnFloatingNumber(game, projEvents.targetPos, "RUNE LIT!", GOLD, 1.4f, 1.3f);
        PlaySfx3D(game.audio, SfxId::SecretReveal, projEvents.targetPos, game.camera.playerCamera, 0.95f);
        ShowToast(game, "RUNIC BRAZIER IGNITED! Hidden Fire Relic Chest revealed!", 3.2f);
    }
    if (projEvents.secretBroken)
    {
        game.secretsFound += 1;
        SpawnExplosionSparks(game, projEvents.secretPos, 28, 2.2f, 6.4f, GOLD);
        SpawnFloatingNumber(game, projEvents.secretPos, "SECRET!", GOLD, 1.4f, 1.2f);
        PlaySfx3D(game.audio, SfxId::SecretReveal, projEvents.secretPos, game.camera.playerCamera, 0.95f);
        ShowToast(game, "SECRET WALL SHATTERED! Hidden Chest Revealed!", 2.8f);
    }
    if (projEvents.anchorDestroyed)
    {
        OnTideAnchorDestroyed(game, projEvents.anchorPos);
    }
    else if (projEvents.anchorHit)
    {
        SpawnExplosionSparks(game, projEvents.anchorPos, 18, 2.0f, 5.5f, Color{200, 120, 255, 255});
        SpawnFloatingNumber(game, projEvents.anchorPos, "ANCHOR HIT!", Color{215, 145, 255, 255}, 1.15f);
        PlaySfx3D(game.audio, SfxId::HitWall, projEvents.anchorPos, game.camera.playerCamera, 0.85f);
    }
    if (projEvents.barrelDetonated)
    {
        DetonateOilBarrel(game, projEvents.barrelPos, 0);
    }
    if (projEvents.hitEnemy)
    {
        game.hitIndicatorTimer = 0.28f;
        game.lastHitPoint = projEvents.eventPos;
        bool anyCrit = false;
        for (const auto &eh : projEvents.enemyHits)
        {
            SpawnHitBurst(game, eh.pos, {0.0f, 0.5f, 0.0f}, eh.enemyType, eh.isCrit);
            if (eh.isCrit)
            {
                anyCrit = true;
                SpawnFloatingNumber(game, eh.pos, TextFormat("%.0f CRIT!", eh.damage), GOLD, 1.35f, 1.0f);
            }
            else if (eh.isWeak)
            {
                SpawnFloatingNumber(game, eh.pos, TextFormat("%.0f WEAK!", eh.damage), ORANGE, 1.15f);
            }
            else
            {
                SpawnFloatingNumber(game, eh.pos, TextFormat("%.0f", eh.damage), WHITE, 1.0f);
            }

            if (eh.killed)
                OnEnemyKilled(game, eh.pos, eh.wasElite, eh.wasMiniBoss, eh.miniBossId);
        }
        PlaySfx3D(game.audio, anyCrit ? SfxId::CritHit : SfxId::HitFlesh,
                  projEvents.eventPos, game.camera.playerCamera, 0.90f);
    }
    else if (projEvents.hitWall)
    {
        SpawnExplosionSparks(game, projEvents.eventPos, 6, 1.2f, 3.0f, LIGHTGRAY);
        PlaySfx3D(game.audio, SfxId::HitWall, projEvents.eventPos, game.camera.playerCamera, 0.65f);
    }
    if (projEvents.playerParried)
    {
        TriggerWeaponBlockRecoil(game.weapon, true);
        AddCameraKick(game.camera, 2.0f, -2.8f);
        SpawnSteelSparks(game, true);
        game.hitStopTimer = 0.06f;
        PlaySfx3D(game.audio, SfxId::Parry, projEvents.eventPos, game.camera.playerCamera, 0.95f);
        ShowToast(game, "SPELL PARRY — DARK ORB REFLECTED!", 1.8f);
        if (IsRelicEquipped(game.player, RelicId::CrimsonFang))
        {
            HealPlayer(game.player, 18.0f);
            RestoreMana(game.player, 20.0f);
            SpawnFloatingNumber(game, {projEvents.eventPos.x, 1.6f, projEvents.eventPos.z}, "+18 HP FANG!", GOLD, 1.15f);
        }
    }
    else if (projEvents.playerBlocked)
    {
        TriggerWeaponBlockRecoil(game.weapon, false);
        AddCameraKick(game.camera, -1.2f, 1.4f);
        SpawnSteelSparks(game, false);
        PlaySfx3D(game.audio, SfxId::Block, projEvents.eventPos, game.camera.playerCamera, 0.85f);
    }
    else if (projEvents.playerHit)
    {
        AddCameraKick(game.camera, -1.8f, 2.2f);
        PlaySfx(game.audio, SfxId::PlayerHurt, 0.85f);
    }

    // Update dungeon floor Spike Traps & Molten Lava Pits!
    TrapUpdateResult trapRes = UpdateSpikeTraps(world, game.player, dt);
    if (trapRes.playerHit)
    {
        AddCameraKick(game.camera, -2.4f, RandSpark(-2.0f, 2.0f));
        PlaySfx(game.audio, SfxId::PlayerHurt, 0.90f);
        ShowToast(game, "Impaled by Iron Spikes!", 1.4f);
    }
    if (trapRes.enemyKilled)
        OnEnemyKilled(game, trapRes.killPos, trapRes.enemyWasElite);

    if (world.lavaDamageCooldown > 0.0f)
        world.lavaDamageCooldown = fmaxf(0.0f, world.lavaDamageCooldown - dt);
    if (world.isModularDungeon && world.lavaDamageCooldown <= 0.0f && IsPointInLava(world, game.player.position))
    {
        world.lavaDamageCooldown = 0.50f;
        if (DamagePlayer(game.player, 14.0f, game.player.position) == DamageResult::Hit)
        {
            SpawnExplosionSparks(game, {game.player.position.x, 0.2f, game.player.position.z}, 12, 1.5f, 4.2f, ORANGE);
            AddCameraKick(game.camera, -1.6f, RandSpark(-1.5f, 1.5f));
            PlaySfx(game.audio, SfxId::PlayerHurt, 0.85f);
            ShowToast(game, "SCORCHED BY MOLTEN LAVA!", 1.3f);
        }
    }

    // Molten Lava Pits also scorch & ignite enemies lured or blasted onto them!
    game.enemyLavaTickTimer -= dt;
    if (world.isModularDungeon && game.enemyLavaTickTimer <= 0.0f)
    {
        game.enemyLavaTickTimer = 0.50f;
        for (auto &enemy : world.enemies)
        {
            if (enemy.state == EnemyState::Dead || enemy.type == EnemyType::Boss)
                continue;
            if (IsPointInLava(world, enemy.position))
            {
                bool wasElite = enemy.isElite;
                bool wasMini = enemy.isMiniBoss;
                int mbId = enemy.miniBossId;
                float actual = 0.0f;
                if (DamageEnemy(enemy, 24.0f, -1, enemy.position, 1.2f, true, true, &actual))
                {
                    ApplyBurnToEnemy(enemy, 3.0f);
                    SpawnExplosionSparks(game, {enemy.position.x, 0.35f, enemy.position.z}, 6, 1.0f, 3.2f, ORANGE);
                    SpawnFloatingNumber(game, {enemy.position.x, enemy.position.y + 1.4f, enemy.position.z},
                                        TextFormat("%.0f LAVA", actual), ORANGE, 1.0f);
                    if (enemy.state == EnemyState::Dead)
                    {
                        DropEnemyLoot(world.pickups, enemy, game.ngPlusLevel);
                        OnEnemyKilled(game, enemy.position, wasElite, wasMini, mbId);
                    }
                }
            }
        }
    }

    static std::vector<FireLight> enemyFireLights;
    enemyFireLights.clear();
    for (const auto &b : world.braziers)
    {
        if (b.isLit)
            enemyFireLights.push_back({b.position, b.lightRadius});
    }

    EnemyUpdateResult enemyEvents = UpdateEnemies(world.enemies, game.player, dt,
                                                  world.obstacles, world.navGrid,
                                                  game.lighting.isNight, game.ngPlusLevel,
                                                  &enemyFireLights);
    // Keep enemies smoothly following outdoor hills, 3D staircases, and 2nd-floor platforms!
    for (auto &e : world.enemies)
    {
        float targetY = GetWorldSupportHeight(world, e.position.x, e.position.z, e.position.y, e.radius);
        if (targetY < e.position.y)
            e.position.y = fmaxf(targetY, e.position.y - 7.5f * dt); // Smooth gravity fall off ledges
        else
            e.position.y = targetY;
    }
    if (enemyEvents.enemyAggroed)
    {
        PlaySfx3D(game.audio, SfxId::EnemyAlert, enemyEvents.aggroPos, game.camera.playerCamera, 0.72f);
    }
    if (enemyEvents.unblockableTelegraph)
    {
        PlaySfx3D(game.audio, SfxId::BossRoar, enemyEvents.eventPos, game.camera.playerCamera, 0.62f, 0.14f);
    }
    if (enemyEvents.burnKilled)
    {
        OnEnemyKilled(game, enemyEvents.burnKillPos, enemyEvents.miniBossDefeated,
                      enemyEvents.miniBossDefeated, enemyEvents.defeatedMiniBossId);
    }
    if (enemyEvents.wraithBlinked)
    {
        PlaySfx3D(game.audio, SfxId::WraithBlink, enemyEvents.blinkTo, game.camera.playerCamera, 0.85f);
        SpawnHitBurst(game, {enemyEvents.blinkFrom.x, 1.1f, enemyEvents.blinkFrom.z}, {0.0f, 1.0f, 0.0f},
                      EnemyType::ShadowWraith, false);
        SpawnHitBurst(game, {enemyEvents.blinkTo.x, 1.1f, enemyEvents.blinkTo.z}, {0.0f, 1.0f, 0.0f},
                      EnemyType::ShadowWraith, false);
    }
    for (const auto &shot : enemyEvents.shots)
    {
        SpawnProjectile(game.projectiles, ProjectileKind::DarkOrb, shot.origin, shot.direction,
                        shot.damage, 4.0f, 0, true);
        PlaySfx3D(game.audio, SfxId::FireballCast, shot.origin, game.camera.playerCamera, 0.72f);
    }
    if (enemyEvents.playerDodged)
    {
        SpawnFloatingNumber(game, {enemyEvents.eventPos.x, 1.65f, enemyEvents.eventPos.z}, "EVADED!", SKYBLUE, 1.15f);
    }
    else if (enemyEvents.playerParried)
    {
        TriggerWeaponBlockRecoil(game.weapon, true);
        AddCameraKick(game.camera, 2.2f, -3.4f);
        game.screenAberration = fmaxf(game.screenAberration, 0.55f);
        SpawnSteelSparks(game, true);
        game.hitStopTimer = 0.075f;
        game.riposteWindowTimer = RIPOSTE_WINDOW_SEC;
        PlaySfx3D(game.audio, SfxId::Parry, enemyEvents.eventPos, game.camera.playerCamera, 0.95f);
        if (IsRelicEquipped(game.player, RelicId::CrimsonFang))
        {
            HealPlayer(game.player, 18.0f);
            RestoreMana(game.player, 20.0f);
            SpawnFloatingNumber(game, {enemyEvents.eventPos.x, 1.75f, enemyEvents.eventPos.z}, "+18 HP FANG!", GOLD, 1.15f);
        }
    }
    else if (enemyEvents.playerBlocked)
    {
        TriggerWeaponBlockRecoil(game.weapon, false);
        AddCameraKick(game.camera, -1.4f, 1.8f);
        SpawnSteelSparks(game, false);
        PlaySfx3D(game.audio, SfxId::Block, enemyEvents.eventPos, game.camera.playerCamera, 0.85f);
    }
    else if (enemyEvents.playerHit)
    {
        float sideRoll = (GetRandomValue(0, 1) == 0) ? -2.4f : 2.4f;
        AddCameraKick(game.camera, -2.0f, sideRoll);
        game.screenAberration = fmaxf(game.screenAberration, 0.85f);
        PlaySfx(game.audio, SfxId::PlayerHurt, 0.82f);
    }

    if (world.enemies.empty())
        zone.cleared = true;

    size_t prevPickups = world.pickups.size();
    UpdatePickups(world.pickups, game.player, dt);
    if (world.pickups.size() < prevPickups)
        PlaySfx(game.audio, SfxId::Pickup, 0.60f);

    if (IsKeyPressed(KEY_H) && GetItemCount(game.player, ItemType::HealthPotion) > 0)
    {
        if (HealPlayer(game.player, 38.0f))
        {
            game.player.inventory[ItemType::HealthPotion] -= 1;
            PlaySfx(game.audio, SfxId::PotionDrink, 0.78f);
        }
    }

    if (IsKeyPressed(KEY_J) && GetItemCount(game.player, ItemType::ManaPotion) > 0)
    {
        if (RestoreMana(game.player, 55.0f))
        {
            game.player.inventory[ItemType::ManaPotion] -= 1;
            PlaySfx(game.audio, SfxId::PotionDrink, 0.78f, 0.12f);
        }
    }

    if (IsKeyPressed(KEY_E))
    {
        Vector3 chestPos{};
        int chestGold = 0;
        bool firstLoreRead = false;
        if (TryRecoverDroppedGold(game, 2.4f))
        {
            // Recovered bloodstain gold
        }
        else if (Vector3 altarPos{}; TryClaimStaffAltar(world, game.player, altarPos))
        {
            SpawnExplosionSparks(game, {altarPos.x, altarPos.y + 1.4f, altarPos.z}, 30, 2.0f, 6.2f, ORANGE);
            SpawnFloatingNumber(game, {altarPos.x, altarPos.y + 1.8f, altarPos.z}, "EMBER STAFF!", GOLD, 1.4f, 1.4f);
            PlaySfx(game.audio, SfxId::ChestOpen, 0.95f);
            SwitchWeapon(game.weapon, WeaponType::EmberStaff);
            SaveGameState(game);
            ShowToast(game, "RELIC CLAIMED: EMBER STAFF [2] — Wield Fire against the Nighttide!", 3.6f);
        }
        else if (const Chest *targetChest = FindNearestClosedChest(world, game.player.position, 2.4f, game.lighting.isNight);
                 targetChest != nullptr)
        {
            bool wasSpecialChest = targetChest->isSecret || targetChest->isNightOnly;
            if (TryOpenNearestChest(world, game.player, chestPos, chestGold, 2.4f, game.lighting.isNight))
            {
                if (IsRelicEquipped(game.player, RelicId::GoldDrinker))
                {
                    int extra = static_cast<int>(roundf(static_cast<float>(chestGold) * 0.35f));
                    game.player.inventory[ItemType::Gold] += extra;
                    chestGold += extra;
                }
                SpawnExplosionSparks(game, {chestPos.x, chestPos.y + 0.65f, chestPos.z}, 22, 1.8f, 5.2f, GOLD);
                SpawnFloatingNumber(game, {chestPos.x, chestPos.y + 1.1f, chestPos.z}, TextFormat("+%d GOLD", chestGold), GOLD, 1.3f, 1.1f);
                PlaySfx3D(game.audio, SfxId::ChestOpen, chestPos, game.camera.playerCamera, 0.92f);

                int relicUnlocked = wasSpecialChest ? GrantNextUnownedRelic(game.player) : -1;
                if (relicUnlocked >= 0)
                {
                    PlaySfx(game.audio, SfxId::SecretReveal, 0.92f);
                    SpawnFloatingNumber(game, {chestPos.x, chestPos.y + 1.75f, chestPos.z},
                                        TextFormat("RELIC: %s!", GetRelicName(relicUnlocked)), GOLD, 1.45f, 1.6f);
                    ShowToast(game, TextFormat("ANCIENT RELIC CLAIMED: %s [Tab] (+%d Gold)!", GetRelicName(relicUnlocked), chestGold), 4.2f);
                }
                else
                {
                    ShowToast(game, TextFormat("Treasure Claimed: +%d Gold & Supplies!", chestGold), 2.4f);
                }
            }
        }
        else if (int loreId = TryReadNearestLoreTablet(world, game.player.position, firstLoreRead); loreId >= 0)
        {
            game.activeLoreId = loreId;
            if (loreId >= 0 && loreId < static_cast<int>(LORE_ENTRY_COUNT))
                game.loreDiscovered[static_cast<size_t>(loreId)] = true;
            if (firstLoreRead)
                game.player.inventory[ItemType::Gold] += 15;
            PlaySfx(game.audio, SfxId::PageTurn, 0.78f);
            game.player.isBlocking = false;
            SetWeaponBlocking(game.weapon, false);
            SetWeaponAiming(game.weapon, false);
            game.state = GameState::ReadingLore;
            return;
        }
        else if (const Door *closedDoor = FindNearestClosedDoor(world, game.player.position);
                 closedDoor != nullptr)
        {
            bool wasLocked = closedDoor->isLocked;
            Vector3 doorPos = closedDoor->position;
            if (TryOpenNearestDoor(world, game.player))
            {
                if (wasLocked)
                    PlaySfx(game.audio, SfxId::Unlock, 0.85f);
                PlaySfx3D(game.audio, SfxId::DoorOpen, doorPos, game.camera.playerCamera, 0.88f);
                AddCameraKick(game.camera, 0.5f, 0.0f);

                // Door Breach Tension: enemies lurking just behind the door hear it swing open and charge!
                bool alerted = false;
                for (auto &enemy : world.enemies)
                {
                    if (enemy.state == EnemyState::Idle && enemy.type != EnemyType::Boss &&
                        Vector3Distance(enemy.position, doorPos) <= 10.5f)
                    {
                        enemy.state = EnemyState::Chase;
                        enemy.lastKnownPlayerPos = game.player.position;
                        enemy.hasLastKnownPos = true;
                        alerted = true;
                    }
                }
                if (alerted)
                    PlaySfx3D(game.audio, SfxId::EnemyAlert, doorPos, game.camera.playerCamera, 0.78f);
            }
            else if (wasLocked)
            {
                PlaySfx3D(game.audio, SfxId::LockedDoor, doorPos, game.camera.playerCamera, 0.85f);
                ShowToast(game, "Locked Iron Door — Find a Brass Key!", 1.8f);
            }
        }
        else if (const Portal *portal = FindNearestPortal(world, game.player.position))
        {
            if (portal->targetZone >= 0 && portal->targetZone < static_cast<int>(game.zones.size()))
            {
                PlaySfx(game.audio, SfxId::WraithBlink, 0.80f);
                EnterZone(game, portal->targetZone, portal->isReturn);
                const ZoneTheme &newTheme = GetActiveZone(game).world.theme;
                game.lighting = ComputeAtmosphereLighting(game.clock, game.weather, newTheme.skyColor, newTheme.isOutdoor);
                SaveGameState(game);
            }
        }
    }

    World &currentWorld = GetActiveZone(game).world;
    game.playerInFirelight = IsPointInBrazierLight(currentWorld, game.player.position);

    // Wash blood off the Ashen Longsword in outdoor rain (and let dry blood fade very gradually over time)
    if (game.weapon.bloodLevel > 0.0f)
    {
        if (rainingOutdoors)
            game.weapon.bloodLevel = fmaxf(0.0f, game.weapon.bloodLevel - dt * 0.24f);
        else
            game.weapon.bloodLevel = fmaxf(0.0f, game.weapon.bloodLevel - dt * 0.012f);
    }

    // Smooth proximity to nearest Portal for ethereal space-warp post-processing shimmer
    float targetWarp = 0.0f;
    for (const auto &portal : currentWorld.portals)
    {
        float d = Vector3Distance(game.player.position, portal.position);
        if (d < 4.8f)
            targetWarp = fmaxf(targetWarp, 1.0f - (d / 4.8f));
    }
    game.portalProximity = Lerp(game.portalProximity, targetWarp, Clamp(dt * 4.0f, 0.0f, 1.0f));

    float revealRadius = game.lighting.isNight ? (game.playerInFirelight ? 9.5f : 6.5f) : 10.5f;
    RevealMinimapAround(currentWorld, game.player.position, revealRadius);
    UpdateInteractHint(game);
}

void UpdateDeadScene(Game &game, float dt)
{
    const float deadDuration = 2.5f;
    game.deadTimer += dt;

    float t = Clamp(game.deadTimer / 0.8f, 0.0f, 1.0f);
    float fallEyeY = Lerp(game.player.eyeHeight, 0.35f, t);

    game.camera.pitch = Lerp(game.camera.pitch, 18.0f * DEG2RAD, Clamp(dt * 3.0f, 0.0f, 1.0f));
    Vector3 fallenPos = {game.player.position.x, game.player.position.y + fallEyeY, game.player.position.z};
    Vector3 forward = {
        sinf(game.camera.yaw) * cosf(game.camera.pitch),
        sinf(game.camera.pitch),
        -cosf(game.camera.yaw) * cosf(game.camera.pitch)};
    game.camera.playerCamera.position = fallenPos;
    game.camera.playerCamera.target = Vector3Add(fallenPos, forward);

    bool skipPressed = (game.deadTimer >= 1.0f) && (IsKeyPressed(KEY_SPACE) || IsKeyPressed(KEY_ENTER));
    if (game.deadTimer >= deadDuration || skipPressed)
    {
        RespawnInCurrentZone(game);
        game.state = GameState::Playing;
    }
}
} // namespace

void EnsureZoneInitialized(Game &game, int zoneIndex)
{
    if (zoneIndex < 0 || zoneIndex >= static_cast<int>(ZONES.size()))
        return;

    const ZoneConfig &cfg = ZONES[static_cast<size_t>(zoneIndex)];
    ZoneState &zone = game.zones[static_cast<size_t>(zoneIndex)];
    if (zone.initialized)
        return;

    zone.spawnPos = {0.0f, 0.0f, 0.0f};
    if (!LoadMaroonedDungeon(zone.world, cfg.mapPath, zone.spawnPos, zoneIndex, game.ngPlusLevel))
    {
        if (!LoadDungeonFromImage(zone.world, cfg.mapPath, zone.spawnPos, zoneIndex, game.ngPlusLevel))
            InitWorld(zone.world);
    }

    if (zoneIndex >= 0 && zoneIndex < 3 && game.tideAnchorsBroken[static_cast<size_t>(zoneIndex)])
    {
        for (auto &ta : zone.world.tideAnchors)
        {
            ta.destroyed = true;
            ta.hp = 0.0f;
        }
    }

    for (auto &tab : zone.world.loreTablets)
    {
        if (tab.loreId >= 0 && tab.loreId < static_cast<int>(LORE_ENTRY_COUNT) &&
            game.loreDiscovered[static_cast<size_t>(tab.loreId)])
        {
            tab.isRead = true;
        }
    }

    zone.world.theme = cfg.theme;
    for (auto &portal : zone.world.portals)
        portal.targetZone = portal.isReturn ? cfg.prevZone : cfg.nextZone;
    zone.initialized = true;
    zone.cleared = zone.world.enemies.empty();
}

void ResetGame(Game &game)
{
    game.zones.assign(ZONES.size(), ZoneState{});
    InitPlayer(game.player, {0.0f, 0.0f, 0.0f});
    game.player.inventory[ItemType::HealthPotion] = 2;
    game.player.inventory[ItemType::ManaPotion] = 1;
    ResetWeapon(game.weapon);
    InitAtmosphere(game.clock, game.weather);
    game.interactHint = InteractHint::None;
    game.hitIndicatorTimer = 0.0f;
    game.hitStopTimer = 0.0f;
    game.riposteWindowTimer = 0.0f;
    game.deadTimer = 0.0f;
    game.footstepTimer = 0.0f;
    game.elapsedTime = 0.0f;
    game.waterLevel = -0.35f;
    game.currentRegionName = "The Sunken Bastion";
    game.tideAnchorsBroken.fill(false);
    game.bossWardNotified = false;
    game.playerInFirelight = false;
    game.bossDefeated = false;
    game.bossIntroSpoken = false;
    game.statusToast.clear();
    game.statusToastTimer = 0.0f;
    game.dialogueText.clear();
    game.dialogueTimer = 0.0f;
    game.sparks.clear();
    game.slashArcs.clear();
    game.floatingNumbers.clear();
    game.novaWaves.clear();
    game.projectiles.clear();
    game.swordCharging = false;
    game.swordChargeHold = 0.0f;
    game.emberNovaCooldown = 0.0f;
    game.droppedGold = {};
    game.activeLoreId = -1;
    game.codexSelectedLore = 0;
    game.deathCount = 0;
    game.totalKills = 0;
    game.secretsFound = 0;
    game.ngPlusLevel = 0;
    game.highestZoneReached = 0;
    game.loreDiscovered.fill(false);
    EnterZone(game, 0, false);
    if (game.player.hasEmberStaff)
        GetActiveZone(game).world.staffAltarTaken = true;
    const ZoneTheme &theme = GetActiveZone(game).world.theme;
    game.lighting = ComputeAtmosphereLighting(game.clock, game.weather, theme.skyColor, theme.isOutdoor);
}

void StartNewGamePlus(Game &game)
{
    // Preserve Pilgrim's hard-earned Shrine upgrades, supplies, Gold, and Codex Lore!
    int keptMelee = game.player.meleeUpgradeLevel;
    int keptStaff = game.player.staffUpgradeLevel;
    int keptVit = game.player.vitalityUpgradeLevel;
    int keptArmor = game.player.armorUpgradeLevel;
    bool keptHasStaff = game.player.hasEmberStaff;
    float keptMaxHp = game.player.maxHealth;
    auto keptInv = game.player.inventory;
    keptInv[ItemType::Key] = 0; // Fresh keys required for locked gates in the new cycle
    WeaponType keptWeapon = game.weapon.activeType;
    uint8_t keptRelics = game.player.relicsOwned;
    auto keptEquippedRelics = game.player.equippedRelics;
    int keptKills = game.totalKills;
    int keptSecrets = game.secretsFound;
    auto keptLore = game.loreDiscovered;
    int nextNg = game.ngPlusLevel + 1;

    ResetGame(game);

    game.ngPlusLevel = nextNg;
    game.loreDiscovered = keptLore;
    game.totalKills = keptKills;
    game.secretsFound = keptSecrets;
    game.player.meleeUpgradeLevel = keptMelee;
    game.player.staffUpgradeLevel = keptStaff;
    game.player.vitalityUpgradeLevel = keptVit;
    game.player.armorUpgradeLevel = keptArmor;
    game.player.hasEmberStaff = keptHasStaff;
    game.player.maxHealth = keptMaxHp;
    game.player.health = keptMaxHp;
    game.player.mana = game.player.maxMana;
    game.player.inventory = keptInv;
    game.player.relicsOwned = keptRelics;
    game.player.equippedRelics = keptEquippedRelics;
    game.weapon.activeType = keptWeapon;

    // Re-initialize zones with NG+ enemy HP/damage/Gold scaling
    game.zones.assign(ZONES.size(), ZoneState{});
    EnterZone(game, 0, false);
    if (game.player.hasEmberStaff)
        GetActiveZone(game).world.staffAltarTaken = true;
    const ZoneTheme &theme = GetActiveZone(game).world.theme;
    game.lighting = ComputeAtmosphereLighting(game.clock, game.weather, theme.skyColor, theme.isOutdoor);
    SaveGameState(game);
    ShowToast(game, TextFormat("NIGHTTIDE NG+%d BEGINS! Foes grow deadlier, Gold richer.", game.ngPlusLevel), 3.4f);
}

bool IsLoreDiscovered(const Game &game, int loreId)
{
    if (loreId < 0 || loreId >= static_cast<int>(LORE_ENTRY_COUNT))
        return false;
    return game.loreDiscovered[static_cast<size_t>(loreId)];
}

int CountDiscoveredLore(const Game &game)
{
    int count = 0;
    for (bool b : game.loreDiscovered)
        if (b)
            count++;
    return count;
}

int CountRemainingGlobalTideAnchors(const Game &game)
{
    if (!game.zones.empty() && game.zones[0].initialized && game.zones[0].world.isOpenWorld)
        return CountRemainingTideAnchors(game.zones[0].world);
    int rem = 0;
    for (bool broken : game.tideAnchorsBroken)
        if (!broken)
            rem++;
    return rem;
}

void LaunchGameFromMenu(Game &game, bool loadSaved, int startZone)
{
    if (loadSaved && HasSaveFile())
    {
        RenderLoadingScreenFrame(0.45f, "NIGHTTIDE", "Restoring saved voyage...", 1);
        if (LoadGameState(game))
        {
            RenderLoadingScreenFrame(1.0f, GetActiveZone(game).world.theme.name, "Hoist the Black Flag...", 1);
            ShowToast(game, "Loaded Saved Voyage!", 2.0f);
            game.camera.playerCamera.fovy = 60.0f;
            game.fadeBlack = 0.85f;
            DisableCursor();
            PollInputEvents();
            game.state = GameState::Playing;
            return;
        }
    }

    int targetZ = std::max(0, std::min(static_cast<int>(ZONES.size()) - 1, startZone));
    RenderLoadingScreenFrame(0.30f, ZONES[static_cast<size_t>(targetZ)].theme.name,
                             "Charting the Drowned Fortress...", targetZ);
    ResetGame(game);
    if (targetZ > 0)
    {
        RenderLoadingScreenFrame(0.68f, ZONES[static_cast<size_t>(targetZ)].theme.name,
                                 "Unsealing Royal Vaults & Candelabras...", targetZ);
        // Corsairs descending straight into Realms II-IV carry both story weapons!
        game.player.hasEmberStaff = true;
        EnterZone(game, targetZ, false);
        const ZoneTheme &newTheme = GetActiveZone(game).world.theme;
        game.lighting = ComputeAtmosphereLighting(game.clock, game.weather, newTheme.skyColor, newTheme.isOutdoor);
    }
    RenderLoadingScreenFrame(1.0f, GetActiveZone(game).world.theme.name,
                             "Hoist the Black Flag...", targetZ);

    game.camera.playerCamera.fovy = 60.0f;
    game.fadeBlack = 0.85f;
    DisableCursor();
    PollInputEvents();
    game.state = (targetZ == 0) ? GameState::Intro : GameState::Playing;
}

void InitGame(Game &game)
{
    RenderLoadingScreenFrame(0.10f, "NIGHTTIDE", "Awakening 3D Audio Engine...", 0);
    InitAudioSystem(game.audio);

    RenderLoadingScreenFrame(0.28f, "NIGHTTIDE", "Forging Gothic Shaders & Lighting...", 1);
    InitLightingSystem(game.lightingSys);

    RenderLoadingScreenFrame(0.50f, "NIGHTTIDE", "Sculpting 3D Modular Dungeon Kit & Relics...", 2);
    InitWorldAssets(game.worldAssets, game.lightingSys);
    InitPostFx(game.postFx, GetScreenWidth(), GetScreenHeight());

    RenderLoadingScreenFrame(0.75f, "NIGHTTIDE", "Tempering Steel & Summoning Guardians...", 3);
    InitWeapon(game.weapon);
    ApplyLightingShaderToModel(game.lightingSys, game.weapon.model);
    if (game.weapon.hasStaffModel)
        ApplyLightingShaderToModel(game.lightingSys, game.weapon.staffModel);
    ApplyLightingShaderToModel(game.lightingSys, game.weapon.cubeModel);
    // Keep sphereModel unlit so the Ember Staff crystal orb glows vividly in darkness
    if (FileExists("assets/sprites/portalSheet.png"))
    {
        game.portalTexture = LoadTexture("assets/sprites/portalSheet.png");
        if (game.portalTexture.id != 0)
            SetTextureFilter(game.portalTexture, TEXTURE_FILTER_POINT);
    }
    game.enemySprites = LoadAllEnemySprites();

    RenderLoadingScreenFrame(0.92f, "NIGHTTIDE", "Entering The Sunken Bastion...", 4);
    game.state = GameState::Title;
    ResetGame(game);

    RenderLoadingScreenFrame(1.00f, "NIGHTTIDE", "The Crownless Corsair Rises...", 0);
}

void UnloadGame(Game &game)
{
    if (game.portalTexture.id != 0)
    {
        UnloadTexture(game.portalTexture);
        game.portalTexture = {};
    }
    UnloadAllEnemySprites(game.enemySprites);
    UnloadWorldAssets(game.worldAssets);
    UnloadPostFx(game.postFx);
    UnloadWeapon(game.weapon);
    UnloadLightingSystem(game.lightingSys);
    UnloadAudioSystem(game.audio);
}

void UpdateGame(Game &game, float dt)
{
    game.elapsedTime += dt;
    if (game.statusToastTimer > 0.0f)
        game.statusToastTimer = fmaxf(0.0f, game.statusToastTimer - dt);
    if (game.fadeBlack > 0.0f)
        game.fadeBlack = fmaxf(0.0f, game.fadeBlack - dt * 1.85f);

    float targetLetterbox = (game.bossCutsceneTimer > 0.0f) ? 0.115f : 0.0f;
    game.letterboxAmount = Lerp(game.letterboxAmount, targetLetterbox, Clamp(dt * 5.0f, 0.0f, 1.0f));

    switch (game.state)
    {
    case GameState::Title:
    {
        const World &titleWorld = GetActiveZone(game).world;
        const ZoneTheme &theme = titleWorld.theme;
        game.lighting = ComputeAtmosphereLighting(game.clock, game.weather, theme.skyColor, theme.isOutdoor);

        // Live 3D Orbiting Title Screen Camera slowly circling the candlelit crypt chamber!
        Vector3 orbitCenter = titleWorld.isOpenWorld ? Vector3{0.0f, 1.50f, 0.0f}
                                                     : GetActiveZone(game).spawnPos;
        float ang = game.elapsedTime * 0.16f;
        float rad = titleWorld.isOpenWorld ? 7.8f : 2.35f;
        float camH = titleWorld.isOpenWorld ? 3.5f : 1.95f;
        game.camera.playerCamera.position = {
            orbitCenter.x + cosf(ang) * rad,
            orbitCenter.y + camH + 0.14f * sinf(game.elapsedTime * 0.6f),
            orbitCenter.z + sinf(ang) * rad};
        game.camera.playerCamera.target = {orbitCenter.x, orbitCenter.y + 1.35f, orbitCenter.z};
        game.camera.playerCamera.fovy = 58.0f;

        UpdateTitleMenuUI(game);
        break;
    }

    case GameState::Intro:
        if (IsKeyPressed(KEY_SPACE) || IsKeyPressed(KEY_ENTER) || IsMouseButtonPressed(MOUSE_BUTTON_LEFT))
        {
            game.zoneBannerTimer = 4.0f;
            game.state = GameState::Playing;
        }
        break;

    case GameState::Playing:
        UpdatePlaying(game, dt);
        if (game.player.health <= 0.0f)
        {
            game.deathCount += 1;
            int carriedGold = GetItemCount(game.player, ItemType::Gold);
            if (carriedGold > 0)
            {
                game.droppedGold = {true, game.currentZone, game.player.position, carriedGold};
                game.player.inventory[ItemType::Gold] = 0;
            }
            else if (game.droppedGold.active)
            {
                // Dying a second time before recovering your previous Bloodstain destroys it forever!
                game.droppedGold.active = false;
                game.droppedGold.amount = 0;
            }
            game.deadTimer = 0.0f;
            game.state = GameState::DeadScene;
        }
        break;

    case GameState::Paused:
        UpdatePaused(game);
        break;

    case GameState::Crafting:
        UpdateCrafting(game);
        break;

    case GameState::ReadingLore:
        UpdateReadingLore(game);
        break;

    case GameState::Codex:
        UpdateCodex(game);
        break;

    case GameState::FullMap:
        if (IsKeyPressed(KEY_M) || IsKeyPressed(KEY_ESCAPE) || IsMouseButtonPressed(MOUSE_BUTTON_RIGHT))
            game.state = GameState::Playing;
        break;

    case GameState::NpcDialogue:
        UpdateNpcDialogue(game);
        break;

    case GameState::Victory:
        if (IsKeyPressed(KEY_G))
        {
            StartNewGamePlus(game);
            game.state = GameState::Playing;
        }
        else if (IsKeyPressed(KEY_SPACE))
        {
            game.state = GameState::Playing;
        }
        else if (IsKeyPressed(KEY_ENTER))
        {
            ResetGame(game);
            game.state = GameState::Playing;
        }
        break;

    case GameState::DeadScene:
        UpdateDeadScene(game, dt);
        break;
    }

    UpdateGameAmbientAudio(game, dt);

    if (game.hitIndicatorTimer > 0.0f)
        game.hitIndicatorTimer = fmaxf(0.0f, game.hitIndicatorTimer - dt);
}

void DrawGame3D(const Game &game)
{
    const World &activeWorld = GetActiveZone(game).world;

    static std::vector<FireLight> dynamicLights;
    dynamicLights.clear();
    for (const auto &p : game.projectiles)
    {
        if (p.alive && p.kind == ProjectileKind::Fireball)
            dynamicLights.push_back({p.position, 7.5f});
    }
    if (game.weapon.activeType == WeaponType::EmberStaff)
    {
        Vector3 staffGlowPos = Vector3Add(game.camera.playerCamera.position,
                                          Vector3Scale(GetCameraForward(game.camera), 0.7f));
        dynamicLights.push_back({staffGlowPos, 4.8f});
    }
    if (game.droppedGold.active && game.droppedGold.zoneIndex == game.currentZone)
    {
        dynamicLights.push_back({{game.droppedGold.position.x, 1.0f, game.droppedGold.position.z}, 5.5f});
    }
    if (activeWorld.hasStaffAltar && !activeWorld.staffAltarTaken)
    {
        dynamicLights.push_back({{activeWorld.staffAltarPos.x, activeWorld.staffAltarPos.y + 1.85f, activeWorld.staffAltarPos.z}, 6.2f});
    }
    if (game.state == GameState::Title)
    {
        Vector3 c = GetActiveZone(game).spawnPos;
        dynamicLights.push_back({{c.x, c.y + 1.8f, c.z}, 9.0f});
    }
    for (const auto &ft : activeWorld.fireballTargets)
    {
        dynamicLights.push_back({{ft.position.x, ft.position.y + 2.0f, ft.position.z}, ft.isLit ? 7.5f : 3.8f});
    }
    for (const auto &ta : activeWorld.tideAnchors)
    {
        if (ta.destroyed)
            continue;
        if (Vector3DistanceSqr(ta.position, game.camera.playerCamera.position) <= 42.0f * 42.0f)
            dynamicLights.push_back({{ta.position.x, ta.position.y + 2.8f, ta.position.z}, 9.5f});
    }
    // Cast warm molten orange light from nearby Lava Pit tiles onto sculpted dungeon arches!
    if (activeWorld.isModularDungeon)
    {
        int lavaLightsAdded = 0;
        for (size_t i = 0; i < activeWorld.modFloors.size() && lavaLightsAdded < 3; i += 7)
        {
            const auto &fl = activeWorld.modFloors[i];
            if (!fl.isLava)
                continue;
            if (Vector3DistanceSqr(fl.position, game.camera.playerCamera.position) <= 18.0f * 18.0f)
            {
                dynamicLights.push_back({{fl.position.x, 0.95f, fl.position.z}, 7.8f});
                lavaLightsAdded++;
            }
        }
    }

    UpdateLightingUniforms(game.lightingSys, game.clock, game.weather, game.lighting,
                           game.camera.playerCamera, activeWorld, game.elapsedTime, &dynamicLights,
                           game.lightningFlash);

    static std::vector<FireLight> activeFireLights;
    activeFireLights.clear();
    for (const auto &brazier : activeWorld.braziers)
    {
        if (brazier.isLit)
            activeFireLights.push_back({brazier.position, brazier.lightRadius * 1.45f});
    }
    for (const auto &dl : dynamicLights)
        activeFireLights.push_back(dl);

    float enemyFogDensity = activeWorld.theme.isOutdoor
                                ? (game.lighting.isNight ? 0.052f : 0.018f) + game.weather.intensity * 0.032f
                                : (game.lighting.isNight ? 0.062f : 0.040f);

    BeginMode3D(game.camera.playerCamera);
    if (activeWorld.theme.isOutdoor && game.lightingSys.skyboxReady)
    {
        DrawSkyDome3D(game.lightingSys, game.clock, game.weather, game.lighting,
                      game.camera.playerCamera, game.elapsedTime, game.lightningFlash);
    }
    if (game.lightingSys.ready)
    {
        DrawWorldLit(activeWorld, game.lighting, game.elapsedTime, true, &game.lightingSys, &game.worldAssets,
                     game.camera.playerCamera.position);

        SetLightingModelIdentity(game.lightingSys);
        SetLightingSurfaceDetail(game.lightingSys, 0.0f);
        BeginShaderMode(game.lightingSys.shader);
        DrawPickups(activeWorld.pickups);
        EndShaderMode();
    }
    else
    {
        DrawWorldLit(activeWorld, game.lighting, game.elapsedTime, false, nullptr, nullptr,
                     game.camera.playerCamera.position);
        DrawPickups(activeWorld.pickups);
    }

    // Animated 3D Nighttide Ocean surrounding outdoor islands (surges higher during Nighttide!)
    if (activeWorld.theme.isOutdoor && game.lightingSys.waterReady)
    {
        DrawOceanWater3D(game.lightingSys, game.clock, game.weather, game.lighting,
                         game.camera.playerCamera, game.elapsedTime, game.waterLevel);
    }

    // Soft radial ground contact shadows & AoE danger telegraphs anchor 2D sprites to the 3D floor
    rlDisableDepthMask();
    DrawWorldGroundDecals(activeWorld, game.elapsedTime, &game.lightingSys, game.lighting.isNight);
    DrawEnemyGroundShadows(activeWorld.enemies, game.elapsedTime, &game.lightingSys);
    rlEnableDepthMask();

    // 3D emissive flames, loot outlines, bloodstain beacon & projectiles
    DrawWorldFlames(activeWorld, game.lighting, game.elapsedTime, game.lightingSys.ready, game.lighting.isNight);
    DrawPickupOutlines(activeWorld.pickups, game.elapsedTime);
    DrawWorldGlowHalos(activeWorld, game.camera.playerCamera, game.lightingSys, game.elapsedTime);
    if (game.droppedGold.active && game.droppedGold.zoneIndex == game.currentZone)
    {
        Vector3 gp = game.droppedGold.position;
        float gy = GetWorldGroundHeight(activeWorld, gp.x, gp.z);
        float pulse = 0.85f + 0.18f * sinf(game.elapsedTime * 4.2f);
        float bob = gy + 0.72f + 0.14f * sinf(game.elapsedTime * 2.8f);
        DrawCylinder({gp.x, gy, gp.z}, 0.10f * pulse, 0.22f * pulse, 2.35f, 12, Fade(GOLD, 0.32f));
        DrawSphere({gp.x, bob, gp.z}, 0.24f * pulse, GOLD);
        DrawSphereWires({gp.x, bob, gp.z}, 0.30f * pulse, 6, 6, WHITE);
        DrawCylinder({gp.x, gy + 0.010f, gp.z}, 0.85f * pulse, 0.90f * pulse, 0.002f, 18, Fade(GOLD, 0.28f));
    }
    DrawProjectiles3D(game.projectiles, game.elapsedTime);

    // Unified far-to-near depth-sorted billboard pass (Portals + Enemies together)
    // Uses cutoutShader / portalShader + disabled depth writes to eliminate transparent-box clipping
    struct BillboardEntry
    {
        bool isPortal;
        size_t index;
        float distSq;
    };
    static std::vector<BillboardEntry> billboards;
    billboards.clear();
    billboards.reserve(activeWorld.portals.size() + activeWorld.enemies.size());

    for (size_t i = 0; i < activeWorld.portals.size(); ++i)
    {
        billboards.push_back({true, i,
                              Vector3DistanceSqr(activeWorld.portals[i].position, game.camera.playerCamera.position)});
    }
    for (size_t i = 0; i < activeWorld.enemies.size(); ++i)
    {
        float dSq = Vector3DistanceSqr(activeWorld.enemies[i].position, game.camera.playerCamera.position);
        if (activeWorld.isOpenWorld && activeWorld.enemies[i].type != EnemyType::Boss && dSq > 68.0f * 68.0f)
            continue;
        billboards.push_back({false, i, dSq});
    }

    std::sort(billboards.begin(), billboards.end(),
              [](const BillboardEntry &a, const BillboardEntry &b)
              { return a.distSq > b.distSq; });

    rlDisableDepthMask();
    bool cutoutActive = false;
    for (const auto &entry : billboards)
    {
        if (entry.isPortal)
        {
            if (cutoutActive)
            {
                EndShaderMode();
                cutoutActive = false;
            }
            DrawSinglePortalBillboard(activeWorld.portals[entry.index], game.camera.playerCamera,
                                      game.elapsedTime, game.lightingSys, &game.portalTexture);
        }
        else
        {
            if (game.lightingSys.cutoutReady && !cutoutActive)
            {
                BeginShaderMode(game.lightingSys.cutoutShader);
                cutoutActive = true;
            }
            DrawSingleEnemyBillboard(activeWorld.enemies[entry.index], game.camera.playerCamera,
                                     game.enemySprites, game.elapsedTime,
                                     &game.lighting, &activeFireLights, enemyFogDensity);
        }
    }
    if (cutoutActive)
        EndShaderMode();
    rlEnableDepthMask();

    DrawWeather3D(game.weather, game.player.position, activeWorld.theme.isOutdoor);
    DrawAtmosphericMotes(game.player.position, activeWorld.theme.styleId, game.elapsedTime, game.lighting.isNight);
    DrawSparks3D(game.sparks);
    DrawSlashArcs3D(game.slashArcs);
    DrawNovaWaves3D(game.novaWaves);
    EndMode3D();
}

void DrawGameScene(Game &game)
{
    const bool drawFirstPersonWeapon =
        (game.state != GameState::Title && game.state != GameState::Intro &&
         game.state != GameState::DeadScene && game.bossCutsceneTimer <= 0.0f);

    if (BeginPostFxScene(game.postFx, game.lighting.skyColor))
    {
        DrawGame3D(game);
        EndPostFxScene(game.postFx);

        ClearBackground(BLACK);

        float hpRatio = (game.player.maxHealth > 0.0f)
                            ? Clamp(game.player.health / game.player.maxHealth, 0.0f, 1.0f)
                            : 1.0f;
        float lowHp = (game.state == GameState::Playing)
                          ? Clamp((0.36f - hpRatio) / 0.36f, 0.0f, 1.0f)
                          : 0.0f;
        float flashOut = GetActiveZone(game).world.theme.isOutdoor ? game.lightningFlash : 0.0f;
        float deathDesat = (game.state == GameState::DeadScene)
                               ? Clamp(game.deadTimer / 1.35f, 0.0f, 0.92f)
                               : 0.0f;

        DrawPostFxComposite(game.postFx, game.elapsedTime, game.visualMode,
                            game.screenAberration, game.portalProximity, lowHp, flashOut,
                            0.0f, game.letterboxAmount, deathDesat);

        // Dedicated No-Clip First-Person Weapon Render Pass!
        // Backbuffer depth is clean (scene rendered to FBO), so weapon self-occludes perfectly and NEVER clips into walls!
        if (drawFirstPersonWeapon)
        {
            BeginMode3D(game.camera.playerCamera);
            SetLightingSurfaceDetail(game.lightingSys, 0.0f);
            DrawWeapon(game.weapon, game.camera.playerCamera);
            EndMode3D();
        }
    }
    else
    {
        ClearBackground(game.lighting.skyColor);
        DrawGame3D(game);
        if (drawFirstPersonWeapon)
        {
            BeginMode3D(game.camera.playerCamera);
            rlDisableDepthTest();
            SetLightingSurfaceDetail(game.lightingSys, 0.0f);
            DrawWeapon(game.weapon, game.camera.playerCamera);
            rlEnableDepthTest();
            EndMode3D();
        }
    }

    if (game.fadeBlack > 0.005f)
        DrawRectangle(0, 0, GetScreenWidth(), GetScreenHeight(), Fade(BLACK, Clamp(game.fadeBlack, 0.0f, 1.0f)));
}

ZoneState &GetActiveZone(Game &game)
{
    return game.zones[static_cast<size_t>(game.currentZone)];
}

const ZoneState &GetActiveZone(const Game &game)
{
    return game.zones[static_cast<size_t>(game.currentZone)];
}
