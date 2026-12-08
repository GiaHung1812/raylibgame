#include "enemy.h"
#include "player.h"
#include <raymath.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <queue>

constexpr float DETECT_RADIUS = 10.0f;
constexpr float LOSE_RADIUS = 14.0f;
constexpr float ATTACK_WINDUP = 0.35f;
constexpr float MIN_PLAYER_SEPARATION = 0.9f;
constexpr float REPATH_INTERVAL = 0.35f;
constexpr float FORGET_TIME = 5.0f;

static constexpr size_t ENEMY_TYPE_COUNT = static_cast<size_t>(EnemyType::Count);

static const std::array<EnemyDef, ENEMY_TYPE_COUNT> ENEMY_DEFS = {{
    // EnemyType::Skeleton
    {"Skeleton", "assets/sprites/skeletonSheet.png", 200.0f, false,
     0.4f, 1.75f, 2.6f, 100.0f, 12.0f, 1.4f, 1.0f,
     {{{ItemType::Key, 1}, {ItemType::Bone, 1}, {ItemType::Gold, 10}}}},
    // EnemyType::Goblin
    {"Goblin", "assets/sprites/goblinSheet.png", 409.6f, true,
     0.4f, 1.75f, 3.4f, 80.0f, 8.0f, 1.35f, 0.85f,
     {{{ItemType::HealthPotion, 1}, {ItemType::Fang, 1}, {ItemType::Gold, 5}}}},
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
            table[i] = {{
                {MakeGridRowFrames(cell, cell, 0, 1), 0.20f, true},  // Idle
                {MakeGridRowFrames(cell, cell, 1, 4), 0.14f, true},  // Chase
                {MakeGridRowFrames(cell, cell, 2, 5), 0.12f, true},  // Attack
                {MakeGridRowFrames(cell, cell, 4, 4), 0.16f, false}, // Dead
            }};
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
    if (nextState == EnemyState::Attack && enemy.attackCooldown < ATTACK_WINDUP)
        enemy.attackCooldown = ATTACK_WINDUP;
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
    if (enemy.animFrameCount <= 1)
        return;

    enemy.animTimer += dt;
    if (enemy.animTimer < enemy.animSpeed)
        return;

    enemy.animTimer -= enemy.animSpeed;
    if (enemy.animFrame + 1 < enemy.animFrameCount)
    {
        enemy.animFrame++;
    }
    else if (enemy.animLoop)
    {
        enemy.animFrame = 0;
    }
}

static Texture2D LoadTextureRemovingBlackBg(Image &img)
{
    ImageFormat(&img, PIXELFORMAT_UNCOMPRESSED_R8G8B8A8);
    Color *pixels = LoadImageColors(img);
    if (!pixels)
        return LoadTextureFromImage(img);

    const int w = img.width;
    const int h = img.height;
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

    Texture2D tex = LoadTextureFromImage(img);
    if (tex.id != 0)
        UpdateTexture(tex, pixels);
    UnloadImageColors(pixels);
    return tex;
}

EnemySprite LoadEnemySprite(const char *imagePath, float baseFrameHeight, bool removeBlackBg)
{
    EnemySprite sprite;
    sprite.baseFrameHeight = (baseFrameHeight > 0.0f) ? baseFrameHeight : 1.0f;

    if (removeBlackBg)
    {
        Image img = LoadImage(imagePath);
        if (img.data != nullptr)
        {
            sprite.texture = LoadTextureRemovingBlackBg(img);
            UnloadImage(img);
        }
    }
    else
    {
        sprite.texture = LoadTexture(imagePath);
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
    enemy.velocity = {0.0f, 0.0f, 0.0f};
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
    enemy.deathTimer = 0.0f;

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
    SetEnemyState(enemy, EnemyState::Idle);

    Vector3 flatDir = {enemy.position.x - attackerPos.x, 0.0f, enemy.position.z - attackerPos.z};
    if (Vector3LengthSqr(flatDir) > 0.0001f)
    {
        flatDir = Vector3Normalize(flatDir);
        enemy.velocity = Vector3Scale(flatDir, knockbackForce);
    }
}

bool DamageEnemy(Enemy &enemy, float damage, int attackId, Vector3 attackerPos, float knockbackForce)
{
    // Ignore already dead enemies and prevent multiple hits from the same swing
    if (enemy.state == EnemyState::Dead || enemy.lastAttackId == attackId)
        return false;

    // Bonus riposte damage against staggered enemies
    if (enemy.staggerTimer > 0.0f)
    {
        damage *= 1.5f;
        enemy.staggerTimer = 0.0f;
    }

    enemy.lastAttackId = attackId;
    enemy.health -= damage;
    enemy.hitFlashTimer = 0.15f;

    // Apply horizontal knockback impulse away from attacker
    Vector3 flatDir = {enemy.position.x - attackerPos.x, 0.0f, enemy.position.z - attackerPos.z};
    if (Vector3LengthSqr(flatDir) > 0.0001f)
    {
        flatDir = Vector3Normalize(flatDir);
        enemy.velocity = Vector3Scale(flatDir, knockbackForce);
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

EnemyUpdateResult UpdateEnemies(std::vector<Enemy> &enemies, Player &player, float dt,
                                const CollisionList &obstacles, const NavGrid &navGrid, bool isNight)
{
    EnemyUpdateResult result{};
    const Vector3 playerPos = player.position;
    const float detectRadius = isNight ? (DETECT_RADIUS + 4.0f) : DETECT_RADIUS;
    const float speedMult = isNight ? 1.18f : 1.0f;
    for (auto &enemy : enemies)
    {
        const EnemyDef &def = GetEnemyDef(enemy.type);

        if (enemy.hitFlashTimer > 0.0f)
            enemy.hitFlashTimer -= dt;
        if (enemy.staggerTimer > 0.0f)
            enemy.staggerTimer = fmaxf(0.0f, enemy.staggerTimer - dt);
        if (enemy.attackCooldown > 0.0f)
            enemy.attackCooldown -= dt;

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
            continue;
        }

        // Brief stagger pause while reeling from hit flash or parry stagger
        if (enemy.hitFlashTimer > 0.0f || enemy.staggerTimer > 0.0f)
            continue;

        Vector3 toPlayer = {playerPos.x - enemy.position.x, 0.0f, playerPos.z - enemy.position.z};
        float dist = Vector3Length(toPlayer);

        // Keep minimum spacing from the player camera without pushing into walls
        if (dist < MIN_PLAYER_SEPARATION)
        {
            Vector3 awayDir = (dist > 0.001f) ? Vector3Scale(toPlayer, -1.0f / dist) : Vector3{0.0f, 0.0f, 1.0f};
            TranslateEnemyWithCollision(enemy, Vector3Scale(awayDir, MIN_PLAYER_SEPARATION - dist), obstacles);
            toPlayer = {playerPos.x - enemy.position.x, 0.0f, playerPos.z - enemy.position.z};
            dist = Vector3Length(toPlayer);
        }

        switch (enemy.state)
        {
        case EnemyState::Idle:
            if (dist <= detectRadius && HasLineOfSight(enemy.position, playerPos, obstacles))
                EnterChaseState(enemy, playerPos);
            break;

        case EnemyState::Chase:
        {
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

            Vector3 toTarget = {targetPos.x - enemy.position.x, 0.0f, targetPos.z - enemy.position.z};
            float targetDist = Vector3Length(toTarget);
            Vector3 dir = (targetDist > 0.001f) ? Vector3Scale(toTarget, 1.0f / targetDist) : Vector3{0.0f, 0.0f, 0.0f};

            Vector3 sep = ComputeSeparation(enemy, enemies);
            Vector3 moveDir = Vector3Add(dir, Vector3Scale(sep, 0.8f));
            if (Vector3LengthSqr(moveDir) > 0.001f)
                moveDir = Vector3Normalize(moveDir);

            MoveEnemyWithCollision(enemy, Vector3Scale(moveDir, enemy.speed * speedMult), dt, obstacles);
            break;
        }

        case EnemyState::Attack:
            if (dist > def.attackRange + 0.4f || !HasLineOfSight(enemy.position, playerPos, obstacles))
            {
                EnterChaseState(enemy, playerPos);
                break;
            }
            if (enemy.attackCooldown <= 0.0f)
            {
                DamageResult dmgRes = DamagePlayer(player, def.attackDamage, enemy.position);
                if (dmgRes == DamageResult::Parried)
                {
                    StaggerEnemy(enemy, 1.4f, playerPos, 9.5f);
                    result.playerParried = true;
                    result.eventPos = enemy.position;
                }
                else if (dmgRes == DamageResult::Blocked)
                {
                    enemy.attackCooldown = def.attackCooldown;
                    result.playerBlocked = true;
                    result.eventPos = enemy.position;
                }
                else if (dmgRes == DamageResult::Hit)
                {
                    enemy.attackCooldown = def.attackCooldown;
                    result.playerHit = true;
                    result.eventPos = enemy.position;
                }
            }
            break;

        case EnemyState::Dead:
            break;
        }
    }

    // Remove enemies whose death timer has expired
    enemies.erase(
        std::remove_if(enemies.begin(), enemies.end(),
                       [](const Enemy &e)
                       { return e.state == EnemyState::Dead && e.deathTimer <= 0.0f; }),
        enemies.end());

    return result;
}

void DrawEnemies(const std::vector<Enemy> &enemies, const Camera3D &camera,
                 const std::vector<EnemySprite> &sprites, const AtmosphereLighting *lighting,
                 const std::vector<FireLight> *fireLights, float fogDensity)
{
    // Reuse scratch buffer to avoid per-frame heap allocation
    static std::vector<size_t> order;
    order.resize(enemies.size());
    for (size_t i = 0; i < enemies.size(); ++i)
        order[i] = i;

    std::sort(order.begin(), order.end(), [&](size_t a, size_t b)
              { return Vector3DistanceSqr(enemies[a].position, camera.position) >
                       Vector3DistanceSqr(enemies[b].position, camera.position); });

    for (size_t idx : order)
    {
        const Enemy &enemy = enemies[idx];
        size_t typeIdx = static_cast<size_t>(enemy.type);

        if (typeIdx >= sprites.size() || sprites[typeIdx].texture.id == 0)
        {
            Vector3 fallbackPos = {enemy.position.x, enemy.position.y + enemy.height * 0.5f, enemy.position.z};
            DrawCube(fallbackPos, enemy.radius * 2.0f, enemy.height, enemy.radius * 2.0f, MAGENTA);
            continue;
        }

        const EnemySprite &sprite = sprites[typeIdx];
        const EnemyAnimClip &clip = GetAnimClip(enemy.type, enemy.state);
        int maxFrame = static_cast<int>(clip.frames.size()) - 1;
        int frameIdx = std::max(0, std::min(enemy.animFrame, maxFrame));
        Rectangle srcRect = clip.frames[frameIdx];

        // Preserve sprite aspect ratio relative to standing frame height
        float worldHeight = enemy.height * (srcRect.height / sprite.baseFrameHeight);
        float worldWidth = worldHeight * (srcRect.width / srcRect.height);
        Vector3 drawPos = {enemy.position.x, enemy.position.y + worldHeight * 0.5f, enemy.position.z};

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

        Color tint = lighting ? ApplyAmbientLighting(WHITE, *lighting, fireBoost) : WHITE;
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
            tint = RED;
        else if (enemy.staggerTimer > 0.0f)
            tint = GOLD;
        else if (enemy.state == EnemyState::Attack && enemy.attackCooldown > 0.0f && enemy.attackCooldown <= 0.24f)
            tint = Color{255, 200, 130, 255}; // Attack windup telegraph for readable parry timing

        DrawBillboardRec(camera, sprite.texture, srcRect, drawPos, {worldWidth, worldHeight}, tint);
    }
}
