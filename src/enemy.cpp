#include "enemy.h"
#include "lighting.h"
#include "player.h"
#include <raymath.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <queue>

constexpr float DETECT_RADIUS = 12.0f;
constexpr float LOSE_RADIUS = 16.5f;
constexpr float ATTACK_ENGAGE_DELAY = 0.28f;
constexpr float MIN_PLAYER_SEPARATION = 0.9f;
constexpr float REPATH_INTERVAL = 0.35f;
constexpr float FORGET_TIME = 6.0f;
constexpr int FACING_HYSTERESIS_FRAMES = 5;

static constexpr size_t ENEMY_TYPE_COUNT = static_cast<size_t>(EnemyType::Count);

static const std::array<EnemyDef, ENEMY_TYPE_COUNT> ENEMY_DEFS = {{
    // EnemyType::Skeleton — fierce 4-direction Pirate Skeleton Raider
    {"Pirate Skeleton", "assets/sprites/skeletonSheet.png", 200.0f, false, true,
     0.4f, 1.75f, 2.55f, 115.0f, 18.0f, 1.45f, 1.15f,
     {{{ItemType::Gold, 18}, {ItemType::Bone, 1}, {ItemType::Key, 0}}}},
    // EnemyType::Goblin — ferocious 4-direction Bilge Goblin cutthroat
    {"Bilge Goblin", "assets/sprites/goblinSheet.png", 200.0f, false, true,
     0.4f, 1.65f, 3.25f, 95.0f, 14.0f, 1.38f, 0.98f,
     {{{ItemType::Gold, 18}, {ItemType::Fang, 1}, {ItemType::Key, 0}}}},
    // EnemyType::ShadowWraith — 4-direction phantom corsair; lure to candlelight or burn with Ember Staff
    {"Shadow Wraith", "assets/sprites/wraithSheet.png", 200.0f, false, true,
     0.42f, 1.95f, 3.45f, 135.0f, 22.0f, 1.58f, 1.05f,
     {{{ItemType::Gold, 34}, {ItemType::ManaPotion, 0}, {ItemType::Bone, 1}}}},
    // EnemyType::Boss (unused/removed — slot preserved for savefile enum compatibility)
    {"Removed", "", 200.0f, false, true,
     0.65f, 2.75f, 2.80f, 820.0f, 28.0f, 2.25f, 1.15f,
     {{{ItemType::Gold, 250}, {ItemType::HealthPotion, 2}, {ItemType::ManaPotion, 2}}}},
    // EnemyType::CursedGuard — heavy Royal Armada Morion Guard; Parry -> Riposte breaks his shield
    {"Royal Cursed Guard", "assets/sprites/guardSheet.png", 200.0f, false, true,
     0.45f, 1.95f, 2.35f, 190.0f, 25.0f, 1.68f, 1.25f,
     {{{ItemType::Gold, 42}, {ItemType::HealthPotion, 0}, {ItemType::Key, 0}}}},
    // EnemyType::AshCultist — ranged Skull Wizard hexer; fires parry-reflectable Dark Orbs!
    {"Skull Wizard", "assets/sprites/skullWizardSheet.png", 200.0f, false, true,
     0.40f, 1.88f, 2.85f, 125.0f, 16.0f, 1.55f, 1.22f,
     {{{ItemType::Gold, 36}, {ItemType::ManaPotion, 0}, {ItemType::Bone, 1}}}},
    // EnemyType::CryptBrute — massive Armored Executioner with Crimson Unblockable overhead smash!
    {"Armada Executioner", "assets/sprites/bruteSheet.png", 200.0f, false, true,
     0.52f, 2.16f, 2.18f, 260.0f, 32.0f, 1.95f, 1.45f,
     {{{ItemType::Gold, 58}, {ItemType::HealthPotion, 0}, {ItemType::Bone, 1}}}},
}};

const EnemyDef &GetEnemyDef(EnemyType type)
{
    size_t idx = static_cast<size_t>(type);
    if (idx >= ENEMY_TYPE_COUNT)
        idx = 0;
    return ENEMY_DEFS[idx];
}

const char *GetEnemyDisplayName(const Enemy &enemy)
{
    if (enemy.isMiniBoss)
    {
        switch (enemy.miniBossId)
        {
        case 1:
            return "Captain Blackwake";
        case 2:
            return "Inquisitor Salazar";
        case 3:
            return "Madame Bellamy";
        default:
            break;
        }
    }
    return GetEnemyDef(enemy.type).name;
}

struct EnemyAnimClip
{
    std::vector<Rectangle> frames;
    float speed;
    bool loop;
};

static std::vector<Rectangle> MakeGridRowFrames(float cellW, float cellH, int row, int count)
{
    std::vector<Rectangle> frames;
    frames.reserve(count);
    for (int col = 0; col < count; ++col)
        frames.push_back({col * cellW, row * cellH, cellW, cellH});
    return frames;
}

static const EnemyAnimClip &GetAnimClip(EnemyType type, EnemyState state)
{
    using StateClips = std::array<EnemyAnimClip, 4>;
    static const std::array<StateClips, ENEMY_TYPE_COUNT> clips = []()
    {
        std::array<StateClips, ENEMY_TYPE_COUNT> table{};
        for (size_t i = 0; i < ENEMY_TYPE_COUNT; ++i)
        {
            float cell = ENEMY_DEFS[i].frameSize;
            if (ENEMY_DEFS[i].has4DirSheet)
            {
                // 5x6 4-direction sheet: Row 0=Idle(3 dirs), Row 1=FrontWalk, Row 2=SideWalk,
                // Row 3=BackWalk, Row 4=Attack(5), Row 5=Dead(4)
                table[i] = {{
                    {MakeGridRowFrames(cell, cell, 0, 1), 0.24f, true},  // Idle
                    {MakeGridRowFrames(cell, cell, 1, 4), 0.13f, true},  // Chase
                    {MakeGridRowFrames(cell, cell, 4, 5), 0.125f, false}, // Attack (non-looping synced swing)
                    {MakeGridRowFrames(cell, cell, 5, 4), 0.18f, false}, // Dead
                }};
            }
            else
            {
                table[i] = {{
                    {MakeGridRowFrames(cell, cell, 0, 1), 0.24f, true},  // Idle
                    {MakeGridRowFrames(cell, cell, 1, 4), 0.13f, true},  // Chase
                    {MakeGridRowFrames(cell, cell, 2, 5), 0.125f, false}, // Attack (non-looping synced swing)
                    {MakeGridRowFrames(cell, cell, 4, 4), 0.18f, false}, // Dead
                }};
            }
        }
        return table;
    }();

    size_t typeIdx = static_cast<size_t>(type);
    if (typeIdx >= ENEMY_TYPE_COUNT)
        typeIdx = 0;
    size_t stateIdx = static_cast<size_t>(state);
    return clips[typeIdx][stateIdx];
}

static void ApplyStateAnimation(Enemy &enemy, EnemyState nextState)
{
    enemy.state = nextState;
    const EnemyAnimClip &clip = GetAnimClip(enemy.type, nextState);
    enemy.animFrame = 0;
    enemy.animFrameCount = static_cast<int>(clip.frames.size());
    enemy.animTimer = 0.0f;
    enemy.animSpeed = clip.speed;
    enemy.animLoop = clip.loop;
}

static void SetEnemyState(Enemy &enemy, EnemyState nextState)
{
    if (enemy.state == nextState)
        return;

    ApplyStateAnimation(enemy, nextState);
    enemy.isPatrolling = false;
    enemy.hasPatrolTarget = false;
    enemy.attackSwinging = false;
    enemy.attackHitApplied = false;
    enemy.isStrafing = false;

    if (nextState == EnemyState::Attack)
    {
        if (enemy.attackCooldown > ATTACK_ENGAGE_DELAY)
            enemy.attackCooldown = ATTACK_ENGAGE_DELAY;
    }
    else if (nextState == EnemyState::Idle)
    {
        enemy.patrolWaitTimer = 1.2f + static_cast<float>(GetRandomValue(0, 180)) * 0.01f;
    }
}

static void EnterChaseState(Enemy &enemy, Vector3 targetPos)
{
    enemy.lastKnownPlayerPos = targetPos;
    enemy.hasLastKnownPos = true;
    enemy.forgetTimer = 0.0f;
    enemy.repathTimer = 0.0f;
    SetEnemyState(enemy, EnemyState::Chase);
}

static void UpdateEnemyAnimation(Enemy &enemy, float dt)
{
    if (enemy.state == EnemyState::Attack && !enemy.attackSwinging && !enemy.isStrafing)
        return;
    if (enemy.state == EnemyState::Idle && !enemy.isPatrolling)
        return;
    if (enemy.animFrameCount <= 1)
        return;

    enemy.animTimer += dt;
    if (enemy.animTimer < enemy.animSpeed)
        return;

    if (enemy.animFrame + 1 < enemy.animFrameCount)
    {
        enemy.animTimer -= enemy.animSpeed;
        enemy.animFrame++;
    }
    else if (enemy.animLoop)
    {
        enemy.animTimer -= enemy.animSpeed;
        enemy.animFrame = 0;
    }
    else
    {
        // Hold final frame cleanly at end of non-looping clip (Attack / Dead)
        enemy.animTimer = enemy.animSpeed;
    }
}

