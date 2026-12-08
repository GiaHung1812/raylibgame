#include "enemy.h"
#include "player.h"
#include <raymath.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <queue>

constexpr float DETECT_RADIUS = 12.5f;
constexpr float LOSE_RADIUS = 17.0f;
constexpr float ATTACK_ENGAGE_DELAY = 0.24f;
constexpr float MIN_PLAYER_SEPARATION = 0.9f;
constexpr float REPATH_INTERVAL = 0.35f;
constexpr float FORGET_TIME = 6.0f;
constexpr int FACING_HYSTERESIS_FRAMES = 4;

static constexpr size_t ENEMY_TYPE_COUNT = static_cast<size_t>(EnemyType::Count);

static const std::array<EnemyDef, ENEMY_TYPE_COUNT> ENEMY_DEFS = {{
    // EnemyType::Skeleton
    {"Skeleton", "assets/sprites/skeletonSheet.png", 200.0f, false, false,
     0.4f, 1.75f, 2.85f, 100.0f, 12.0f, 1.4f, 1.05f,
     {{{ItemType::Key, 1}, {ItemType::Bone, 1}, {ItemType::Gold, 10}}}},
    // EnemyType::Goblin
    {"Goblin", "assets/sprites/goblinSheet.png", 409.6f, true, false,
     0.4f, 1.75f, 3.65f, 80.0f, 8.0f, 1.35f, 0.90f,
     {{{ItemType::HealthPotion, 1}, {ItemType::Fang, 1}, {ItemType::Gold, 5}}}},
    // EnemyType::ShadowWraith (weakened inside Brazier firelight or by Fireballs)
    {"Shadow Wraith", "assets/sprites/skeletonSheet.png", 200.0f, false, false,
     0.42f, 1.90f, 3.95f, 115.0f, 14.0f, 1.55f, 0.95f,
     {{{ItemType::Fuel, 1}, {ItemType::Bone, 2}, {ItemType::Gold, 18}}}},
    // EnemyType::Boss (Warden of the Tide — multi-phase lighthouse boss)
    {"Warden of the Tide", "assets/sprites/skeletonSheet.png", 200.0f, false, false,
     0.65f, 2.65f, 3.05f, 650.0f, 18.0f, 2.2f, 1.05f,
     {{{ItemType::Gold, 100}, {ItemType::HealthPotion, 2}, {ItemType::ManaPotion, 2}}}},
    // EnemyType::CursedGuard (heavy armored 4-direction enemy with glowing red visor eyes)
    {"Cursed Guard", "assets/sprites/guardSheet.png", 200.0f, false, true,
     0.45f, 1.95f, 2.60f, 160.0f, 16.0f, 1.65f, 1.15f,
     {{{ItemType::Key, 1}, {ItemType::Fuel, 1}, {ItemType::Gold, 20}}}},
}};

const EnemyDef &GetEnemyDef(EnemyType type)
{
    size_t idx = static_cast<size_t>(type);
    if (idx >= ENEMY_TYPE_COUNT)
        idx = 0;
    return ENEMY_DEFS[idx];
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

static void ComputeSpriteFootPadding(const Color *pixels, int imgW, int imgH, float cellSize,
                                     std::array<std::array<float, 5>, 6> &outPad)
{
    for (auto &rowArr : outPad)
        rowArr.fill(0.0f);

    if (!pixels || imgW <= 0 || imgH <= 0 || cellSize <= 1.0f)
        return;

    int rows = std::min(6, std::max(1, static_cast<int>(roundf(static_cast<float>(imgH) / cellSize))));
    int cols = std::min(5, std::max(1, static_cast<int>(roundf(static_cast<float>(imgW) / cellSize))));

    for (int r = 0; r < rows; ++r)
    {
        int y0 = static_cast<int>(floorf(static_cast<float>(r) * cellSize));
        int y1 = std::min(imgH - 1, static_cast<int>(floorf(static_cast<float>(r + 1) * cellSize)) - 1);
        int cellH = std::max(1, y1 - y0 + 1);

        for (int c = 0; c < cols; ++c)
        {
            int x0 = static_cast<int>(floorf(static_cast<float>(c) * cellSize));
            int x1 = std::min(imgW - 1, static_cast<int>(floorf(static_cast<float>(c + 1) * cellSize)) - 1);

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
                    Clamp(static_cast<float>(bottomPadPx) / static_cast<float>(cellH), 0.0f, 0.45f);
            }
        }
    }
}