static void ComputeSpriteFootPadding(const Color *pixels, int imgW, int imgH, float cellW, float cellH,
                                     std::array<std::array<float, 5>, 6> &outPad)
{
    for (auto &rowArr : outPad)
        rowArr.fill(0.0f);

    if (!pixels || imgW <= 0 || imgH <= 0 || cellW <= 1.0f || cellH <= 1.0f)
        return;

    int rows = std::min(6, std::max(1, static_cast<int>(roundf(static_cast<float>(imgH) / cellH))));
    int cols = std::min(5, std::max(1, static_cast<int>(roundf(static_cast<float>(imgW) / cellW))));

    for (int r = 0; r < rows; ++r)
    {
        int y0 = static_cast<int>(floorf(static_cast<float>(r) * cellH));
        int y1 = std::min(imgH - 1, static_cast<int>(floorf(static_cast<float>(r + 1) * cellH)) - 1);
        int cellHeightPx = std::max(1, y1 - y0 + 1);

        for (int c = 0; c < cols; ++c)
        {
            int x0 = static_cast<int>(floorf(static_cast<float>(c) * cellW));
            int x1 = std::min(imgW - 1, static_cast<int>(floorf(static_cast<float>(c + 1) * cellW)) - 1);

            int maxOpaqueY = -1;
            for (int y = y1; y >= y0; --y)
            {
                for (int x = x0; x <= x1; ++x)
                {
                    if (pixels[y * imgW + x].a >= 90)
                    {
                        maxOpaqueY = y;
                        break;
                    }
                }
                if (maxOpaqueY >= 0)
                    break;
            }

            if (maxOpaqueY >= y0)
            {
                int bottomPadPx = y1 - maxOpaqueY;
                outPad[static_cast<size_t>(r)][static_cast<size_t>(c)] =
                    Clamp(static_cast<float>(bottomPadPx) / static_cast<float>(cellHeightPx), 0.0f, 0.45f);
            }
        }
    }
}

static Texture2D LoadSpriteTextureAndPadding(Image &img, bool removeBlackBg, float cellW, float cellH,
                                             std::array<std::array<float, 5>, 6> &outPad)
{
    ImageFormat(&img, PIXELFORMAT_UNCOMPRESSED_R8G8B8A8);
    Color *pixels = LoadImageColors(img);
    if (!pixels)
        return LoadTextureFromImage(img);

    const int w = img.width;
    const int h = img.height;

    if (removeBlackBg)
    {
        std::vector<uint8_t> visited(static_cast<size_t>(w) * h, 0);
        std::queue<int> frontier;

        auto tryEnqueue = [&](int x, int y)
        {
            if (x < 0 || x >= w || y < 0 || y >= h)
                return;
            int idx = y * w + x;
            if (visited[idx])
                return;
            Color c = pixels[idx];
            // Flood-fill only near-black outer background so dark inner outlines stay intact
            if (c.a > 0 && c.r <= 12 && c.g <= 12 && c.b <= 12)
            {
                visited[idx] = 1;
                frontier.push(idx);
            }
        };

        for (int x = 0; x < w; ++x)
        {
            tryEnqueue(x, 0);
            tryEnqueue(x, h - 1);
        }
        for (int y = 1; y < h - 1; ++y)
        {
            tryEnqueue(0, y);
            tryEnqueue(w - 1, y);
        }

        while (!frontier.empty())
        {
            int idx = frontier.front();
            frontier.pop();
            pixels[idx] = BLANK;

            int cx = idx % w;
            int cy = idx / w;
            tryEnqueue(cx + 1, cy);
            tryEnqueue(cx - 1, cy);
            tryEnqueue(cx, cy + 1);
            tryEnqueue(cx, cy - 1);
        }
    }

    ComputeSpriteFootPadding(pixels, w, h, cellW, cellH, outPad);

    Texture2D tex = LoadTextureFromImage(img);
    if (tex.id != 0 && removeBlackBg)
        UpdateTexture(tex, pixels);
    UnloadImageColors(pixels);
    return tex;
}

EnemySprite LoadEnemySprite(const char *imagePath, float baseFrameHeight, bool removeBlackBg)
{
    EnemySprite sprite{};
    sprite.baseFrameHeight = (baseFrameHeight > 0.0f) ? baseFrameHeight : 200.0f;
    sprite.cellW = sprite.baseFrameHeight;
    sprite.cellH = sprite.baseFrameHeight;

    if (imagePath == nullptr || imagePath[0] == '\0')
        return sprite;

    Image img = LoadImage(imagePath);
    if (img.data != nullptr)
    {
        // Auto-detect exact 5x6 grid cell size so BOTH 1000x1200 and high-res 1856x2227 sheets slice seamlessly!
        if (img.width >= 5 && img.height >= 6)
        {
            sprite.cellW = static_cast<float>(img.width) / 5.0f;
            sprite.cellH = static_cast<float>(img.height) / 6.0f;
            sprite.baseFrameHeight = sprite.cellH;
        }
        sprite.texture = LoadSpriteTextureAndPadding(img, removeBlackBg, sprite.cellW, sprite.cellH, sprite.cellFootPad);
        UnloadImage(img);
    }

    if (sprite.texture.id != 0)
        SetTextureFilter(sprite.texture, TEXTURE_FILTER_POINT);

    return sprite;
}

void UnloadEnemySprite(EnemySprite &sprite)
{
    if (sprite.texture.id != 0)
    {
        UnloadTexture(sprite.texture);
        sprite.texture = {};
    }
}

std::vector<EnemySprite> LoadAllEnemySprites()
{
    std::vector<EnemySprite> sprites;
    sprites.reserve(ENEMY_TYPE_COUNT);
    for (const auto &def : ENEMY_DEFS)
        sprites.push_back(LoadEnemySprite(def.spritePath, def.frameSize, def.removeBlackBg));
    return sprites;
}

void UnloadAllEnemySprites(std::vector<EnemySprite> &sprites)
{
    for (auto &sprite : sprites)
        UnloadEnemySprite(sprite);
    sprites.clear();
}

void InitEnemy(Enemy &enemy, Vector3 startPos, EnemyType type)
{
    const EnemyDef &def = GetEnemyDef(type);
    enemy.type = type;
    enemy.position = startPos;
    enemy.spawnPos = startPos;
    enemy.patrolTarget = startPos;
    enemy.velocity = {0.0f, 0.0f, 0.0f};
    float initAngle = static_cast<float>(GetRandomValue(0, 359)) * DEG2RAD;
    enemy.facingDir = (type == EnemyType::Boss)
                          ? Vector3{0.0f, 0.0f, 1.0f}
                          : Vector3{cosf(initAngle), 0.0f, sinf(initAngle)};
    enemy.radius = def.radius;
    enemy.height = def.height;
    enemy.speed = def.speed;
    enemy.maxHealth = def.maxHealth;
    enemy.health = enemy.maxHealth;

    ApplyStateAnimation(enemy, EnemyState::Idle);

    enemy.lastAttackId = -1;
    enemy.hitFlashTimer = 0.0f;
    enemy.staggerTimer = 0.0f;
    enemy.attackCooldown = 0.0f;
    enemy.rangedCooldown = 2.6f;
    enemy.bossPhase = 1;
    enemy.isElite = false;
    enemy.isMiniBoss = false;
    enemy.miniBossId = 0;
    enemy.isGuarding = false;
    enemy.guardTimer = 0.0f;
    enemy.specialCooldown = 2.6f + static_cast<float>(GetRandomValue(0, 140)) * 0.01f;
    enemy.lungeTimer = 0.0f;
    enemy.lungeDir = {0.0f, 0.0f, 0.0f};
    enemy.burnTimer = 0.0f;
    enemy.burnTickAccum = 0.0f;
    enemy.currentSwingUnblockable = false;
    enemy.swingCounter = 0;
    enemy.deathTimer = 0.0f;

    enemy.patrolWaitTimer = 0.8f + static_cast<float>(GetRandomValue(0, 220)) * 0.01f;
    enemy.patrolMoveTimer = 0.0f;
    enemy.hasPatrolTarget = false;
    enemy.isPatrolling = false;
    enemy.attackSwinging = false;
    enemy.attackHitApplied = false;
    enemy.isStrafing = false;
    enemy.strafeSign = (GetRandomValue(0, 1) == 0) ? -1.0f : 1.0f;
    enemy.strafeSwitchTimer = 1.8f + static_cast<float>(GetRandomValue(0, 180)) * 0.01f;
    enemy.facingView = 0;
    enemy.candidateFacingView = 0;
    enemy.facingStreak = 0;

    enemy.path.clear();
    enemy.pathIndex = 0;
    enemy.repathTimer = 0.0f;
    enemy.forgetTimer = 0.0f;
    enemy.hasLastKnownPos = false;
}

void PromoteEnemyToElite(Enemy &enemy)
{
    if (enemy.type == EnemyType::Boss || enemy.isElite)
        return;

    enemy.isElite = true;
    enemy.maxHealth *= 1.80f;
    enemy.health = enemy.maxHealth;
    enemy.height *= 1.15f;
    enemy.radius *= 1.08f;
    enemy.speed *= 1.10f;
}

void PromoteEnemyToMiniBoss(Enemy &enemy, int zoneIndex)
{
    if (enemy.type == EnemyType::Boss)
        return;

    enemy.isElite = true;
    enemy.isMiniBoss = true;
    enemy.miniBossId = std::max(1, std::min(3, zoneIndex + 1));
    if (enemy.miniBossId == 1)
    {
        // Zone I: Vaelor, Crypt Executioner
        enemy.maxHealth = 420.0f;
        enemy.height = 2.48f;
        enemy.radius = 0.58f;
        enemy.speed = 2.38f;
    }
    else if (enemy.miniBossId == 2)
    {
        // Zone II: Malakor the Tidecaller (3-bolt fan volley high cultist!)
        enemy.maxHealth = 380.0f;
        enemy.height = 2.28f;
        enemy.radius = 0.48f;
        enemy.speed = 3.05f;
        enemy.rangedCooldown = 1.6f;
    }
    else
    {
        // Zone III: Lady Nyx, Ossuary Wraith
        enemy.maxHealth = 440.0f;
        enemy.height = 2.35f;
        enemy.radius = 0.50f;
        enemy.speed = 3.65f;
    }
    enemy.health = enemy.maxHealth;
}

void ApplyBurnToEnemy(Enemy &enemy, float duration)
{
    if (enemy.state == EnemyState::Dead)
        return;
    enemy.burnTimer = fmaxf(enemy.burnTimer, duration);
}

void ApplyEnemyNgPlusScaling(Enemy &enemy, int ngPlusLevel)
{
    if (ngPlusLevel <= 0)
        return;
    float hpMult = 1.0f + static_cast<float>(ngPlusLevel) * 0.55f;
    enemy.maxHealth *= hpMult;
    enemy.health = enemy.maxHealth;
}

void DropEnemyLoot(std::vector<Pickup> &pickups, const Enemy &enemy, int ngPlusLevel)
{
    const EnemyDef &def = GetEnemyDef(enemy.type);
    const float goldNgMult = 1.0f + static_cast<float>(std::max(0, ngPlusLevel)) * 0.45f;
    static constexpr Vector3 OFFSETS[3] = {
        {0.0f, 0.0f, 0.0f},
        {0.34f, 0.0f, 0.12f},
        {-0.28f, 0.0f, 0.24f}};

    for (size_t i = 0; i < def.drops.size(); ++i)
    {
        if (def.drops[i].amount > 0)
        {
            int amt = def.drops[i].amount;
            if (def.drops[i].type == ItemType::Gold)
            {
                float scaled = static_cast<float>(amt) * goldNgMult * (enemy.isElite ? 3.0f : 1.0f);
                amt = static_cast<int>(roundf(scaled));
            }
            Vector3 dropPos = {enemy.position.x + OFFSETS[i].x, 0.0f, enemy.position.z + OFFSETS[i].z};
            SpawnPickup(pickups, def.drops[i].type, dropPos, amt);
        }
    }

    if (enemy.isElite)
    {
        // Elite Champions & Mini-Bosses yield a hefty Gold bounty + Flask
        int eliteGold = static_cast<int>(roundf((enemy.isMiniBoss ? 120.0f : 45.0f) * goldNgMult));
        SpawnPickup(pickups, ItemType::Gold, {enemy.position.x, 0.0f, enemy.position.z}, eliteGold);
        SpawnPickup(pickups, ItemType::HealthPotion, {enemy.position.x - 0.36f, 0.0f, enemy.position.z - 0.24f}, 1);
        if (enemy.isMiniBoss)
            SpawnPickup(pickups, ItemType::ManaPotion, {enemy.position.x + 0.36f, 0.0f, enemy.position.z + 0.22f}, 1);
    }
}

AABB GetEnemyAABB(const Enemy &enemy)
{
    return {
        {enemy.position.x - enemy.radius, enemy.position.y, enemy.position.z - enemy.radius},
        {enemy.position.x + enemy.radius, enemy.position.y + enemy.height, enemy.position.z + enemy.radius}};
}

void StaggerEnemy(Enemy &enemy, float duration, Vector3 attackerPos, float knockbackForce)
{
    if (enemy.state == EnemyState::Dead)
        return;

    enemy.isGuarding = false;
    enemy.guardTimer = 0.0f;
    enemy.lungeTimer = 0.0f;
    enemy.staggerTimer = fmaxf(enemy.staggerTimer, duration);
    enemy.attackCooldown = fmaxf(enemy.attackCooldown, duration);
    enemy.attackSwinging = false;
    enemy.attackHitApplied = false;
    SetEnemyState(enemy, EnemyState::Idle);

    Vector3 flatDir = {enemy.position.x - attackerPos.x, 0.0f, enemy.position.z - attackerPos.z};
    if (Vector3LengthSqr(flatDir) > 0.0001f)
    {
        flatDir = Vector3Normalize(flatDir);
        enemy.velocity = Vector3Scale(flatDir, knockbackForce);
    }
}

bool DamageEnemy(Enemy &enemy, float damage, int attackId, Vector3 attackerPos, float knockbackForce,
                 bool inFirelight, bool isFireDamage, float *outActualDamage,
                 bool isHeavyOrGuardBreak, bool *outGuarded, bool *outGuardBroken)
{
    if (outGuarded != nullptr)
        *outGuarded = false;
    if (outGuardBroken != nullptr)
        *outGuardBroken = false;

    // Ignore already dead enemies and prevent multiple hits from the same swing
    if (enemy.state == EnemyState::Dead || (attackId >= 0 && enemy.lastAttackId == attackId))
        return false;

    // ShadowWraith has Shadow Shroud outside firelight unless burned by firelight / fire magic
    if (enemy.type == EnemyType::ShadowWraith)
    {
        if (inFirelight || isFireDamage)
            damage *= 1.40f;
        else
            damage *= 0.40f;
    }

    // Cursed Guard Shield Stance: deflects light slashes; breaks on Heavy/Thrust/Fire/Staggered strikes!
    bool wasGuarded = false;
    if (enemy.type == EnemyType::CursedGuard && enemy.isGuarding)
    {
        if (isHeavyOrGuardBreak || isFireDamage || enemy.staggerTimer > 0.0f)
        {
            enemy.isGuarding = false;
            enemy.guardTimer = 0.0f;
            enemy.staggerTimer = fmaxf(enemy.staggerTimer, 1.05f);
            enemy.attackCooldown = fmaxf(enemy.attackCooldown, 1.05f);
            damage *= 1.25f;
            if (outGuardBroken != nullptr)
                *outGuardBroken = true;
        }
        else
        {
            damage *= 0.25f;
            wasGuarded = true;
            if (outGuarded != nullptr)
                *outGuarded = true;
        }
    }

    // Bonus riposte damage against staggered enemies (rewards skill-based Parrying!)
    if (enemy.staggerTimer > 0.0f && (outGuardBroken == nullptr || !*outGuardBroken))
    {
        damage *= 2.0f;
        enemy.staggerTimer = 0.0f;
    }

    if (outActualDamage != nullptr)
        *outActualDamage = damage;

    if (attackId >= 0)
        enemy.lastAttackId = attackId;
    enemy.health -= damage;
    enemy.hitFlashTimer = wasGuarded ? 0.06f : 0.15f;

    // Boss & Elites have higher knockback resistance; blocking Cursed Guards barely budge on light hits
    float kbScale = (enemy.type == EnemyType::Boss) ? 0.35f : (enemy.isElite ? 0.65f : 1.0f);
    if (wasGuarded)
        kbScale *= 0.25f;
    Vector3 flatDir = {enemy.position.x - attackerPos.x, 0.0f, enemy.position.z - attackerPos.z};
    if (Vector3LengthSqr(flatDir) > 0.0001f)
    {
        flatDir = Vector3Normalize(flatDir);
        enemy.velocity = Vector3Scale(flatDir, knockbackForce * kbScale);
    }

    if (enemy.health <= 0.0f)
    {
        enemy.health = 0.0f;
        enemy.isGuarding = false;
        SetEnemyState(enemy, EnemyState::Dead);
        enemy.deathTimer = 1.2f;
    }
    else if (enemy.state == EnemyState::Idle)
    {
        EnterChaseState(enemy, attackerPos);
    }

    return true;
}

static Vector3 ComputeSeparation(const Enemy &self, const std::vector<Enemy> &enemies)
{
    Vector3 push = {0.0f, 0.0f, 0.0f};
    const float minSep = self.radius * 2.2f;

    for (const auto &other : enemies)
    {
        if (&self == &other || other.state == EnemyState::Dead)
            continue;

        Vector3 diff = {self.position.x - other.position.x, 0.0f, self.position.z - other.position.z};
        float distSq = diff.x * diff.x + diff.z * diff.z;
        if (distSq > 0.0001f && distSq < minSep * minSep)
        {
            float dist = sqrtf(distSq);
            float strength = (minSep - dist) / minSep;
            push.x += (diff.x / dist) * strength;
            push.z += (diff.z / dist) * strength;
        }
    }
    return push;
}

static void TranslateEnemyWithCollision(Enemy &enemy, Vector3 delta, const CollisionList &obstacles)
{
    auto collides = [&]() -> bool
    {
        AABB box = GetEnemyAABB(enemy);
        box.min.y += 0.04f; // ignore flush floor contact when walking across 2nd-floor slabs/stairs
        return CheckWorldCollision(box, obstacles);
    };

    enemy.position.x += delta.x;
    if (collides())
        enemy.position.x -= delta.x;

    enemy.position.z += delta.z;
    if (collides())
        enemy.position.z -= delta.z;
}

static void MoveEnemyWithCollision(Enemy &enemy, Vector3 moveVel, float dt, const CollisionList &obstacles)
{
    TranslateEnemyWithCollision(enemy, Vector3Scale(moveVel, dt), obstacles);
}

bool HasLineOfSight(Vector3 from, Vector3 to, const CollisionList &obstacles)
{
    Vector3 start = {from.x, from.y + 1.0f, from.z};
    Vector3 end = {to.x, to.y + 1.0f, to.z};
    Vector3 diff = Vector3Subtract(end, start);
    float dist = Vector3Length(diff);
    if (dist < 0.001f)
        return true;

    Ray ray = {start, Vector3Scale(diff, 1.0f / dist)};
    RayCollision wallHit = RaycastWorld(ray, dist, obstacles);
    return !wallHit.hit;
}

static bool GetChaseTarget(Enemy &enemy, Vector3 playerPos, float dist, float dt,
                           const CollisionList &obstacles, const NavGrid &navGrid, Vector3 &outTarget)
{
    bool canSee = (dist <= LOSE_RADIUS) && HasLineOfSight(enemy.position, playerPos, obstacles);
    if (canSee)
    {
        enemy.lastKnownPlayerPos = playerPos;
        enemy.hasLastKnownPos = true;
        enemy.forgetTimer = 0.0f;
        enemy.path.clear();
        enemy.pathIndex = 0;
        outTarget = playerPos;
        return true;
    }

    enemy.forgetTimer += dt;
    if (enemy.forgetTimer >= FORGET_TIME || !enemy.hasLastKnownPos)
    {
        enemy.path.clear();
        enemy.pathIndex = 0;
        enemy.hasLastKnownPos = false;
        return false;
    }

    enemy.repathTimer -= dt;
    if (enemy.repathTimer <= 0.0f)
    {
        enemy.path = FindPath(navGrid, enemy.position, enemy.lastKnownPlayerPos);
        enemy.pathIndex = 0;
        enemy.repathTimer = REPATH_INTERVAL;
    }

    while (enemy.pathIndex < enemy.path.size())
    {
        Vector3 wp = enemy.path[enemy.pathIndex];
        float dx = wp.x - enemy.position.x;
        float dz = wp.z - enemy.position.z;
        if (dx * dx + dz * dz < 0.16f)
            enemy.pathIndex++;
        else
            break;
    }

    if (enemy.pathIndex < enemy.path.size())
    {
        outTarget = enemy.path[enemy.pathIndex];
        return true;
    }

    float remX = enemy.lastKnownPlayerPos.x - enemy.position.x;
    float remZ = enemy.lastKnownPlayerPos.z - enemy.position.z;
    if (remX * remX + remZ * remZ < 0.36f)
    {
        enemy.hasLastKnownPos = false;
        return false;
    }

    outTarget = enemy.lastKnownPlayerPos;
    return true;
}