static Texture2D LoadSpriteTextureAndPadding(Image &img, bool removeBlackBg, float cellSize,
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

    ComputeSpriteFootPadding(pixels, w, h, cellSize, outPad);

    Texture2D tex = LoadTextureFromImage(img);
    if (tex.id != 0 && removeBlackBg)
        UpdateTexture(tex, pixels);
    UnloadImageColors(pixels);
    return tex;
}

EnemySprite LoadEnemySprite(const char *imagePath, float baseFrameHeight, bool removeBlackBg)
{
    EnemySprite sprite{};
    sprite.baseFrameHeight = (baseFrameHeight > 0.0f) ? baseFrameHeight : 1.0f;

    Image img = LoadImage(imagePath);
    if (img.data != nullptr)
    {
        sprite.texture = LoadSpriteTextureAndPadding(img, removeBlackBg, sprite.baseFrameHeight, sprite.cellFootPad);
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

void DropEnemyLoot(std::vector<Pickup> &pickups, const Enemy &enemy)
{
    const EnemyDef &def = GetEnemyDef(enemy.type);
    static constexpr Vector3 OFFSETS[3] = {
        {0.0f, 0.0f, 0.0f},
        {0.34f, 0.0f, 0.12f},
        {-0.28f, 0.0f, 0.24f}};

    for (size_t i = 0; i < def.drops.size(); ++i)
    {
        if (def.drops[i].amount > 0)
        {
            Vector3 dropPos = {enemy.position.x + OFFSETS[i].x, 0.0f, enemy.position.z + OFFSETS[i].z};
            SpawnPickup(pickups, def.drops[i].type, dropPos, def.drops[i].amount);
        }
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
                 bool inFirelight, bool isFireDamage)
{
    // Ignore already dead enemies and prevent multiple hits from the same swing
    if (enemy.state == EnemyState::Dead || enemy.lastAttackId == attackId)
        return false;

    // ShadowWraith has Shadow Shroud outside firelight unless burned by firelight / fire magic
    if (enemy.type == EnemyType::ShadowWraith)
    {
        if (inFirelight || isFireDamage)
            damage *= 1.35f;
        else
            damage *= 0.50f;
    }

    // Bonus riposte damage against staggered enemies
    if (enemy.staggerTimer > 0.0f)
    {
        damage *= 1.5f;
        enemy.staggerTimer = 0.0f;
    }

    enemy.lastAttackId = attackId;
    enemy.health -= damage;
    enemy.hitFlashTimer = 0.15f;

    // Boss has higher knockback resistance
    float kbScale = (enemy.type == EnemyType::Boss) ? 0.35f : 1.0f;
    Vector3 flatDir = {enemy.position.x - attackerPos.x, 0.0f, enemy.position.z - attackerPos.z};
    if (Vector3LengthSqr(flatDir) > 0.0001f)
    {
        flatDir = Vector3Normalize(flatDir);
        enemy.velocity = Vector3Scale(flatDir, knockbackForce * kbScale);
    }

    if (enemy.health <= 0.0f)
    {
        enemy.health = 0.0f;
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
    enemy.position.x += delta.x;
    if (CheckWorldCollision(GetEnemyAABB(enemy), obstacles))
        enemy.position.x -= delta.x;

    enemy.position.z += delta.z;
    if (CheckWorldCollision(GetEnemyAABB(enemy), obstacles))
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
                                const CollisionList &obstacles, const NavGrid &navGrid, bool isNight)
{
    EnemyUpdateResult result{};
    const Vector3 playerPos = player.position;
    const float baseDetectRadius = isNight ? (DETECT_RADIUS + 4.5f) : DETECT_RADIUS;
    const float baseSpeedMult = isNight ? 1.18f : 1.0f;
    std::vector<Enemy> pendingSpawns;

    for (auto &enemy : enemies)
    {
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

        // Keep minimum spacing from the player camera without pushing into walls
        float minSep = isBoss ? 1.35f : MIN_PLAYER_SEPARATION;
        if (dist < minSep)
        {
            Vector3 awayDir = (dist > 0.001f) ? Vector3Scale(toPlayer, -1.0f / dist) : Vector3{0.0f, 0.0f, 1.0f};
            TranslateEnemyWithCollision(enemy, Vector3Scale(awayDir, minSep - dist), obstacles);
            toPlayer = {playerPos.x - enemy.position.x, 0.0f, playerPos.z - enemy.position.z};
            dist = Vector3Length(toPlayer);
        }

        // Boss DarkOrb ranged volleys while chasing at mid/long range
        if (isBoss && enemy.state == EnemyState::Chase && enemy.rangedCooldown <= 0.0f &&
            dist >= 3.8f && dist <= 20.0f && HasLineOfSight(enemy.position, playerPos, obstacles))
        {
            Vector3 origin = {enemy.position.x, enemy.position.y + enemy.height * 0.65f, enemy.position.z};
            Vector3 target = {playerPos.x, playerPos.y + 1.25f, playerPos.z};
            Vector3 baseDir = Vector3Normalize(Vector3Subtract(target, origin));

            if (enemy.bossPhase >= 2)
            {
                static constexpr float SPREAD_DEG[3] = {-13.0f, 0.0f, 13.0f};
                for (float deg : SPREAD_DEG)
                {
                    float rad = deg * DEG2RAD;
                    float cs = cosf(rad);
                    float sn = sinf(rad);
                    Vector3 d = {baseDir.x * cs - baseDir.z * sn, baseDir.y, baseDir.x * sn + baseDir.z * cs};
                    result.shots.push_back({origin, Vector3Normalize(d), 15.0f});
                }
                enemy.rangedCooldown = 2.7f;
            }
            else
            {
                result.shots.push_back({origin, baseDir, 14.0f});
                enemy.rangedCooldown = 3.3f;
            }
        }

        switch (enemy.state)
        {
        case EnemyState::Idle:
            if (dist <= detectRadius && HasLineOfSight(enemy.position, playerPos, obstacles))
            {
                EnterChaseState(enemy, playerPos);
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
                    EnterChaseState(enemy, playerPos);
                    break;
                }

                if (enemy.attackCooldown <= 0.0f)
                {
                    // Plant feet facing player and start non-looping swing
                    enemy.isStrafing = false;
                    if (dist > 0.001f)
                        enemy.facingDir = Vector3Scale(toPlayer, 1.0f / dist);
                    enemy.attackSwinging = true;
                    enemy.attackHitApplied = false;
                    const EnemyAnimClip &atkClip = GetAnimClip(enemy.type, EnemyState::Attack);
                    enemy.animFrame = 0;
                    enemy.animFrameCount = static_cast<int>(atkClip.frames.size());
                    enemy.animTimer = 0.0f;
                    enemy.animSpeed = atkClip.speed;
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
                        enemy.facingDir = strafeDir;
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
                        DamageResult dmgRes = DamagePlayer(player, def.attackDamage, enemy.position);
                        if (dmgRes == DamageResult::Parried)
                        {
                            StaggerEnemy(enemy, 1.4f, playerPos, 9.5f);
                            result.playerParried = true;
                            result.eventPos = enemy.position;
                            break;
                        }
                        else if (dmgRes == DamageResult::Blocked)
                        {
                            result.playerBlocked = true;
                            result.eventPos = enemy.position;
                        }
                        else if (dmgRes == DamageResult::Hit)
                        {
                            result.playerHit = true;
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

void DrawEnemyGroundShadows(const std::vector<Enemy> &enemies)
{
    for (const auto &enemy : enemies)
    {
        float alpha = (enemy.state == EnemyState::Dead)
                          ? Clamp(enemy.deathTimer / 0.6f, 0.0f, 1.0f)
                          : 1.0f;
        if (alpha <= 0.02f)
            continue;

        float outerR = enemy.radius * 1.28f;
        float innerR = enemy.radius * 0.82f;
        // Flush contact shadow right on the -0.01f floor plane so boots sit solidly inside their shadow
        DrawCylinder({enemy.position.x, -0.006f, enemy.position.z}, outerR, outerR, 0.002f, 16,
                     Fade(BLACK, 0.28f * alpha));
        DrawCylinder({enemy.position.x, -0.004f, enemy.position.z}, innerR, innerR, 0.002f, 14,
                     Fade(BLACK, 0.44f * alpha));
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
    const float cell = def.frameSize;
    Rectangle srcRect = {0.0f, 0.0f, cell, cell};

    bool isRecoiling = (enemy.state != EnemyState::Dead) &&
                       (enemy.hitFlashTimer > 0.0f || enemy.staggerTimer > 0.0f);
    bool isWalkingVisual = (enemy.state == EnemyState::Chase) ||
                           (enemy.state == EnemyState::Idle && enemy.isPatrolling) ||
                           (enemy.state == EnemyState::Attack && enemy.isStrafing);

    if (isRecoiling)
    {
        // Hit-recoil / parry stagger pose: col 1 of Death row (visibly reeling backward in pain)
        float deathRow = def.has4DirSheet ? 5.0f : 4.0f;
        srcRect = {1.0f * cell, deathRow * cell, cell, cell};
    }
    else if (enemy.state == EnemyState::Attack && !enemy.isStrafing)
    {
        if (enemy.attackSwinging)
        {
            const EnemyAnimClip &clip = GetAnimClip(enemy.type, EnemyState::Attack);
            int maxFrame = static_cast<int>(clip.frames.size()) - 1;
            int frameIdx = std::max(0, std::min(enemy.animFrame, maxFrame));
            srcRect = clip.frames[static_cast<size_t>(frameIdx)];
        }
        else
        {
            // Combat-ready front stance right before winding up next swing
            srcRect = {0.0f, 0.0f, cell, cell};
        }
    }
    else if (enemy.state == EnemyState::Dead)
    {
        const EnemyAnimClip &clip = GetAnimClip(enemy.type, EnemyState::Dead);
        int maxFrame = static_cast<int>(clip.frames.size()) - 1;
        int frameIdx = std::max(0, std::min(enemy.animFrame, maxFrame));
        srcRect = clip.frames[static_cast<size_t>(frameIdx)];
    }
    else
    {
        // 6-direction multi-angle selection for Idle, Patrol, Chase, and Combat Strafe:
        // facingView: 0=FrontRight, 1=FrontLeft, 2=SideRight, 3=SideLeft, 4=BackRight, 5=BackLeft
        int frameIdx = isWalkingVisual ? std::max(0, std::min(enemy.animFrame, 3)) : 0;
        bool mirrorX = (enemy.facingView == 1 || enemy.facingView == 3 || enemy.facingView == 5);

        if (def.has4DirSheet)
        {
            if (enemy.facingView == 4 || enemy.facingView == 5)
            {
                // Back view (Right / mirrored Left)
                srcRect = isWalkingVisual
                              ? Rectangle{frameIdx * cell, 3.0f * cell, cell, cell}
                              : Rectangle{2.0f * cell, 0.0f, cell, cell};
            }
            else if (enemy.facingView == 2 || enemy.facingView == 3)
            {
                // Side profile (Right / mirrored Left)
                srcRect = isWalkingVisual
                              ? Rectangle{frameIdx * cell, 2.0f * cell, cell, cell}
                              : Rectangle{1.0f * cell, 0.0f, cell, cell};
            }
            else
            {
                // Front view (Right / mirrored Left)
                srcRect = isWalkingVisual
                              ? Rectangle{frameIdx * cell, 1.0f * cell, cell, cell}
                              : Rectangle{0.0f, 0.0f, cell, cell};
            }
            if (mirrorX)
            {
                srcRect.x += srcRect.width;
                srcRect.width = -srcRect.width;
            }
        }
        else
        {
            // Standard 5x5 sheets (Skeleton, Goblin, ShadowWraith, Boss):
            // Row 0/1 = 3/4 Front-Right; Row 3 = 3/4 Side-Back-Right -> mirror horizontally for all 6 angles!
            bool useSideBack = (enemy.facingView >= 2);
            if (useSideBack)
            {
                int col = isWalkingVisual ? frameIdx : 0;
                srcRect = Rectangle{col * cell, 3.0f * cell, cell, cell};
            }
            else
            {
                srcRect = isWalkingVisual
                              ? Rectangle{frameIdx * cell, 1.0f * cell, cell, cell}
                              : Rectangle{0.0f, 0.0f, cell, cell};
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
    int cellCol = std::max(0, std::min(4, static_cast<int>(roundf(origX / cell))));
    int cellRow = std::max(0, std::min(5, static_cast<int>(roundf(srcRect.y / cell))));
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
        baseTint = (fireBoost > 0.12f) ? Color{235, 205, 255, 245} : Color{155, 90, 255, 190};
    else if (enemy.type == EnemyType::Boss)
        baseTint = (enemy.bossPhase >= 2) ? Color{255, 110, 125, 255} : Color{215, 155, 255, 255};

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
    else if (enemy.state == EnemyState::Attack && enemy.attackSwinging && !enemy.attackHitApplied && enemy.animFrame <= 1)
        tint = Color{255, 210, 135, 255}; // Attack windup telegraph synced to frames 0-1 for parry timing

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