static void UpdateFacingHysteresis(Enemy &enemy, Vector3 viewerPos, const EnemyDef &def)
{
    (void)def;
    if ((enemy.state == EnemyState::Attack && !enemy.isStrafing) ||
        enemy.state == EnemyState::Dead ||
        enemy.hitFlashTimer > 0.0f || enemy.staggerTimer > 0.0f)
    {
        enemy.facingView = 0;
        enemy.candidateFacingView = 0;
        enemy.facingStreak = 0;
        return;
    }

    Vector3 toViewer = {viewerPos.x - enemy.position.x, 0.0f, viewerPos.z - enemy.position.z};
    if (Vector3LengthSqr(toViewer) < 0.0001f)
        return;
    toViewer = Vector3Normalize(toViewer);

    Vector3 face = {enemy.facingDir.x, 0.0f, enemy.facingDir.z};
    if (Vector3LengthSqr(face) < 0.0001f)
        face = {0.0f, 0.0f, 1.0f};
    else
        face = Vector3Normalize(face);

    // Screen-right perpendicular to line from viewer to enemy
    Vector3 screenRight = {toViewer.z, 0.0f, -toViewer.x};
    float fwdDot = face.x * toViewer.x + face.z * toViewer.z;
    float rightDot = face.x * screenRight.x + face.z * screenRight.z;

    // 6-sector directional mapping so every sprite sheet rotates smoothly in 360 deg:
    // 0=FrontRight, 1=FrontLeft, 2=SideRight, 3=SideLeft, 4=BackRight, 5=BackLeft
    int desired = enemy.facingView;
    if (fwdDot < -0.45f)
    {
        if (rightDot < -0.20f)
            desired = 5;
        else if (rightDot > 0.20f)
            desired = 4;
        else
            desired = (enemy.facingView == 5) ? 5 : 4;
    }
    else if (fwdDot <= 0.48f)
    {
        desired = (rightDot >= 0.0f) ? 2 : 3;
    }
    else
    {
        if (rightDot < -0.28f)
            desired = 1;
        else if (rightDot > 0.28f)
            desired = 0;
        else
            desired = (enemy.facingView == 1) ? 1 : 0;
    }

    if (desired == enemy.facingView)
    {
        enemy.candidateFacingView = desired;
        enemy.facingStreak = 0;
    }
    else
    {
        if (desired == enemy.candidateFacingView)
            enemy.facingStreak++;
        else
        {
            enemy.candidateFacingView = desired;
            enemy.facingStreak = 1;
        }

        if (enemy.facingStreak >= FACING_HYSTERESIS_FRAMES)
        {
            enemy.facingView = desired;
            enemy.facingStreak = 0;
        }
    }
}

static bool TryPickPatrolPoint(const Enemy &enemy, const CollisionList &obstacles, Vector3 &outPoint)
{
    for (int attempt = 0; attempt < 6; ++attempt)
    {
        float angle = static_cast<float>(GetRandomValue(0, 359)) * DEG2RAD;
        float dist = 1.8f + static_cast<float>(GetRandomValue(0, 260)) * 0.01f;
        Vector3 cand = {
            enemy.spawnPos.x + cosf(angle) * dist,
            enemy.spawnPos.y,
            enemy.spawnPos.z + sinf(angle) * dist};

        AABB probeBox = {
            {cand.x - enemy.radius * 1.15f, cand.y, cand.z - enemy.radius * 1.15f},
            {cand.x + enemy.radius * 1.15f, cand.y + enemy.height, cand.z + enemy.radius * 1.15f}};

        if (!CheckWorldCollision(probeBox, obstacles) &&
            HasLineOfSight(enemy.position, cand, obstacles))
        {
            outPoint = cand;
            return true;
        }
    }
    return false;
}

EnemyUpdateResult UpdateEnemies(std::vector<Enemy> &enemies, Player &player, float dt,
                                const CollisionList &obstacles, const NavGrid &navGrid,
                                bool isNight, int ngPlusLevel,
                                const std::vector<FireLight> *fireLights)
{
    EnemyUpdateResult result{};
    const Vector3 playerPos = player.position;
    const float baseDetectRadius = isNight ? (DETECT_RADIUS + 4.5f) : DETECT_RADIUS;
    const float baseSpeedMult = isNight ? 1.18f : 1.0f;
    const float ngDamageMult = 1.0f + static_cast<float>(std::max(0, ngPlusLevel)) * 0.30f;
    std::vector<Enemy> pendingSpawns;

    auto isInFirelight = [&](Vector3 pos) -> bool
    {
        if (fireLights == nullptr)
            return false;
        for (const auto &fl : *fireLights)
        {
            float dx = fl.position.x - pos.x;
            float dz = fl.position.z - pos.z;
            if (dx * dx + dz * dz <= fl.radius * fl.radius)
                return true;
        }
        return false;
    };

    for (size_t enemyIdx = 0; enemyIdx < enemies.size(); ++enemyIdx)
    {
        Enemy &enemy = enemies[enemyIdx];
        const EnemyDef &def = GetEnemyDef(enemy.type);
        const bool isBoss = (enemy.type == EnemyType::Boss);
        const float detectRadius = isBoss ? 22.0f : baseDetectRadius;
        float speedMult = baseSpeedMult;
        if (isBoss && enemy.bossPhase >= 2)
            speedMult *= 1.28f;

        if (enemy.hitFlashTimer > 0.0f)
            enemy.hitFlashTimer -= dt;
        if (enemy.staggerTimer > 0.0f)
            enemy.staggerTimer = fmaxf(0.0f, enemy.staggerTimer - dt);
        if (enemy.attackCooldown > 0.0f)
            enemy.attackCooldown -= dt;
        if (enemy.rangedCooldown > 0.0f)
            enemy.rangedCooldown -= dt;
        if (enemy.specialCooldown > 0.0f)
            enemy.specialCooldown = fmaxf(0.0f, enemy.specialCooldown - dt);
        if (enemy.guardTimer > 0.0f)
        {
            enemy.guardTimer = fmaxf(0.0f, enemy.guardTimer - dt);
            if (enemy.guardTimer <= 0.0f)
                enemy.isGuarding = false;
        }
        if (enemy.lungeTimer > 0.0f)
            enemy.lungeTimer = fmaxf(0.0f, enemy.lungeTimer - dt);

        // Burn DoT (from Cinder Cleave, Ember Nova, Fireball, Oil Barrels, Ash-Step Ring, or Lava!)
        if (enemy.state != EnemyState::Dead && enemy.burnTimer > 0.0f)
        {
            enemy.burnTimer = fmaxf(0.0f, enemy.burnTimer - dt);
            enemy.burnTickAccum += dt;
            if (enemy.burnTickAccum >= 0.45f)
            {
                enemy.burnTickAccum -= 0.45f;
                float burnTickDmg = 5.5f;
                if (enemy.type == EnemyType::ShadowWraith)
                    burnTickDmg *= 1.4f;
                enemy.health -= burnTickDmg;
                enemy.hitFlashTimer = fmaxf(enemy.hitFlashTimer, 0.05f);
                if (enemy.health <= 0.0f)
                {
                    enemy.health = 0.0f;
                    enemy.isGuarding = false;
                    SetEnemyState(enemy, EnemyState::Dead);
                    enemy.deathTimer = 1.2f;
                    result.burnKilled = true;
                    result.burnKillPos = enemy.position;
                    if (enemy.isMiniBoss)
                    {
                        result.miniBossDefeated = true;
                        result.defeatedMiniBossId = enemy.miniBossId;
                    }
                }
            }
        }

        // Boss Phase 2 transition at 50% HP: enraged + summon 2 Shadow Wraith reinforcements
        if (isBoss && enemy.state != EnemyState::Dead && enemy.bossPhase == 1 &&
            enemy.health <= enemy.maxHealth * 0.5f)
        {
            enemy.bossPhase = 2;
            enemy.rangedCooldown = 1.4f;
            result.bossPhaseTriggered = true;
            result.eventPos = enemy.position;

            static constexpr Vector3 SUMMON_OFFSETS[2] = {{-2.6f, 0.0f, 1.4f}, {2.6f, 0.0f, 1.4f}};
            for (const auto &off : SUMMON_OFFSETS)
            {
                Enemy minion;
                InitEnemy(minion, Vector3Add(enemy.position, off), EnemyType::ShadowWraith);
                if (ngPlusLevel > 0)
                    ApplyEnemyNgPlusScaling(minion, ngPlusLevel);
                if (!CheckWorldCollision(GetEnemyAABB(minion), obstacles))
                {
                    EnterChaseState(minion, playerPos);
                    pendingSpawns.push_back(minion);
                }
            }
        }

        if (enemy.staggerTimer <= 0.0f)
            UpdateEnemyAnimation(enemy, dt);

        // Apply and damp knockback velocity with wall collision
        if (Vector3LengthSqr(enemy.velocity) > 0.001f)
        {
            MoveEnemyWithCollision(enemy, enemy.velocity, dt, obstacles);
            enemy.velocity = Vector3Lerp(enemy.velocity, {0.0f, 0.0f, 0.0f}, Clamp(dt * 10.0f, 0.0f, 1.0f));
        }
        else
        {
            enemy.velocity = {0.0f, 0.0f, 0.0f};
        }

        if (enemy.state == EnemyState::Dead)
        {
            enemy.deathTimer -= dt;
            if (isBoss && enemy.deathTimer <= 0.0f)
                result.bossDefeated = true;
            continue;
        }

        // Brief stagger pause while reeling from hit flash or parry stagger
        if (enemy.hitFlashTimer > 0.0f || enemy.staggerTimer > 0.0f)
        {
            UpdateFacingHysteresis(enemy, playerPos, def);
            continue;
        }

        Vector3 toPlayer = {playerPos.x - enemy.position.x, 0.0f, playerPos.z - enemy.position.z};
        float dist = Vector3Length(toPlayer);

        // Open-world CPU optimization: sleep distant Idle non-boss enemies beyond 34m
        if (!isBoss && enemy.state == EnemyState::Idle && dist > 34.0f)
            continue;

        // Keep minimum spacing from the player camera without pushing into walls
        float minSep = isBoss ? 1.35f : MIN_PLAYER_SEPARATION;
        if (dist < minSep)
        {
            Vector3 awayDir = (dist > 0.001f) ? Vector3Scale(toPlayer, -1.0f / dist) : Vector3{0.0f, 0.0f, 1.0f};
            TranslateEnemyWithCollision(enemy, Vector3Scale(awayDir, minSep - dist), obstacles);
            toPlayer = {playerPos.x - enemy.position.x, 0.0f, playerPos.z - enemy.position.z};
            dist = Vector3Length(toPlayer);
        }

        // Boss & Ash Cultist DarkOrb ranged volleys while chasing at mid/long range
        const bool isRangedCaster = isBoss || (enemy.type == EnemyType::AshCultist);
        if (isRangedCaster && enemy.state == EnemyState::Chase && enemy.rangedCooldown <= 0.0f &&
            dist >= (isBoss ? 3.8f : 3.2f) && dist <= (isBoss ? 20.0f : 13.5f) &&
            HasLineOfSight(enemy.position, playerPos, obstacles))
        {
            Vector3 origin = {enemy.position.x, enemy.position.y + enemy.height * 0.65f, enemy.position.z};
            Vector3 target = {playerPos.x, playerPos.y + 1.22f, playerPos.z};
            Vector3 baseDir = Vector3Normalize(Vector3Subtract(target, origin));
            enemy.facingDir = Vector3Normalize({toPlayer.x, 0.0f, toPlayer.z});

            if ((isBoss && enemy.bossPhase >= 2) || (enemy.isMiniBoss && enemy.type == EnemyType::AshCultist))
            {
                static constexpr float SPREAD_DEG[3] = {-13.0f, 0.0f, 13.0f};
                for (float deg : SPREAD_DEG)
                {
                    float rad = deg * DEG2RAD;
                    float cs = cosf(rad);
                    float sn = sinf(rad);
                    Vector3 d = {baseDir.x * cs - baseDir.z * sn, baseDir.y, baseDir.x * sn + baseDir.z * cs};
                    result.shots.push_back({origin, Vector3Normalize(d), 15.0f * ngDamageMult});
                }
                enemy.rangedCooldown = isBoss ? 2.7f : 2.9f;
            }
            else
            {
                float boltDmg = (enemy.type == EnemyType::AshCultist) ? 16.0f : 14.0f;
                result.shots.push_back({origin, baseDir, boltDmg * ngDamageMult});
                enemy.rangedCooldown = (enemy.type == EnemyType::AshCultist) ? 2.35f : 3.3f;
            }
        }

        switch (enemy.state)
        {
        case EnemyState::Idle:
            if (dist <= detectRadius && HasLineOfSight(enemy.position, playerPos, obstacles))
            {
                EnterChaseState(enemy, playerPos);
                if (!isBoss)
                {
                    result.enemyAggroed = true;
                    result.aggroPos = enemy.position;
                }
                break;
            }

            // Living ambient patrol around spawn point for non-Boss enemies
            if (!isBoss)
            {
                if (!enemy.hasPatrolTarget)
                {
                    enemy.isPatrolling = false;
                    enemy.patrolWaitTimer -= dt;
                    if (enemy.patrolWaitTimer <= 0.0f)
                    {
                        Vector3 nextPt{};
                        if (TryPickPatrolPoint(enemy, obstacles, nextPt))
                        {
                            enemy.patrolTarget = nextPt;
                            enemy.hasPatrolTarget = true;
                            enemy.isPatrolling = true;
                            enemy.patrolMoveTimer = 0.0f;
                            enemy.animFrame = 0;
                            enemy.animFrameCount = 4;
                            enemy.animTimer = 0.0f;
                            enemy.animSpeed = 0.24f;
                            enemy.animLoop = true;
                        }
                        else
                        {
                            enemy.patrolWaitTimer = 2.0f + static_cast<float>(GetRandomValue(0, 160)) * 0.01f;
                        }
                    }
                }
                else
                {
                    enemy.patrolMoveTimer += dt;
                    Vector3 toPt = {enemy.patrolTarget.x - enemy.position.x, 0.0f, enemy.patrolTarget.z - enemy.position.z};
                    float ptDist = Vector3Length(toPt);
                    if (ptDist < 0.35f || enemy.patrolMoveTimer > 6.0f)
                    {
                        enemy.hasPatrolTarget = false;
                        enemy.isPatrolling = false;
                        enemy.patrolWaitTimer = 2.2f + static_cast<float>(GetRandomValue(0, 220)) * 0.01f;
                        enemy.animFrame = 0;
                        enemy.animFrameCount = 1;
                        enemy.animTimer = 0.0f;
                    }
                    else
                    {
                        Vector3 dir = Vector3Scale(toPt, 1.0f / ptDist);
                        Vector3 sep = ComputeSeparation(enemy, enemies);
                        Vector3 moveDir = Vector3Add(dir, Vector3Scale(sep, 0.6f));
                        if (Vector3LengthSqr(moveDir) > 0.001f)
                        {
                            moveDir = Vector3Normalize(moveDir);
                            enemy.facingDir = moveDir;
                        }

                        Vector3 prevPos = enemy.position;
                        MoveEnemyWithCollision(enemy, Vector3Scale(moveDir, enemy.speed * 0.42f), dt, obstacles);
                        float movedSq = Vector3DistanceSqr(prevPos, enemy.position);
                        if (dt > 0.001f && movedSq < 0.00002f)
                        {
                            // Blocked by a door or obstacle -> pause and pick a new point later
                            enemy.hasPatrolTarget = false;
                            enemy.isPatrolling = false;
                            enemy.patrolWaitTimer = 1.2f;
                            enemy.animFrame = 0;
                            enemy.animFrameCount = 1;
                        }
                    }
                }
            }
            break;

        case EnemyState::Chase:
        {
            enemy.isStrafing = false;
            if (dist <= def.attackRange && HasLineOfSight(enemy.position, playerPos, obstacles))
            {
                SetEnemyState(enemy, EnemyState::Attack);
                break;
            }

            Vector3 targetPos{};
            if (!GetChaseTarget(enemy, playerPos, dist, dt, obstacles, navGrid, targetPos))
            {
                SetEnemyState(enemy, EnemyState::Idle);
                break;
            }

            // Rapid tactical feints & side-switching so enemies cut unpredictably toward the player
            enemy.strafeSwitchTimer -= dt;
            if (enemy.strafeSwitchTimer <= 0.0f)
            {
                enemy.strafeSign = -enemy.strafeSign;
                enemy.strafeSwitchTimer = 1.0f + static_cast<float>(GetRandomValue(0, 110)) * 0.01f;
            }

            Vector3 toTarget = {targetPos.x - enemy.position.x, 0.0f, targetPos.z - enemy.position.z};
            float targetDist = Vector3Length(toTarget);
            Vector3 dir = (targetDist > 0.001f) ? Vector3Scale(toTarget, 1.0f / targetDist) : Vector3{0.0f, 0.0f, 0.0f};

            // Signature Ability 1: Shadow Wraith Shadow Blink (flanks player when outside Brazier firelight!)
            if (enemy.type == EnemyType::ShadowWraith && enemy.specialCooldown <= 0.0f &&
                dist >= 3.6f && dist <= 8.8f && HasLineOfSight(enemy.position, playerPos, obstacles) &&
                !isInFirelight(enemy.position))
            {
                Vector3 toP = (dist > 0.001f) ? Vector3Scale(toPlayer, 1.0f / dist) : Vector3{0.0f, 0.0f, 1.0f};
                Vector3 side = {-toP.z * enemy.strafeSign, 0.0f, toP.x * enemy.strafeSign};
                Vector3 blinkCand = {
                    playerPos.x + side.x * 2.55f - toP.x * 1.15f,
                    enemy.position.y,
                    playerPos.z + side.z * 2.55f - toP.z * 1.15f};
                AABB blinkBox = {
                    {blinkCand.x - enemy.radius * 1.1f, blinkCand.y, blinkCand.z - enemy.radius * 1.1f},
                    {blinkCand.x + enemy.radius * 1.1f, blinkCand.y + enemy.height, blinkCand.z + enemy.radius * 1.1f}};
                if (!CheckWorldCollision(blinkBox, obstacles) && HasLineOfSight(blinkCand, playerPos, obstacles))
                {
                    result.wraithBlinked = true;
                    result.blinkFrom = enemy.position;
                    result.blinkTo = blinkCand;
                    enemy.position = blinkCand;
                    enemy.facingDir = Vector3Normalize({playerPos.x - blinkCand.x, 0.0f, playerPos.z - blinkCand.z});
                    enemy.specialCooldown = 5.4f;
                    enemy.strafeSign = -enemy.strafeSign;
                    break;
                }
                enemy.specialCooldown = 1.2f;
            }

            // Signature Ability 2: Goblin Feral Lunge & Crypt Brute Bull Charge!
            if ((enemy.type == EnemyType::Goblin || enemy.type == EnemyType::CryptBrute) &&
                enemy.lungeTimer <= 0.0f && enemy.specialCooldown <= 0.0f &&
                dist >= 3.0f && dist <= 6.8f && HasLineOfSight(enemy.position, playerPos, obstacles))
            {
                enemy.lungeDir = (dist > 0.001f) ? Vector3Scale(toPlayer, 1.0f / dist) : dir;
                enemy.lungeTimer = (enemy.type == EnemyType::CryptBrute) ? 0.42f : 0.36f;
                enemy.specialCooldown = (enemy.type == EnemyType::CryptBrute) ? 5.2f : 4.2f;
            }

            // Signature Ability 4: Ash Cultist Kiting & Ranged Strafe (keeps spellcasting distance!)
            if (enemy.type == EnemyType::AshCultist && HasLineOfSight(enemy.position, playerPos, obstacles) &&
                dist >= 2.2f && dist <= 10.5f)
            {
                Vector3 toP = (dist > 0.001f) ? Vector3Scale(toPlayer, 1.0f / dist) : Vector3{0.0f, 0.0f, 1.0f};
                Vector3 perp = {-toP.z * enemy.strafeSign, 0.0f, toP.x * enemy.strafeSign};
                float radial = (dist < 5.0f) ? -0.78f : ((dist > 8.6f) ? 0.45f : 0.0f);
                Vector3 kiteDir = Vector3Add(Vector3Scale(perp, 0.85f), Vector3Scale(toP, radial));
                Vector3 sep = ComputeSeparation(enemy, enemies);
                kiteDir = Vector3Add(kiteDir, Vector3Scale(sep, 0.9f));
                if (Vector3LengthSqr(kiteDir) > 0.001f)
                {
                    kiteDir = Vector3Normalize(kiteDir);
                    enemy.facingDir = toP;
                    Vector3 prevPos = enemy.position;
                    MoveEnemyWithCollision(enemy, Vector3Scale(kiteDir, enemy.speed * speedMult * 0.88f), dt, obstacles);
                    if (dt > 0.001f && Vector3DistanceSqr(prevPos, enemy.position) < 0.00004f)
                        enemy.strafeSign = -enemy.strafeSign;
                }
                break;
            }

            if (enemy.lungeTimer > 0.0f)
            {
                enemy.facingDir = enemy.lungeDir;
                MoveEnemyWithCollision(enemy, Vector3Scale(enemy.lungeDir, enemy.speed * speedMult * 1.85f), dt, obstacles);
                break;
            }

            // Strong multi-directional flanking + pincer separation when approaching the player
            Vector3 flank = {0.0f, 0.0f, 0.0f};
            float lungeBoost = 1.0f;
            if (dist > def.attackRange * 1.05f && dist < 10.5f &&
                HasLineOfSight(enemy.position, playerPos, obstacles))
            {
                Vector3 perp = {-dir.z * enemy.strafeSign, 0.0f, dir.x * enemy.strafeSign};
                float flankWeight = 0.56f;
                if (enemy.type == EnemyType::Goblin || enemy.type == EnemyType::ShadowWraith)
                    flankWeight = 0.78f;
                else if (isBoss)
                    flankWeight = (enemy.bossPhase >= 2) ? 0.45f : 0.28f;

                // Tighten into a sharp diagonal lunge cut-in right before strike range
                if (dist < def.attackRange * 1.65f)
                {
                    flankWeight *= 0.55f;
                    lungeBoost = 1.14f;
                }
                flank = Vector3Scale(perp, flankWeight);
            }

            Vector3 sep = ComputeSeparation(enemy, enemies);
            Vector3 moveDir = Vector3Add(Vector3Add(dir, flank), Vector3Scale(sep, 1.15f));
            if (Vector3LengthSqr(moveDir) > 0.001f)
            {
                moveDir = Vector3Normalize(moveDir);
                // Keep enemy visually facing forward/sideways toward target rather than turning its back from ally push
                Vector3 visualFace = Vector3Add(Vector3Scale(dir, 0.70f), Vector3Scale(flank, 0.90f));
                if (Vector3LengthSqr(visualFace) > 0.001f)
                    enemy.facingDir = Vector3Normalize(visualFace);
                else
                    enemy.facingDir = moveDir;
            }

            Vector3 prevPos = enemy.position;
            MoveEnemyWithCollision(enemy, Vector3Scale(moveDir, enemy.speed * speedMult * lungeBoost), dt, obstacles);
            // If wall blocks current flank angle, immediately mirror to curve around from the opposite side
            if (dt > 0.001f && Vector3DistanceSqr(prevPos, enemy.position) < 0.00004f)
            {
                enemy.strafeSign = -enemy.strafeSign;
                enemy.strafeSwitchTimer = 0.9f;
            }
            break;
        }

        case EnemyState::Attack:
            if (!enemy.attackSwinging)
            {
                if (dist > def.attackRange + 0.55f || !HasLineOfSight(enemy.position, playerPos, obstacles))
                {
                    enemy.isStrafing = false;
                    enemy.isGuarding = false;
                    enemy.guardTimer = 0.0f;
                    EnterChaseState(enemy, playerPos);
                    break;
                }

                // Signature Ability 3: Cursed Guard Shield Stance (blocks light slashes; break with Thrust/Axe/Fire!)
                if (enemy.type == EnemyType::CursedGuard && !enemy.isGuarding &&
                    enemy.specialCooldown <= 0.0f && enemy.attackCooldown > 0.35f)
                {
                    enemy.isGuarding = true;
                    enemy.guardTimer = 1.65f;
                    enemy.specialCooldown = 4.5f;
                    enemy.isStrafing = false;
                }

                if (enemy.isGuarding)
                {
                    enemy.isStrafing = false;
                    if (dist > 0.001f)
                        enemy.facingDir = Vector3Scale(toPlayer, 1.0f / dist);
                }
                else if (enemy.attackCooldown <= 0.0f)
                {
                    // Plant feet facing player and start non-looping swing
                    enemy.isStrafing = false;
                    if (dist > 0.001f)
                        enemy.facingDir = Vector3Scale(toPlayer, 1.0f / dist);
                    enemy.attackSwinging = true;
                    enemy.attackHitApplied = false;
                    enemy.swingCounter++;

                    // Crypt Brute (every 2nd smash), Mini-Bosses (every 3rd), and Boss Phase 2 (every 3rd)
                    // unleash a CRIMSON UNBLOCKABLE strike that forces a Dodge [SPACE]!
                    enemy.currentSwingUnblockable =
                        (enemy.type == EnemyType::CryptBrute && (enemy.swingCounter % 2 == 0)) ||
                        (enemy.isMiniBoss && (enemy.swingCounter % 3 == 0)) ||
                        (isBoss && enemy.bossPhase >= 2 && (enemy.swingCounter % 3 == 0));
                    if (enemy.currentSwingUnblockable)
                    {
                        result.unblockableTelegraph = true;
                        result.eventPos = enemy.position;
                    }

                    const EnemyAnimClip &atkClip = GetAnimClip(enemy.type, EnemyState::Attack);
                    enemy.animFrame = 0;
                    enemy.animFrameCount = static_cast<int>(atkClip.frames.size());
                    enemy.animTimer = 0.0f;
                    // Give unblockable heavy smashes a slightly slower, ultra-readable windup (~0.36s)
                    enemy.animSpeed = enemy.currentSwingUnblockable ? (atkClip.speed * 1.45f) : atkClip.speed;
                    enemy.animLoop = false;
                }
                else if (enemy.attackCooldown > 0.22f && (!isBoss || enemy.bossPhase >= 2))
                {
                    // Fast multi-directional circle-strafe between swings to pressure the player's camera & parry timing
                    if (!enemy.isStrafing)
                    {
                        enemy.isStrafing = true;
                        enemy.animFrame = 0;
                        enemy.animFrameCount = 4;
                        enemy.animTimer = 0.0f;
                        enemy.animSpeed = 0.15f;
                        enemy.animLoop = true;
                    }

                    Vector3 toPlayerDir = (dist > 0.001f) ? Vector3Scale(toPlayer, 1.0f / dist) : Vector3{0.0f, 0.0f, 1.0f};
                    Vector3 tangent = {-toPlayerDir.z * enemy.strafeSign, 0.0f, toPlayerDir.x * enemy.strafeSign};

                    // Nimble Goblins & Wraiths dart wide/back while armored enemies press closely around flanks
                    float desiredDist = (enemy.type == EnemyType::Goblin || enemy.type == EnemyType::ShadowWraith)
                                            ? (def.attackRange * 1.08f)
                                            : (def.attackRange * 0.88f);
                    float radialBias = Clamp((dist - desiredDist) * 1.35f, -0.55f, 0.65f);
                    Vector3 strafeDir = Vector3Add(tangent, Vector3Scale(toPlayerDir, radialBias));
                    Vector3 sep = ComputeSeparation(enemy, enemies);
                    strafeDir = Vector3Add(strafeDir, Vector3Scale(sep, 0.90f));
                    if (Vector3LengthSqr(strafeDir) > 0.001f)
                    {
                        strafeDir = Vector3Normalize(strafeDir);
                        // Face sideways-forward toward the player during circle-strafe (never turn back in melee!)
                        enemy.facingDir = Vector3Normalize(Vector3Add(Vector3Scale(tangent, 0.85f),
                                                                      Vector3Scale(toPlayerDir, 0.35f)));
                        Vector3 prevPos = enemy.position;
                        MoveEnemyWithCollision(enemy, Vector3Scale(strafeDir, enemy.speed * speedMult * 0.82f), dt, obstacles);
                        // If wall blocks strafe, flip orbit direction cleanly
                        if (dt > 0.001f && Vector3DistanceSqr(prevPos, enemy.position) < 0.00003f)
                            enemy.strafeSign = -enemy.strafeSign;
                    }
                }
                else
                {
                    // Last 0.22s before swing: square up facing the player cleanly
                    enemy.isStrafing = false;
                    if (dist > 0.001f)
                        enemy.facingDir = Vector3Scale(toPlayer, 1.0f / dist);
                }
            }
            else
            {
                enemy.isStrafing = false;
                if (dist > 0.001f)
                    enemy.facingDir = Vector3Scale(toPlayer, 1.0f / dist);

                // Strike lands cleanly on animation frame 2 (peak slash impact)
                if (enemy.animFrame >= 2 && !enemy.attackHitApplied)
                {
                    enemy.attackHitApplied = true;
                    if (dist <= def.attackRange + 0.55f && HasLineOfSight(enemy.position, playerPos, obstacles))
                    {
                        float dmgAmount = def.attackDamage * (enemy.isElite ? 1.35f : 1.0f) * ngDamageMult;
                        if (enemy.currentSwingUnblockable)
                            dmgAmount *= 1.25f;
                        DamageResult dmgRes = DamagePlayer(player, dmgAmount, enemy.position, enemy.currentSwingUnblockable);
                        if (dmgRes == DamageResult::Dodged)
                        {
                            result.playerDodged = true;
                            result.attackerIndex = static_cast<int>(enemyIdx);
                            result.eventPos = enemy.position;
                        }
                        else if (dmgRes == DamageResult::Parried)
                        {
                            StaggerEnemy(enemy, 1.4f, playerPos, 9.5f);
                            result.playerParried = true;
                            result.attackerIndex = static_cast<int>(enemyIdx);
                            result.eventPos = enemy.position;
                            break;
                        }
                        else if (dmgRes == DamageResult::Blocked)
                        {
                            result.playerBlocked = true;
                            result.attackerIndex = static_cast<int>(enemyIdx);
                            result.eventPos = enemy.position;
                        }
                        else if (dmgRes == DamageResult::Hit)
                        {
                            result.playerHit = true;
                            result.attackerIndex = static_cast<int>(enemyIdx);
                            result.eventPos = enemy.position;
                        }
                    }
                }

                // Finish non-looping swing and enter recovery/strafe cooldown
                if (enemy.animFrame >= enemy.animFrameCount - 1 && enemy.animTimer >= enemy.animSpeed * 0.85f)
                {
                    enemy.attackSwinging = false;
                    enemy.attackHitApplied = false;
                    enemy.attackCooldown = def.attackCooldown;
                    if (GetRandomValue(0, 1) == 0)
                        enemy.strafeSign = -enemy.strafeSign;
                    enemy.animFrame = 0;
                    enemy.animTimer = 0.0f;
                }
            }
            break;

        case EnemyState::Dead:
            break;
        }

        UpdateFacingHysteresis(enemy, playerPos, def);
    }

    // Remove enemies whose death timer has expired
    enemies.erase(
        std::remove_if(enemies.begin(), enemies.end(),
                       [](const Enemy &e)
                       { return e.state == EnemyState::Dead && e.deathTimer <= 0.0f; }),
        enemies.end());

    for (auto &spawn : pendingSpawns)
        enemies.push_back(spawn);

    return result;
}

void DrawEnemyGroundShadows(const std::vector<Enemy> &enemies, float timeSec,
                            const LightingSystem *lightingSys)
{
    const bool useSoft = (lightingSys != nullptr && lightingSys->shadowTex.id != 0);
    for (const auto &enemy : enemies)
    {
        float alpha = (enemy.state == EnemyState::Dead)
                          ? Clamp(enemy.deathTimer / 0.6f, 0.0f, 1.0f)
                          : 1.0f;
        if (alpha <= 0.02f)
            continue;

        float outerR = enemy.radius * 1.28f;
        float innerR = enemy.radius * 0.82f;
        float baseY = enemy.position.y + 0.005f;
        if (useSoft)
        {
            DrawSoftShadowDecal3D(*lightingSys, enemy.position, outerR * 1.18f, 0.56f * alpha);
        }
        else
        {
            DrawCylinder({enemy.position.x, baseY, enemy.position.z}, outerR, outerR, 0.002f, 16,
                         Fade(BLACK, 0.28f * alpha));
            DrawCylinder({enemy.position.x, baseY + 0.002f, enemy.position.z}, innerR, innerR, 0.002f, 14,
                         Fade(BLACK, 0.44f * alpha));
        }

        // Clear Parry (GOLD) vs Unblockable Smash (CRIMSON) telegraph ring during attack windup!
        if (enemy.state == EnemyState::Attack && enemy.attackSwinging && !enemy.attackHitApplied &&
            enemy.animFrame < 2)
        {
            const EnemyDef &def = GetEnemyDef(enemy.type);
            float windupFrac = Clamp((static_cast<float>(enemy.animFrame) +
                                      (enemy.animSpeed > 0.001f ? enemy.animTimer / enemy.animSpeed : 0.0f)) *
                                         0.5f,
                                     0.0f, 1.0f);
            float maxR = def.attackRange + 0.35f;
            float fillR = Lerp(outerR * 0.85f, maxR, windupFrac);
            if (enemy.currentSwingUnblockable)
            {
                // CRIMSON UNBLOCKABLE: Dodge [SPACE]!
                DrawCylinder({enemy.position.x, baseY + 0.010f, enemy.position.z},
                             fillR, fillR, 0.002f, 24, Fade(Color{245, 24, 34, 255}, 0.32f + 0.28f * windupFrac));
                DrawCylinderWires({enemy.position.x, baseY + 0.016f, enemy.position.z},
                                  maxR, maxR, 0.020f, 24, Fade(Color{255, 70, 50, 255}, 0.96f));
                DrawCylinderWires({enemy.position.x, baseY + 0.022f, enemy.position.z},
                                  maxR * 0.72f, maxR * 0.72f, 0.015f, 20, Fade(Color{255, 190, 140, 255}, 0.85f));
            }
            else
            {
                // GOLD PARRYABLE: Right-Click Parry timing indicator!
                DrawCylinder({enemy.position.x, baseY + 0.009f, enemy.position.z},
                             fillR, fillR, 0.002f, 20, Fade(Color{245, 196, 62, 255}, 0.16f + 0.22f * windupFrac));
                DrawCylinderWires({enemy.position.x, baseY + 0.014f, enemy.position.z},
                                  maxR, maxR, 0.014f, 20, Fade(GOLD, 0.85f));
            }
        }
        // Ash Cultist arcane cast-charge violet-amber ring right before firing DarkOrb
        else if (enemy.type == EnemyType::AshCultist && enemy.state == EnemyState::Chase &&
                 enemy.rangedCooldown > 0.0f && enemy.rangedCooldown <= 0.55f)
        {
            float charge = 1.0f - Clamp(enemy.rangedCooldown / 0.55f, 0.0f, 1.0f);
            float r = Lerp(outerR * 1.4f, outerR * 0.8f, charge);
            DrawCylinderWires({enemy.position.x, baseY + 0.016f, enemy.position.z},
                              r, r, 0.018f, 18, Fade(Color{215, 115, 255, 255}, 0.85f));
        }

        // Burning flame ring beneath ignited enemies!
        if (enemy.burnTimer > 0.0f && enemy.state != EnemyState::Dead)
        {
            float flicker = 0.88f + 0.16f * sinf(timeSec * 18.0f);
            DrawCylinder({enemy.position.x, baseY + 0.012f, enemy.position.z},
                         outerR * 1.05f * flicker, outerR * 0.55f, 0.22f * flicker, 10,
                         Fade(Color{255, 130, 32, 255}, 0.45f));
        }

        // Steel-cyan guard ring beneath shielding Cursed Guard so the stance is unmistakable
        if (enemy.isGuarding && enemy.state != EnemyState::Dead)
        {
            float pulse = 0.92f + 0.08f * sinf(timeSec * 8.0f);
            DrawCylinderWires({enemy.position.x, baseY + 0.02f, enemy.position.z},
                              outerR * 1.25f * pulse, outerR * 1.25f * pulse, 0.02f, 16,
                              Fade(Color{135, 225, 255, 255}, 0.88f));
        }

        // Glowing golden-crimson champion aura ring beneath living Elite enemies
        if (enemy.isElite && enemy.state != EnemyState::Dead)
        {
            float pulse = 0.90f + 0.12f * sinf(timeSec * 4.5f);
            DrawCylinder({enemy.position.x, baseY + 0.004f, enemy.position.z},
                         outerR * 1.32f * pulse, outerR * 1.38f * pulse, 0.002f, 20,
                         Fade(Color{255, 195, 55, 255}, 0.30f));
            DrawCylinderWires({enemy.position.x, baseY + 0.01f, enemy.position.z},
                              outerR * 1.35f * pulse, outerR * 1.35f * pulse, 0.01f, 20,
                              Fade(GOLD, 0.78f));
        }
    }
}

void DrawSingleEnemyBillboard(const Enemy &enemy, const Camera3D &camera,
                              const std::vector<EnemySprite> &sprites, float timeSec,
                              const AtmosphereLighting *lighting,
                              const std::vector<FireLight> *fireLights, float fogDensity)
{
    size_t typeIdx = static_cast<size_t>(enemy.type);

    if (typeIdx >= sprites.size() || sprites[typeIdx].texture.id == 0)
    {
        Vector3 fallbackPos = {enemy.position.x, enemy.position.y + enemy.height * 0.5f, enemy.position.z};
        DrawCube(fallbackPos, enemy.radius * 2.0f, enemy.height, enemy.radius * 2.0f, MAGENTA);
        return;
    }

    const EnemySprite &sprite = sprites[typeIdx];
    const EnemyDef &def = GetEnemyDef(enemy.type);
    const float cellW = (sprite.cellW > 1.0f) ? sprite.cellW : def.frameSize;
    const float cellH = (sprite.cellH > 1.0f) ? sprite.cellH : def.frameSize;
    Rectangle srcRect = {0.0f, 0.0f, cellW, cellH};

    bool isRecoiling = (enemy.state != EnemyState::Dead) &&
                       (enemy.hitFlashTimer > 0.0f || enemy.staggerTimer > 0.0f);
    bool isWalkingVisual = (enemy.state == EnemyState::Chase) ||
                           (enemy.state == EnemyState::Idle && enemy.isPatrolling) ||
                           (enemy.state == EnemyState::Attack && enemy.isStrafing);

    if (isRecoiling)
    {
        // Hit-recoil / parry stagger pose: col 0 (frame #1) of Death row (standing hit-react pose)
        float deathRow = def.has4DirSheet ? 5.0f : 4.0f;
        srcRect = {0.0f * cellW, deathRow * cellH, cellW, cellH};
    }
    else if (enemy.state == EnemyState::Attack && !enemy.isStrafing)
    {
        if (enemy.attackSwinging)
        {
            const EnemyAnimClip &clip = GetAnimClip(enemy.type, EnemyState::Attack);
            int maxFrame = static_cast<int>(clip.frames.size()) - 1;
            int frameIdx = std::max(0, std::min(enemy.animFrame, maxFrame));
            float atkRow = def.has4DirSheet ? 4.0f : 2.0f;
            srcRect = {static_cast<float>(frameIdx) * cellW, atkRow * cellH, cellW, cellH};
        }
        else
        {
            // Combat-ready front stance right before winding up next swing
            srcRect = {0.0f, 0.0f, cellW, cellH};
        }
    }
    else if (enemy.state == EnemyState::Dead)
    {
        const EnemyAnimClip &clip = GetAnimClip(enemy.type, EnemyState::Dead);
        int maxFrame = static_cast<int>(clip.frames.size()) - 1;
        int frameIdx = std::max(0, std::min(enemy.animFrame, maxFrame));
        float deathRow = def.has4DirSheet ? 5.0f : 4.0f;
        srcRect = {static_cast<float>(frameIdx) * cellW, deathRow * cellH, cellW, cellH};
    }
    else
    {
        // 6-direction multi-angle selection for Idle, Patrol, Chase, and Combat Strafe:
        // facingView: 0=FrontRight, 1=FrontLeft, 2=SideRight, 3=SideLeft, 4=BackRight, 5=BackLeft
        // Only mirror SideLeft (3) horizontally — never flip Front/Back views so weapons don't jump hands!
        int frameIdx = isWalkingVisual ? std::max(0, std::min(enemy.animFrame, 3)) : 0;
        bool mirrorX = (enemy.facingView == 3);

        if (def.has4DirSheet)
        {
            if (enemy.facingView == 4 || enemy.facingView == 5)
            {
                // Back view (Right / mirrored Left)
                srcRect = isWalkingVisual
                              ? Rectangle{frameIdx * cellW, 3.0f * cellH, cellW, cellH}
                              : Rectangle{2.0f * cellW, 0.0f, cellW, cellH};
            }
            else if (enemy.facingView == 2 || enemy.facingView == 3)
            {
                // Side profile (Right / mirrored Left)
                srcRect = isWalkingVisual
                              ? Rectangle{frameIdx * cellW, 2.0f * cellH, cellW, cellH}
                              : Rectangle{1.0f * cellW, 0.0f, cellW, cellH};
            }
            else
            {
                // Front view (Right / mirrored Left)
                srcRect = isWalkingVisual
                              ? Rectangle{frameIdx * cellW, 1.0f * cellH, cellW, cellH}
                              : Rectangle{0.0f, 0.0f, cellW, cellH};
            }
            if (mirrorX)
            {
                srcRect.x += srcRect.width;
                srcRect.width = -srcRect.width;
            }
        }
        else
        {
            // Standard 5x5 sheets only have Front (Row 1) & Back (Row 3):
            bool isFacingAway = (enemy.facingView == 4 || enemy.facingView == 5);
            if (isFacingAway)
            {
                int col = isWalkingVisual ? frameIdx : 0;
                srcRect = Rectangle{col * cellW, 3.0f * cellH, cellW, cellH};
            }
            else
            {
                srcRect = isWalkingVisual
                              ? Rectangle{frameIdx * cellW, 1.0f * cellH, cellW, cellH}
                              : Rectangle{0.0f, 0.0f, cellW, cellH};
            }
            if (mirrorX)
            {
                srcRect.x += srcRect.width;
                srcRect.width = -srcRect.width;
            }
        }
    }

    // Preserve sprite aspect ratio and anchor exact opaque boot pixels flush to the -0.01f floor
    float absSrcW = fabsf(srcRect.width);
    float origX = (srcRect.width < 0.0f) ? (srcRect.x + srcRect.width) : srcRect.x;
    int cellCol = std::max(0, std::min(4, static_cast<int>(roundf(origX / cellW))));
    int cellRow = std::max(0, std::min(5, static_cast<int>(roundf(srcRect.y / cellH))));
    float footPadRatio = sprite.cellFootPad[static_cast<size_t>(cellRow)][static_cast<size_t>(cellCol)];

    float worldHeight = enemy.height * (srcRect.height / sprite.baseFrameHeight);
    float worldWidth = worldHeight * (absSrcW / srcRect.height);

    // Subtle downward knee-bend on stride (never lifts boots above the floor!)
    float kneeDip = 0.0f;
    if (isWalkingVisual && !isRecoiling)
    {
        float cycle = (static_cast<float>(enemy.animFrame) +
                       Clamp(enemy.animTimer / fmaxf(enemy.animSpeed, 0.01f), 0.0f, 1.0f)) *
                      (PI * 0.5f);
        kneeDip = fabsf(sinf(cycle)) * 0.018f;
    }

    float floorY = enemy.position.y - 0.01f;
    float drawY = floorY + worldHeight * (0.5f - footPadRatio) - 0.015f - kneeDip;
    Vector3 drawPos = {enemy.position.x, drawY, enemy.position.z};

    // Subtle impact/stagger horizontal shudder so hits feel weighty
    if (isRecoiling)
    {
        Vector3 camFwd = Vector3Normalize(Vector3Subtract(camera.target, camera.position));
        Vector3 camRight = Vector3Normalize(Vector3CrossProduct(camFwd, {0.0f, 1.0f, 0.0f}));
        float amp = (enemy.hitFlashTimer > 0.0f) ? 0.045f : 0.028f;
        float shake = sinf(timeSec * 48.0f) * amp;
        drawPos = Vector3Add(drawPos, Vector3Scale(camRight, shake));
    }

    float fireBoost = 0.0f;
    if (fireLights != nullptr)
    {
        for (const auto &fl : *fireLights)
        {
            float dx = fl.position.x - enemy.position.x;
            float dz = fl.position.z - enemy.position.z;
            float dSq = dx * dx + dz * dz;
            float rSq = fl.radius * fl.radius;
            if (dSq < rSq && fl.radius > 0.001f)
            {
                float atten = 1.0f - sqrtf(dSq) / fl.radius;
                fireBoost += atten * atten;
            }
        }
        fireBoost = Clamp(fireBoost, 0.0f, 1.1f);
    }

    Color baseTint = WHITE;
    if (enemy.type == EnemyType::ShadowWraith)
        baseTint = (fireBoost > 0.12f) ? Color{255, 240, 255, 255} : Color{210, 195, 245, 215};
    else if (enemy.type == EnemyType::Boss)
        baseTint = (enemy.bossPhase >= 2) ? Color{255, 130, 145, 255} : WHITE;
    else if (enemy.isElite)
        baseTint = Color{255, 228, 168, 255};

    Color tint = lighting ? ApplyAmbientLighting(baseTint, *lighting, fireBoost) : baseTint;
    if (lighting && fogDensity > 0.001f)
    {
        float camDist = Vector3Distance(enemy.position, camera.position);
        float fogFactor = 1.0f - expf(-(camDist * fogDensity) * (camDist * fogDensity));
        fogFactor = Clamp(fogFactor * (1.0f - fireBoost * 0.35f), 0.0f, 0.92f);
        tint.r = static_cast<unsigned char>(Lerp(static_cast<float>(tint.r), static_cast<float>(lighting->skyColor.r), fogFactor));
        tint.g = static_cast<unsigned char>(Lerp(static_cast<float>(tint.g), static_cast<float>(lighting->skyColor.g), fogFactor));
        tint.b = static_cast<unsigned char>(Lerp(static_cast<float>(tint.b), static_cast<float>(lighting->skyColor.b), fogFactor));
    }

    if (enemy.state == EnemyState::Dead)
        tint = Fade(tint, Clamp(enemy.deathTimer / 0.6f, 0.0f, 1.0f));
    else if (enemy.hitFlashTimer > 0.0f)
        tint = Color{255, 115, 115, 255};
    else if (enemy.staggerTimer > 0.0f)
        tint = Color{255, 225, 120, 255};
    else if (enemy.isGuarding)
        tint = Color{175, 220, 255, 255}; // Raised steel-shield guard glint
    else if (enemy.state == EnemyState::Attack && enemy.attackSwinging && !enemy.attackHitApplied && enemy.animFrame <= 1)
    {
        if (enemy.currentSwingUnblockable)
            tint = Color{255, 86, 86, 255}; // Vivid CRIMSON unblockable warning flash (Dodge!)
        else
            tint = Color{255, 224, 128, 255}; // Crisp GOLD parryable windup telegraph
    }
    else if (enemy.burnTimer > 0.0f && enemy.state != EnemyState::Dead)
    {
        tint = Color{255, 195, 128, 255}; // Warm burning ember sheen
    }

    DrawBillboardRec(camera, sprite.texture, srcRect, drawPos, {worldWidth, worldHeight}, tint);
}

void DrawEnemies(const std::vector<Enemy> &enemies, const Camera3D &camera,
                 const std::vector<EnemySprite> &sprites, const AtmosphereLighting *lighting,
                 const std::vector<FireLight> *fireLights, float fogDensity, float timeSec)
{
    static std::vector<size_t> order;
    order.resize(enemies.size());
    for (size_t i = 0; i < enemies.size(); ++i)
        order[i] = i;

    std::sort(order.begin(), order.end(), [&](size_t a, size_t b)
              { return Vector3DistanceSqr(enemies[a].position, camera.position) >
                       Vector3DistanceSqr(enemies[b].position, camera.position); });

    for (size_t idx : order)
        DrawSingleEnemyBillboard(enemies[idx], camera, sprites, timeSec, lighting, fireLights, fogDensity);
}
