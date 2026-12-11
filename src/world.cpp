#include "world.h"
#include "lighting.h"
#include "player.h"
#include <raymath.h>
#include <rlgl.h>
#include <algorithm>
#include <cmath>

constexpr float BLOCK_SIZE = 2.0f;
constexpr float WALL_HEIGHT = 4.5f;

namespace
{
enum class MapTileKind
{
    Empty,
    Wall,
    PlayerSpawn,
    Skeleton,
    Goblin,
    ShadowWraith,
    Boss,
    CursedGuard,
    LockedDoor,
    Brazier,
    KeyPickup,
    PotionPickup,
    FuelPickup,
    Portal,
    ReturnPortal,
    Chest,
    SecretWall,
    SpikeTrap,
    LoreTablet
};

MapTileKind ClassifyMapPixel(Color c)
{
    if (c.a == 0)
        return MapTileKind::Empty;
    if (c.r < 30 && c.g < 30 && c.b < 30)
        return MapTileKind::Wall;
    if (c.g > 200 && c.r < 50 && c.b < 50)
        return MapTileKind::PlayerSpawn;
    if (c.r >= 180 && c.r <= 225 && c.g >= 215 && c.b >= 235)
        return MapTileKind::LoreTablet;
    if (c.r >= 155 && c.r <= 205 && c.g >= 55 && c.g <= 90 && c.b >= 55 && c.b <= 90)
        return MapTileKind::SpikeTrap;
    if (c.r >= 235 && c.g >= 180 && c.g <= 215 && c.b <= 35)
        return MapTileKind::Chest;
    if (c.r >= 105 && c.r <= 145 && c.g >= 80 && c.g <= 115 && c.b >= 50 && c.b <= 85)
        return MapTileKind::SecretWall;
    if (c.r > 210 && c.g < 50 && c.b >= 75 && c.b <= 150)
        return MapTileKind::Boss;
    if (c.r > 200 && c.g < 50 && c.b < 50)
        return MapTileKind::Skeleton;
    if (c.b > 200 && c.r < 50 && c.g < 50)
        return MapTileKind::Goblin;
    if (c.r >= 110 && c.r <= 185 && c.g < 45 && c.b > 210)
        return MapTileKind::ShadowWraith;
    if (c.r >= 50 && c.r <= 100 && c.g >= 115 && c.g <= 175 && c.b > 220)
        return MapTileKind::CursedGuard;
    if (c.r >= 90 && c.r <= 165 && c.g >= 50 && c.g <= 120 && c.b > 210)
        return MapTileKind::ReturnPortal;
    if (c.r > 200 && c.g >= 50 && c.g <= 90 && c.b < 50)
        return MapTileKind::Brazier;
    if (c.r > 200 && c.g > 90 && c.g < 180 && c.b < 60)
        return MapTileKind::LockedDoor;
    if (c.r > 200 && c.g > 220 && c.b < 60)
        return MapTileKind::KeyPickup;
    if (c.r > 200 && c.g < 80 && c.b > 200)
        return MapTileKind::PotionPickup;
    if (c.r < 60 && c.g > 140 && c.g < 210 && c.b > 100 && c.b < 180)
        return MapTileKind::FuelPickup;
    if (c.r < 60 && c.g > 200 && c.b > 200)
        return MapTileKind::Portal;
    return MapTileKind::Empty;
}

AABB CreateWorldAABB(const Vector3 &position, const Vector3 &size)
{
    AABB box;
    box.min = {
        position.x - size.x * 0.5f,
        position.y,
        position.z - size.z * 0.5f};
    box.max = {
        position.x + size.x * 0.5f,
        position.y + size.y,
        position.z + size.z * 0.5f};
    return box;
}

void DrawBoxAABB(const AABB &box, Color fillColor, Color wireColor)
{
    Vector3 size = {
        box.max.x - box.min.x,
        box.max.y - box.min.y,
        box.max.z - box.min.z};
    Vector3 position = {
        (box.min.x + box.max.x) * 0.5f,
        (box.min.y + box.max.y) * 0.5f,
        (box.min.z + box.max.z) * 0.5f};
    DrawCube(position, size.x, size.y, size.z, fillColor);
    DrawCubeWires(position, size.x, size.y, size.z, wireColor);
}

void RefreshWorldObstacles(World &world)
{
    world.obstacles = world.wallObstacles;
    for (const auto &door : world.doors)
    {
        if (!door.isOpen)
            world.obstacles.push_back(door.box);
    }
    for (const auto &sw : world.secretWalls)
    {
        if (!sw.isBroken)
            world.obstacles.push_back(sw.box);
    }
    for (const auto &plat : world.platforms)
        world.obstacles.push_back(plat.box);
}

int FindNearestClosedDoorIndex(const World &world, Vector3 pos, float maxDist)
{
    int nearestIdx = -1;
    float bestDistSq = maxDist * maxDist;

    for (size_t i = 0; i < world.doors.size(); ++i)
    {
        const Door &door = world.doors[i];
        if (door.isOpen)
            continue;
        float dx = door.position.x - pos.x;
        float dz = door.position.z - pos.z;
        float distSq = dx * dx + dz * dz;
        if (distSq <= bestDistSq)
        {
            bestDistSq = distSq;
            nearestIdx = static_cast<int>(i);
        }
    }

    return nearestIdx;
}

int FindNearestUnlitBrazierIndex(const World &world, Vector3 pos, float maxDist)
{
    int nearestIdx = -1;
    float bestDistSq = maxDist * maxDist;

    for (size_t i = 0; i < world.braziers.size(); ++i)
    {
        const Brazier &brazier = world.braziers[i];
        if (brazier.isLit)
            continue;
        float dx = brazier.position.x - pos.x;
        float dz = brazier.position.z - pos.z;
        float distSq = dx * dx + dz * dz;
        if (distSq <= bestDistSq)
        {
            bestDistSq = distSq;
            nearestIdx = static_cast<int>(i);
        }
    }

    return nearestIdx;
}

void ClearWorldData(World &world)
{
    world.wallObstacles.clear();
    world.wallIsPillar.clear();
    world.obstacles.clear();
    world.doors.clear();
    world.braziers.clear();
    world.enemies.clear();
    world.enemySpawns.clear();
    world.pickups.clear();
    world.portals.clear();
    world.chests.clear();
    world.secretWalls.clear();
    world.spikeTraps.clear();
    world.loreTablets.clear();
    world.breakables.clear();
    world.props.clear();
    world.pushBoxes.clear();
    world.floorSwitches.clear();
    world.fireballTargets.clear();
    world.stairRamps.clear();
    world.platforms.clear();
    world.tideAnchors.clear();
    world.forestTrees.clear();
    world.archVisuals.clear();
    world.modWalls.clear();
    world.modDoorways.clear();
    world.modFloors.clear();
    world.modDecors.clear();
    world.wallGrid.clear();
    world.explored.clear();
    world.isOpenWorld = false;
    world.isModularDungeon = false;
    world.spawnYawRad = 0.0f;
    world.lavaDamageCooldown = 0.0f;
    world.hasRestBrazier = false;
    world.lastRestBrazierPos = {0.0f, 0.0f, 0.0f};
    world.hasKeeperNpc = false;
    world.keeperPos = {0.0f, 0.0f, 0.0f};
    world.hasStaffAltar = false;
    world.staffAltarTaken = false;
    world.staffAltarPos = {0.0f, 0.0f, 0.0f};
}

unsigned int PixelHash(int x, int y, int seed)
{
    unsigned int h = static_cast<unsigned int>(x * 374761393 + y * 668265263 + seed * 1442695041);
    h = (h ^ (h >> 13)) * 1274126177u;
    return h ^ (h >> 16);
}

unsigned char ClampByte(int v)
{
    return static_cast<unsigned char>(std::max(0, std::min(255, v)));
}

Texture2D MakePixelTexture(const Image &img)
{
    Texture2D tex = LoadTextureFromImage(img);
    SetTextureFilter(tex, TEXTURE_FILTER_POINT);
    SetTextureWrap(tex, TEXTURE_WRAP_REPEAT);
    return tex;
}

Texture2D GenStoneWallTexture(int styleId)
{
    constexpr int S = 64;
    Image img = GenImageColor(S, S, WHITE);
    for (int y = 0; y < S; ++y)
    {
        for (int x = 0; x < S; ++x)
        {
            unsigned int h = PixelHash(x, y, styleId * 31 + 7);
            int noise = static_cast<int>(h % 29) - 14;
            int r = 185, g = 185, b = 190;

            if (styleId == 2)
            {
                // Abandoned Mine: jagged dark bedrock strata with subtle amber ore flecks
                int band = ((y + static_cast<int>(PixelHash(x / 4, 0, 19) % 5)) / 8) % 2;
                int v = (band ? 176 : 158) + noise;
                if ((PixelHash(x / 2, y / 2, 91) % 37) == 0)
                {
                    r = 235;
                    g = 175;
                    b = 95;
                }
                else
                {
                    r = v + 6;
                    g = v;
                    b = v - 6;
                }
            }
            else
            {
                // Ashlar stone blocks (Crypt / Mire Ruins / Coastal Lighthouse)
                int row = y / 16;
                int localY = y % 16;
                int shift = (row & 1) ? 16 : 0;
                int col = ((x + shift) % S) / 32;
                int localX = (x + shift) % 32;
                int blockVar = static_cast<int>(PixelHash(col, row, styleId * 17 + 3) % 24) - 12;

                bool mortar = (localY == 0 || localY == 15 || localX == 0);
                bool topBevel = (localY == 1 || localX == 1);
                bool botShadow = (localY == 14 || localX == 31);

                int base = 184 + blockVar + noise;
                if (mortar)
                    base = 76 + (noise / 2);
                else if (topBevel)
                    base += 20;
                else if (botShadow)
                    base -= 22;

                r = base;
                g = base;
                b = base + (styleId == 0 ? 8 : (styleId == 3 ? 10 : -4));

                // Moss streaks in Mire Woods or Crypt mortar crevices
                if ((styleId == 1 && (PixelHash(x / 2, y / 2, 41) % 7 == 0)) ||
                    (styleId == 0 && mortar && (PixelHash(x, y, 53) % 5 == 0)))
                {
                    r = base - 26;
                    g = base + 22;
                    b = base - 24;
                }
                // Saltwater moisture darkening near joints in Lighthouse
                if (styleId == 3 && localY >= 12 && (PixelHash(x / 2, row, 71) % 3 == 0))
                {
                    r -= 18;
                    g -= 12;
                    b -= 4;
                }
            }

            ImageDrawPixel(&img, x, y, Color{ClampByte(r), ClampByte(g), ClampByte(b), 255});
        }
    }
    Texture2D tex = MakePixelTexture(img);
    UnloadImage(img);
    return tex;
}

Texture2D GenFloorTexture(int styleId)
{
    constexpr int S = 64;
    Image img = GenImageColor(S, S, WHITE);
    for (int y = 0; y < S; ++y)
    {
        for (int x = 0; x < S; ++x)
        {
            unsigned int h = PixelHash(x, y, styleId * 43 + 11);
            int noise = static_cast<int>(h % 25) - 12;
            int r = 180, g = 180, b = 180;

            if (styleId == 1)
            {
                // Mire Woods: muddy forest soil with moss patches and scattered pebbles
                int patch = static_cast<int>(PixelHash(x / 8, y / 8, 29) % 24) - 12;
                int v = 175 + patch + noise;
                r = v - 6;
                g = v + 8;
                b = v - 14;
                if ((PixelHash(x / 3, y / 3, 61) % 9) == 0)
                {
                    r -= 16;
                    g += 20;
                    b -= 16;
                }
                else if ((h % 31) == 0)
                {
                    r += 26;
                    g += 24;
                    b += 20;
                }
            }
            else if (styleId == 2)
            {
                // Abandoned Mine: rough crushed gravel & slate slabs
                int v = 172 + noise + static_cast<int>(PixelHash(x / 4, y / 4, 83) % 18) - 9;
                r = v + 6;
                g = v;
                b = v - 8;
                if ((h % 19) == 0)
                {
                    r += 22;
                    g += 18;
                    b += 14;
                }
            }
            else
            {
                // Crypt flagstones (0) & Lighthouse wet cobbles (3)
                int tile = (styleId == 3) ? 16 : 32;
                int tx = x / tile;
                int ty = y / tile;
                int lx = x % tile;
                int ly = y % tile;
                int tileVar = static_cast<int>(PixelHash(tx, ty, styleId * 23 + 5) % 24) - 12;
                bool seam = (lx == 0 || ly == 0);
                int v = (seam ? 94 : (186 + tileVar)) + noise;
                if (!seam && (lx == 1 || ly == 1))
                    v += 14;
                r = v;
                g = v + (styleId == 3 ? 4 : 0);
                b = v + (styleId == 3 ? 12 : 6);
            }

            ImageDrawPixel(&img, x, y, Color{ClampByte(r), ClampByte(g), ClampByte(b), 255});
        }
    }
    Texture2D tex = MakePixelTexture(img);
    UnloadImage(img);
    return tex;
}

Texture2D GenCeilingTexture(int styleId)
{
    constexpr int S = 64;
    Image img = GenImageColor(S, S, WHITE);
    for (int y = 0; y < S; ++y)
    {
        for (int x = 0; x < S; ++x)
        {
            unsigned int h = PixelHash(x, y, styleId * 59 + 13);
            int noise = static_cast<int>(h % 21) - 10;
            bool rib = (x % 32 < 3) || (y % 32 < 3);
            int v = (rib ? 120 : 162) + noise;
            int r = v + (styleId == 2 ? 12 : 0);
            int g = v + (styleId == 2 ? 4 : 2);
            int b = v + (styleId == 2 ? -8 : 10);
            ImageDrawPixel(&img, x, y, Color{ClampByte(r), ClampByte(g), ClampByte(b), 255});
        }
    }
    Texture2D tex = MakePixelTexture(img);
    UnloadImage(img);
    return tex;
}

Texture2D GenBarkTexture()
{
    constexpr int S = 64;
    Image img = GenImageColor(S, S, WHITE);
    for (int y = 0; y < S; ++y)
    {
        for (int x = 0; x < S; ++x)
        {
            int furrow = ((x + static_cast<int>(PixelHash(x / 4, y / 12, 107) % 3)) % 8 == 0) ? -42 : 0;
            int grain = static_cast<int>(PixelHash(x, y / 3, 113) % 26) - 13;
            int v = 178 + furrow + grain;
            ImageDrawPixel(&img, x, y, Color{ClampByte(v + 12), ClampByte(v), ClampByte(v - 14), 255});
        }
    }
    Texture2D tex = MakePixelTexture(img);
    UnloadImage(img);
    return tex;
}

Texture2D GenLockedDoorTexture()
{
    constexpr int S = 64;
    Image img = GenImageColor(S, S, WHITE);
    for (int y = 0; y < S; ++y)
    {
        for (int x = 0; x < S; ++x)
        {
            int plank = x / 16;
            int lx = x % 16;
            int grain = static_cast<int>(PixelHash(x / 2, y, 131 + plank) % 22) - 11;
            bool plankSeam = (lx == 0 || lx == 15);
            bool ironBand = (y >= 10 && y <= 16) || (y >= 46 && y <= 52) ||
                            (x <= 3 || x >= S - 4 || y <= 2 || y >= S - 3);
            bool lockPlate = (x >= 26 && x <= 38 && y >= 26 && y <= 39);
            bool keyhole = (x >= 30 && x <= 34 && y >= 29 && y <= 36) &&
                           !((x == 30 || x == 34) && y >= 33);

            int r = 112 + grain, g = 72 + grain, b = 42 + grain;
            if (plankSeam)
            {
                r = 52;
                g = 34;
                b = 20;
            }
            if (ironBand)
            {
                int iv = 68 + (grain / 2);
                r = iv;
                g = iv + 4;
                b = iv + 10;
                if ((y == 13 || y == 49) && (x % 12 == 6))
                {
                    r = 165;
                    g = 170;
                    b = 180;
                }
            }
            if (lockPlate)
            {
                r = 212;
                g = 172;
                b = 64;
            }
            if (keyhole)
            {
                r = 18;
                g = 14;
                b = 12;
            }
            ImageDrawPixel(&img, x, y, Color{ClampByte(r), ClampByte(g), ClampByte(b), 255});
        }
    }
    Texture2D tex = MakePixelTexture(img);
    UnloadImage(img);
    return tex;
}

void DrawKeeperNpcBody(Vector3 p, const AtmosphereLighting &lighting, bool useShader)
{
    Color cloakBase = {58, 64, 78, 255};
    Color hoodBase = {44, 48, 60, 255};
    Color trimBase = {168, 138, 86, 255};
    Color staffBase = {94, 66, 40, 255};

    Color cloak = useShader ? cloakBase : ApplyAmbientLighting(cloakBase, lighting, 0.45f);
    Color hood = useShader ? hoodBase : ApplyAmbientLighting(hoodBase, lighting, 0.45f);
    Color trim = useShader ? trimBase : ApplyAmbientLighting(trimBase, lighting, 0.55f);
    Color staff = useShader ? staffBase : ApplyAmbientLighting(staffBase, lighting, 0.45f);

    // Tattered traveler cloak + shoulders + cowl + pilgrim staff
    DrawCube({p.x, p.y + 0.56f, p.z}, 0.62f, 1.12f, 0.48f, cloak);
    DrawCube({p.x, p.y + 1.18f, p.z}, 0.72f, 0.24f, 0.44f, trim);
    DrawCube({p.x, p.y + 1.48f, p.z}, 0.46f, 0.42f, 0.44f, hood);
    DrawCube({p.x + 0.46f, p.y + 0.96f, p.z + 0.14f}, 0.08f, 1.92f, 0.08f, staff);
}

void DrawStaffAltar3D(Vector3 p, const AtmosphereLighting &lighting, bool useShader)
{
    Color stoneBase = {86, 84, 96, 255};
    Color trimBase = {152, 128, 76, 255};
    Color stone = useShader ? stoneBase : ApplyAmbientLighting(stoneBase, lighting, 0.55f);
    Color trim = useShader ? trimBase : ApplyAmbientLighting(trimBase, lighting, 0.65f);

    // Stepped ancient reliquary stone altar
    DrawCube({p.x, p.y + 0.14f, p.z}, 1.36f, 0.28f, 1.36f, stone);
    DrawCube({p.x, p.y + 0.56f, p.z}, 0.88f, 0.58f, 0.88f, stone);
    DrawCube({p.x, p.y + 0.90f, p.z}, 1.06f, 0.12f, 1.06f, trim);
}

void DrawBreakable3D(const BreakableProp &bp, const AtmosphereLighting &lighting, bool useShader)
{
    const Vector3 p = bp.position;
    Color woodBase = bp.isBarrel ? Color{102, 66, 36, 255} : Color{118, 84, 48, 255};
    Color darkWoodBase = {76, 48, 26, 255};
    Color bandBase = {58, 60, 68, 255};
    Color wood = useShader ? woodBase : ApplyAmbientLighting(woodBase, lighting, 0.25f);
    Color darkWood = useShader ? darkWoodBase : ApplyAmbientLighting(darkWoodBase, lighting, 0.20f);
    Color band = useShader ? bandBase : ApplyAmbientLighting(bandBase, lighting, 0.25f);

    if (bp.isBroken)
    {
        if (!bp.isBarrel)
            return;
        // Original procedural splintered barrel debris: bent iron hoop + broken oak staves on the floor!
        DrawCylinder({p.x, p.y + 0.015f, p.z}, 0.34f, 0.35f, 0.03f, 12, band);
        DrawCylinder({p.x, p.y + 0.020f, p.z}, 0.28f, 0.28f, 0.035f, 10, darkWood);
        static constexpr float STAVE_ANG[5] = {15.0f, 82.0f, 155.0f, 228.0f, 305.0f};
        for (int i = 0; i < 5; ++i)
        {
            float rad = STAVE_ANG[i] * DEG2RAD;
            rlPushMatrix();
            rlTranslatef(p.x + cosf(rad) * 0.26f, p.y + 0.055f, p.z + sinf(rad) * 0.26f);
            rlRotatef(STAVE_ANG[i] + 35.0f, 0.0f, 1.0f, 0.0f);
            rlRotatef(18.0f + static_cast<float>(i % 2) * 14.0f, 1.0f, 0.0f, 0.0f);
            DrawCube({0.0f, 0.0f, 0.0f}, 0.11f, 0.035f, 0.44f, (i % 2 == 0) ? wood : darkWood);
            rlPopMatrix();
        }
        return;
    }

    if (bp.isBarrel)
    {
        // Curved 3-tier oak barrel silhouette + 3 forged iron hoops + recessed top lid
        DrawCylinder({p.x, p.y, p.z}, 0.34f, 0.28f, 0.28f, 12, wood);
        DrawCylinder({p.x, p.y + 0.28f, p.z}, 0.34f, 0.34f, 0.30f, 12, wood);
        DrawCylinder({p.x, p.y + 0.58f, p.z}, 0.28f, 0.34f, 0.28f, 12, wood);
        DrawCylinder({p.x, p.y + 0.84f, p.z}, 0.25f, 0.25f, 0.03f, 12, darkWood);
        DrawCylinder({p.x, p.y + 0.12f, p.z}, 0.33f, 0.33f, 0.055f, 12, band);
        DrawCylinder({p.x, p.y + 0.42f, p.z}, 0.358f, 0.358f, 0.06f, 12, band);
        DrawCylinder({p.x, p.y + 0.72f, p.z}, 0.325f, 0.325f, 0.055f, 12, band);
    }
    else
    {
        // Detailed framed wooden cargo crate with raised corner posts & iron corner brackets
        DrawCube({p.x, p.y + 0.38f, p.z}, 0.70f, 0.72f, 0.70f, wood);
        DrawCube({p.x, p.y + 0.05f, p.z}, 0.78f, 0.10f, 0.78f, darkWood);
        DrawCube({p.x, p.y + 0.71f, p.z}, 0.78f, 0.10f, 0.78f, darkWood);
        static constexpr float C[2] = {-0.34f, 0.34f};
        for (float cx : C)
        {
            for (float cz : C)
            {
                DrawCube({p.x + cx, p.y + 0.38f, p.z + cz}, 0.10f, 0.76f, 0.10f, darkWood);
                DrawCube({p.x + cx, p.y + 0.72f, p.z + cz}, 0.12f, 0.10f, 0.12f, band);
            }
        }
        DrawCube({p.x, p.y + 0.38f, p.z}, 0.76f, 0.08f, 0.76f, band);
    }
}

void DrawPushableBox3D(const PushableBox &pb, const AtmosphereLighting &lighting, bool useShader)
{
    const Vector3 p = pb.position;
    Color bodyBase = {112, 82, 50, 255};
    Color bronzeBase = {196, 152, 74, 255};
    Color runeBase = {120, 215, 245, 255};
    Color body = useShader ? bodyBase : ApplyAmbientLighting(bodyBase, lighting, 0.35f);
    Color bronze = useShader ? bronzeBase : ApplyAmbientLighting(bronzeBase, lighting, 0.55f);
    Color rune = useShader ? runeBase : ApplyAmbientLighting(runeBase, lighting, 0.85f);

    DrawCube({p.x, p.y + 0.40f, p.z}, 0.76f, 0.76f, 0.76f, body);
    DrawCube({p.x, p.y + 0.05f, p.z}, 0.84f, 0.10f, 0.84f, bronze);
    DrawCube({p.x, p.y + 0.75f, p.z}, 0.84f, 0.10f, 0.84f, bronze);
    static constexpr float C[2] = {-0.37f, 0.37f};
    for (float cx : C)
        for (float cz : C)
            DrawCube({p.x + cx, p.y + 0.40f, p.z + cz}, 0.10f, 0.80f, 0.10f, bronze);
    // Runic cyan diamond inlays on top & sides to clearly signal pushable puzzle object
    DrawCube({p.x, p.y + 0.805f, p.z}, 0.24f, 0.02f, 0.24f, rune);
    DrawCube({p.x, p.y + 0.40f, p.z + 0.385f}, 0.20f, 0.20f, 0.02f, rune);
    DrawCube({p.x, p.y + 0.40f, p.z - 0.385f}, 0.20f, 0.20f, 0.02f, rune);
    DrawCube({p.x + 0.385f, p.y + 0.40f, p.z}, 0.02f, 0.20f, 0.20f, rune);
    DrawCube({p.x - 0.385f, p.y + 0.40f, p.z}, 0.02f, 0.20f, 0.20f, rune);
}

void DrawWorldProp3D(const WorldProp &prop, const AtmosphereLighting &lighting, bool useShader, float timeSec)
{
    const Vector3 p = prop.position;
    const float s = prop.scale;
    switch (prop.kind)
    {
    case WorldPropKind::GrassTuft:
    {
        float sway = sinf(timeSec * 2.4f + p.x * 0.8f + p.z * 0.6f) * 0.06f;
        Color gBase = {46, 78, 42, 255};
        Color gCol = useShader ? gBase : ApplyAmbientLighting(gBase, lighting, 0.15f);
        DrawCube({p.x + sway, p.y + 0.22f * s, p.z}, 0.08f * s, 0.44f * s, 0.28f * s, gCol);
        DrawCube({p.x - sway * 0.7f, p.y + 0.20f * s, p.z + 0.06f}, 0.28f * s, 0.40f * s, 0.08f * s, gCol);
        break;
    }
    case WorldPropKind::RockCluster:
    {
        Color rBase = {76, 80, 88, 255};
        Color rCol = useShader ? rBase : ApplyAmbientLighting(rBase, lighting, 0.10f);
        DrawCube({p.x, p.y + 0.24f * s, p.z}, 0.64f * s, 0.48f * s, 0.56f * s, rCol);
        DrawCube({p.x + 0.28f * s, p.y + 0.14f * s, p.z - 0.18f * s}, 0.38f * s, 0.28f * s, 0.34f * s, rCol);
        break;
    }
    case WorldPropKind::Tombstone:
    {
        Color tBase = {88, 90, 98, 255};
        Color tCol = useShader ? tBase : ApplyAmbientLighting(tBase, lighting, 0.15f);
        DrawCube({p.x, p.y + 0.46f * s, p.z}, 0.52f * s, 0.92f * s, 0.16f * s, tCol);
        DrawCube({p.x, p.y + 0.94f * s, p.z}, 0.36f * s, 0.14f * s, 0.16f * s, tCol);
        break;
    }
    case WorldPropKind::MineBeam:
    {
        Color bBase = {76, 52, 34, 255};
        Color bCol = useShader ? bBase : ApplyAmbientLighting(bBase, lighting, 0.15f);
        DrawCube({p.x, p.y + 4.22f, p.z}, 2.15f, 0.26f, 0.32f, bCol);
        break;
    }
    case WorldPropKind::SeaStack:
    {
        Color sBase = {58, 64, 74, 255};
        Color sCol = useShader ? sBase : ApplyAmbientLighting(sBase, lighting, 0.05f);
        DrawCube({p.x, p.y + 3.2f * s, p.z}, 3.6f * s, 8.8f * s, 3.2f * s, sCol);
        DrawCube({p.x + 1.1f * s, p.y + 1.8f * s, p.z - 0.8f * s}, 2.4f * s, 5.4f * s, 2.2f * s, sCol);
        break;
    }
    case WorldPropKind::BonePile:
    {
        Color bBase = {206, 196, 174, 255};
        Color dBase = {152, 142, 124, 255};
        Color bCol = useShader ? bBase : ApplyAmbientLighting(bBase, lighting, 0.15f);
        Color dCol = useShader ? dBase : ApplyAmbientLighting(dBase, lighting, 0.10f);
        // Original procedural ossuary bone mound: 4 crisscrossed 3D bones + tilted skull
        static constexpr float BONE_YAW[4] = {18.0f, 74.0f, 132.0f, 205.0f};
        for (int i = 0; i < 4; ++i)
        {
            rlPushMatrix();
            rlTranslatef(p.x + (i - 1.5f) * 0.07f * s, p.y + (0.04f + i * 0.025f) * s, p.z + ((i % 2) ? 0.08f : -0.07f) * s);
            rlRotatef(prop.yawDeg + BONE_YAW[i], 0.0f, 1.0f, 0.0f);
            rlRotatef((i % 2 == 0) ? 10.0f : -12.0f, 0.0f, 0.0f, 1.0f);
            Color c = (i % 2 == 0) ? bCol : dCol;
            DrawCube({0.0f, 0.0f, 0.0f}, 0.48f * s, 0.055f * s, 0.055f * s, c);
            DrawSphere({-0.23f * s, 0.0f, 0.0f}, 0.048f * s, c);
            DrawSphere({0.23f * s, 0.0f, 0.0f}, 0.048f * s, c);
            rlPopMatrix();
        }
        // Small weathered skull perched atop the pile
        DrawSphere({p.x + 0.10f * s, p.y + 0.18f * s, p.z - 0.04f * s}, 0.115f * s, bCol);
        DrawCube({p.x + 0.10f * s, p.y + 0.11f * s, p.z + 0.04f * s}, 0.11f * s, 0.08f * s, 0.09f * s, dCol);
        break;
    }
    }
}

Mesh GenTerrainMeshForStyle(int styleId)
{
    constexpr int GRID = 72;
    constexpr float EXTENT = 72.0f;
    constexpr float STEP = (EXTENT * 2.0f) / static_cast<float>(GRID - 1);

    Mesh mesh{};
    mesh.vertexCount = GRID * GRID;
    mesh.triangleCount = (GRID - 1) * (GRID - 1) * 2;
    mesh.vertices = static_cast<float *>(MemAlloc(static_cast<unsigned int>(mesh.vertexCount * 3 * sizeof(float))));
    mesh.normals = static_cast<float *>(MemAlloc(static_cast<unsigned int>(mesh.vertexCount * 3 * sizeof(float))));
    mesh.texcoords = static_cast<float *>(MemAlloc(static_cast<unsigned int>(mesh.vertexCount * 2 * sizeof(float))));
    mesh.indices = static_cast<unsigned short *>(MemAlloc(static_cast<unsigned int>(mesh.triangleCount * 3 * sizeof(unsigned short))));

    for (int gz = 0; gz < GRID; ++gz)
    {
        for (int gx = 0; gx < GRID; ++gx)
        {
            int idx = gz * GRID + gx;
            float wx = -EXTENT + static_cast<float>(gx) * STEP;
            float wz = -EXTENT + static_cast<float>(gz) * STEP;
            float wy = GetTerrainHeightForStyle(styleId, wx, wz);

            mesh.vertices[idx * 3 + 0] = wx;
            mesh.vertices[idx * 3 + 1] = wy;
            mesh.vertices[idx * 3 + 2] = wz;

            float eps = 0.6f;
            float hL = GetTerrainHeightForStyle(styleId, wx - eps, wz);
            float hR = GetTerrainHeightForStyle(styleId, wx + eps, wz);
            float hD = GetTerrainHeightForStyle(styleId, wx, wz - eps);
            float hU = GetTerrainHeightForStyle(styleId, wx, wz + eps);
            Vector3 n = Vector3Normalize({hL - hR, 2.0f * eps, hD - hU});
            mesh.normals[idx * 3 + 0] = n.x;
            mesh.normals[idx * 3 + 1] = n.y;
            mesh.normals[idx * 3 + 2] = n.z;

            mesh.texcoords[idx * 2 + 0] = wx * 0.5f;
            mesh.texcoords[idx * 2 + 1] = wz * 0.5f;
        }
    }

    int ti = 0;
    for (int gz = 0; gz < GRID - 1; ++gz)
    {
        for (int gx = 0; gx < GRID - 1; ++gx)
        {
            unsigned short i0 = static_cast<unsigned short>(gz * GRID + gx);
            unsigned short i1 = static_cast<unsigned short>(gz * GRID + gx + 1);
            unsigned short i2 = static_cast<unsigned short>((gz + 1) * GRID + gx);
            unsigned short i3 = static_cast<unsigned short>((gz + 1) * GRID + gx + 1);

            mesh.indices[ti++] = i0;
            mesh.indices[ti++] = i2;
            mesh.indices[ti++] = i1;
            mesh.indices[ti++] = i1;
            mesh.indices[ti++] = i2;
            mesh.indices[ti++] = i3;
        }
    }

    UploadMesh(&mesh, false);
    return mesh;
}

Color GetOpenWorldBiomeColor(float x, float z, float y)
{
    // Base biome grass/earth tints (multiplied with floorTextures[1] in world.fs!)
    Vector3 grassCol = {0.42f, 0.56f, 0.38f};   // Lush coastal highland meadow
    Vector3 woodsCol = {0.26f, 0.42f, 0.25f};   // Deep mossy Mire Woods floor
    Vector3 cryptCol = {0.46f, 0.48f, 0.54f};   // Cold ashen slate around Sunken Crypt
    Vector3 quarryCol = {0.58f, 0.49f, 0.39f};  // Dusty ochre-slate excavated Quarry dirt
    Vector3 coastCol = {0.50f, 0.53f, 0.58f};   // Windswept gray coastal granite (North)
    Vector3 roadCol = {0.66f, 0.63f, 0.56f};    // Weathered cobblestone road & plaza

    float wWoods = Clamp((-x - 16.0f) / 24.0f, 0.0f, 1.0f);
    float wCrypt = Clamp((x - 18.0f) / 20.0f, 0.0f, 1.0f) * Clamp(1.0f - fabsf(z) / 34.0f, 0.0f, 1.0f);
    float wQuarry = Clamp((z - 18.0f) / 20.0f, 0.0f, 1.0f) * Clamp(1.0f - fabsf(x) / 34.0f, 0.0f, 1.0f);
    float wCoast = Clamp((-z - 22.0f) / 24.0f, 0.0f, 1.0f) * Clamp(1.0f - fabsf(x) / 42.0f, 0.0f, 1.0f);

    Vector3 col = grassCol;
    col = Vector3Lerp(col, woodsCol, wWoods * 0.90f);
    col = Vector3Lerp(col, cryptCol, wCrypt * 0.92f);
    col = Vector3Lerp(col, quarryCol, wQuarry * 0.90f);
    col = Vector3Lerp(col, coastCol, wCoast * 0.92f);

    // 4 Carved Cobblestone & Dirt Roads radiating N / E / S / W from Oakhaven Sanctuary
    float roadFactor = 0.0f;
    // Central Sanctuary Courtyard ring
    float hubR = sqrtf(x * x + z * z);
    roadFactor = fmaxf(roadFactor, Clamp(1.0f - (hubR - 10.5f) / 3.5f, 0.0f, 1.0f));
    // North Causeway to Lighthouse
    if (z <= 0.0f && z >= -52.0f)
        roadFactor = fmaxf(roadFactor, Clamp(1.0f - (fabsf(x) - 2.3f) / 1.8f, 0.0f, 1.0f));
    // East Flagstone Road to Sunken Crypt
    if (x >= 0.0f && x <= 34.0f)
        roadFactor = fmaxf(roadFactor, Clamp(1.0f - (fabsf(z) - 2.2f) / 1.7f, 0.0f, 1.0f));
    // South Quarry Wagon Road
    if (z >= 0.0f && z <= 36.0f)
        roadFactor = fmaxf(roadFactor, Clamp(1.0f - (fabsf(x) - 2.2f) / 1.7f, 0.0f, 1.0f));
    // West Winding Mire Trail
    if (x <= 0.0f && x >= -60.0f)
    {
        float trailZ = 2.0f * sinf(x * 0.13f);
        float trailDist = fabsf(z - trailZ);
        float wTrail = Clamp(1.0f - (trailDist - 1.8f) / 1.8f, 0.0f, 1.0f);
        roadFactor = fmaxf(roadFactor, wTrail * 0.72f);
    }

    Vector3 trailTint = (x < -14.0f) ? Vector3{0.52f, 0.44f, 0.34f} : roadCol;
    col = Vector3Lerp(col, trailTint, roadFactor * 0.88f);

    // Slight organic micro-variation + dark cliff shadowing on steep banks
    float n = 0.92f + 0.16f * sinf(x * 0.19f + 0.5f) * cosf(z * 0.21f - 0.3f);
    col = Vector3Scale(col, n);
    if (y < 0.25f)
        col = Vector3Lerp(col, Vector3{0.62f, 0.58f, 0.48f}, Clamp((0.25f - y) * 1.4f, 0.0f, 0.65f));

    return {
        ClampByte(static_cast<int>(col.x * 255.0f)),
        ClampByte(static_cast<int>(col.y * 255.0f)),
        ClampByte(static_cast<int>(col.z * 255.0f)),
        255};
}

[[maybe_unused]] Mesh GenOpenWorldChunkMesh(float minX, float minZ, float chunkSize)
{
    constexpr int GRID = 25;
    const float step = chunkSize / static_cast<float>(GRID - 1);

    Mesh mesh{};
    mesh.vertexCount = GRID * GRID;
    mesh.triangleCount = (GRID - 1) * (GRID - 1) * 2;
    mesh.vertices = static_cast<float *>(MemAlloc(static_cast<unsigned int>(mesh.vertexCount * 3 * sizeof(float))));
    mesh.normals = static_cast<float *>(MemAlloc(static_cast<unsigned int>(mesh.vertexCount * 3 * sizeof(float))));
    mesh.texcoords = static_cast<float *>(MemAlloc(static_cast<unsigned int>(mesh.vertexCount * 2 * sizeof(float))));
    mesh.colors = static_cast<unsigned char *>(MemAlloc(static_cast<unsigned int>(mesh.vertexCount * 4 * sizeof(unsigned char))));
    mesh.indices = static_cast<unsigned short *>(MemAlloc(static_cast<unsigned int>(mesh.triangleCount * 3 * sizeof(unsigned short))));

    for (int gz = 0; gz < GRID; ++gz)
    {
        for (int gx = 0; gx < GRID; ++gx)
        {
            int idx = gz * GRID + gx;
            float wx = minX + static_cast<float>(gx) * step;
            float wz = minZ + static_cast<float>(gz) * step;
            float wy = GetOpenWorldHeight(wx, wz);

            mesh.vertices[idx * 3 + 0] = wx;
            mesh.vertices[idx * 3 + 1] = wy;
            mesh.vertices[idx * 3 + 2] = wz;

            float eps = 0.65f;
            float hL = GetOpenWorldHeight(wx - eps, wz);
            float hR = GetOpenWorldHeight(wx + eps, wz);
            float hD = GetOpenWorldHeight(wx, wz - eps);
            float hU = GetOpenWorldHeight(wx, wz + eps);
            Vector3 n = Vector3Normalize({hL - hR, 2.0f * eps, hD - hU});
            mesh.normals[idx * 3 + 0] = n.x;
            mesh.normals[idx * 3 + 1] = n.y;
            mesh.normals[idx * 3 + 2] = n.z;

            mesh.texcoords[idx * 2 + 0] = wx * 0.5f;
            mesh.texcoords[idx * 2 + 1] = wz * 0.5f;

            Color vc = GetOpenWorldBiomeColor(wx, wz, wy);
            mesh.colors[idx * 4 + 0] = vc.r;
            mesh.colors[idx * 4 + 1] = vc.g;
            mesh.colors[idx * 4 + 2] = vc.b;
            mesh.colors[idx * 4 + 3] = 255;
        }
    }

    int ti = 0;
    for (int gz = 0; gz < GRID - 1; ++gz)
    {
        for (int gx = 0; gx < GRID - 1; ++gx)
        {
            unsigned short i0 = static_cast<unsigned short>(gz * GRID + gx);
            unsigned short i1 = static_cast<unsigned short>(gz * GRID + gx + 1);
            unsigned short i2 = static_cast<unsigned short>((gz + 1) * GRID + gx);
            unsigned short i3 = static_cast<unsigned short>((gz + 1) * GRID + gx + 1);

            mesh.indices[ti++] = i0;
            mesh.indices[ti++] = i2;
            mesh.indices[ti++] = i1;
            mesh.indices[ti++] = i1;
            mesh.indices[ti++] = i2;
            mesh.indices[ti++] = i3;
        }
    }

    UploadMesh(&mesh, false);
    return mesh;
}

void DrawTideAnchor3D(const TideAnchor &anchor, const AtmosphereLighting &lighting, bool useShader)
{
    const Vector3 p = anchor.position;
    Color stoneBase = {58, 60, 72, 255};
    Color ironBase = {36, 36, 44, 255};
    Color stone = useShader ? stoneBase : ApplyAmbientLighting(stoneBase, lighting, 0.25f);
    Color iron = useShader ? ironBase : ApplyAmbientLighting(ironBase, lighting, 0.35f);

    DrawCylinder({p.x, p.y, p.z}, 0.92f, 1.05f, 0.32f, 8, stone);
    DrawCylinder({p.x, p.y + 0.32f, p.z}, 0.55f, 0.72f, 0.45f, 8, iron);
    if (!anchor.destroyed)
    {
        for (int i = 0; i < 4; ++i)
        {
            float ang = static_cast<float>(i) * (PI * 0.5f);
            DrawCube({p.x + cosf(ang) * 0.62f, p.y + 1.35f, p.z + sinf(ang) * 0.62f}, 0.16f, 1.65f, 0.16f, iron);
        }
    }
}

void TryLoadNormalizedModel(const char *path, float targetHeight, const LightingSystem &lightingSys,
                            NormalizedModel &out)
{
    out = {};
    if (!FileExists(path))
        return;
    Model m = LoadModel(path);
    if (m.meshCount > 0)
    {
        BoundingBox bb = GetModelBoundingBox(m);
        float height = fmaxf(0.001f, bb.max.y - bb.min.y);
        out.scale = targetHeight / height;
        out.yOffset = -bb.min.y * out.scale;
        if (lightingSys.ready)
            ApplyLightingShaderToModel(lightingSys, m);
        out.model = m;
        out.loaded = true;
    }
}

void DrawNormalizedModel(const NormalizedModel &nm, Vector3 pos, float yawDeg, float extraScale, Color tint)
{
    if (!nm.loaded)
        return;
    float s = nm.scale * extraScale;
    Vector3 drawPos = {pos.x, pos.y + nm.yOffset * extraScale, pos.z};
    DrawModelEx(nm.model, drawPos, {0.0f, 1.0f, 0.0f}, yawDeg, {s, s, s}, tint);
}

void TryLoadModularModel(const char *path, float targetSpanXZ, float targetHeightY, bool alignTopToZero,
                         const LightingSystem &lightingSys, ModularModel &out)
{
    out = {};
    if (!FileExists(path))
        return;
    Model m = LoadModel(path);
    if (m.meshCount > 0)
    {
        BoundingBox bb = GetModelBoundingBox(m);
        float spanX = fmaxf(0.001f, bb.max.x - bb.min.x);
        float spanY = fmaxf(0.001f, bb.max.y - bb.min.y);
        float spanZ = fmaxf(0.001f, bb.max.z - bb.min.z);
        float spanXZ = fmaxf(spanX, spanZ);

        float sXZ = targetSpanXZ / spanXZ;
        float sY = (targetHeightY > 0.0f) ? (targetHeightY / spanY) : sXZ;
        out.scale = {sXZ, sY, sXZ};
        out.yOffset = alignTopToZero ? (-bb.max.y * sY) : (-bb.min.y * sY);

        if (lightingSys.ready)
            ApplyLightingShaderToModel(lightingSys, m);
        out.model = m;
        out.loaded = true;
    }
}

void DrawModularModel(const ModularModel &mm, Vector3 pos, float yawDeg, Color tint)
{
    if (!mm.loaded)
        return;
    Vector3 drawPos = {pos.x, pos.y + mm.yOffset, pos.z};
    DrawModelEx(mm.model, drawPos, {0.0f, 1.0f, 0.0f}, yawDeg, mm.scale, tint);
}

void DrawFloorSwitch3D(const FloorSwitch &sw, const AtmosphereLighting &lighting, bool useShader)
{
    const Vector3 p = sw.position;
    Color rimBase = {74, 76, 86, 255};
    Color plateBase = sw.isPressed ? Color{215, 170, 68, 255} : Color{86, 132, 165, 255};
    Color rim = useShader ? rimBase : ApplyAmbientLighting(rimBase, lighting, 0.25f);
    Color plate = useShader ? plateBase : ApplyAmbientLighting(plateBase, lighting, 0.55f);
    float drop = sw.pressAnim * 0.055f;
    DrawCube({p.x, p.y + 0.03f, p.z}, 1.32f, 0.06f, 1.32f, rim);
    DrawCube({p.x, p.y + 0.085f - drop, p.z}, 0.96f, 0.09f, 0.96f, plate);
}

void DrawFireballTarget3D(const FireballTarget &ft, const AtmosphereLighting &lighting, bool useShader)
{
    const Vector3 p = ft.position;
    Color stoneBase = {68, 70, 82, 255};
    Color ironBase = {46, 44, 52, 255};
    Color stone = useShader ? stoneBase : ApplyAmbientLighting(stoneBase, lighting, 0.25f);
    Color iron = useShader ? ironBase : ApplyAmbientLighting(ironBase, lighting, 0.35f);
    // Tall runic brazier obelisk awaiting Ember Staff fireball ignition
    DrawCube({p.x, p.y + 0.14f, p.z}, 0.90f, 0.28f, 0.90f, stone);
    DrawCube({p.x, p.y + 0.96f, p.z}, 0.38f, 1.38f, 0.38f, stone);
    DrawCube({p.x, p.y + 1.72f, p.z}, 0.68f, 0.18f, 0.68f, iron);
}

void DrawLoreTablet3D(const LoreTablet &tablet, const AtmosphereLighting &lighting, bool useShader)
{
    const Vector3 p = tablet.position;
    Color plinthCol = useShader ? Color{82, 84, 94, 255} : ApplyAmbientLighting({82, 84, 94, 255}, lighting, 0.25f);
    Color slateCol = useShader ? Color{44, 48, 60, 255} : ApplyAmbientLighting({44, 48, 60, 255}, lighting, 0.25f);
    DrawCube({p.x, p.y + 0.12f, p.z}, 0.84f, 0.24f, 0.44f, plinthCol);
    DrawCube({p.x, p.y + 0.88f, p.z}, 0.62f, 1.32f, 0.18f, slateCol);
    DrawCube({p.x, p.y + 1.58f, p.z}, 0.48f, 0.10f, 0.20f, plinthCol);
}

void DrawSpikeTrap3D(const SpikeTrap &trap, const AtmosphereLighting &lighting, bool useShader, int styleId)
{
    const Vector3 p = trap.position;
    if (styleId == 1)
    {
        // Mire Woods: Goblin mud-and-bramble pit trap with sharpened wooden punji stakes!
        Color coverBase = trap.isWarning ? Color{128, 72, 34, 255} : Color{56, 48, 32, 255};
        Color coverCol = useShader ? coverBase : ApplyAmbientLighting(coverBase, lighting, trap.isWarning ? 0.35f : 0.0f);
        DrawCube({p.x, p.y + 0.02f, p.z}, 1.56f, 0.04f, 1.56f, coverCol);
        if (trap.isActive || trap.isWarning)
        {
            float spikeH = trap.isActive ? 0.88f : 0.16f;
            Color woodBase = trap.isActive ? Color{156, 114, 68, 255} : Color{118, 78, 44, 255};
            Color wood = useShader ? woodBase : ApplyAmbientLighting(woodBase, lighting, 0.30f);
            static constexpr float OFF[3] = {-0.46f, 0.0f, 0.46f};
            for (float ox : OFF)
                for (float oz : OFF)
                    DrawCylinder({p.x + ox, p.y, p.z + oz}, 0.01f, 0.065f, spikeH, 6, wood);
        }
        return;
    }

    Color grateBase = trap.isWarning ? Color{145, 58, 38, 255} : Color{46, 48, 54, 255};
    Color grateCol = useShader ? grateBase : ApplyAmbientLighting(grateBase, lighting, trap.isWarning ? 0.45f : 0.0f);
    DrawCube({p.x, p.y + 0.015f, p.z}, 1.62f, 0.03f, 1.62f, grateCol);

    if (trap.isActive || trap.isWarning)
    {
        float spikeH = trap.isActive ? 0.92f : 0.16f;
        Color steelBase = trap.isActive ? Color{198, 204, 214, 255} : Color{165, 95, 75, 255};
        Color steel = useShader ? steelBase : ApplyAmbientLighting(steelBase, lighting, 0.35f);
        static constexpr float OFF[3] = {-0.48f, 0.0f, 0.48f};
        for (float ox : OFF)
        {
            for (float oz : OFF)
            {
                DrawCube({p.x + ox, p.y + spikeH * 0.5f, p.z + oz}, 0.08f, spikeH, 0.08f, steel);
            }
        }
    }
}

void DrawChest3D(const Chest &chest, const AtmosphereLighting &lighting, bool useShader)
{
    const Vector3 p = chest.position;
    Color woodBase = chest.isSecret ? Color{94, 46, 88, 255} : Color{108, 66, 36, 255};
    Color darkWoodBase = chest.isSecret ? Color{64, 30, 60, 255} : Color{74, 44, 24, 255};
    Color bandBase = chest.isSecret ? Color{255, 204, 102, 255} : Color{216, 174, 68, 255};
    Color darkIn = {24, 18, 16, 255};

    Color wood = useShader ? woodBase : ApplyAmbientLighting(woodBase, lighting, 0.35f);
    Color darkWood = useShader ? darkWoodBase : ApplyAmbientLighting(darkWoodBase, lighting, 0.25f);
    Color band = useShader ? bandBase : ApplyAmbientLighting(bandBase, lighting, 0.65f);

    // Lower chest body + dark rim + golden straps & corner trim
    DrawCube({p.x, p.y + 0.21f, p.z}, 0.88f, 0.42f, 0.58f, wood);
    DrawCube({p.x, p.y + 0.04f, p.z}, 0.92f, 0.08f, 0.62f, darkWood);
    DrawCube({p.x - 0.33f, p.y + 0.22f, p.z}, 0.08f, 0.44f, 0.61f, band);
    DrawCube({p.x + 0.33f, p.y + 0.22f, p.z}, 0.08f, 0.44f, 0.61f, band);
    DrawCube({p.x, p.y + 0.415f, p.z}, 0.74f, 0.04f, 0.44f, darkIn);

    // Smoothly hinged arched lid swinging open from 0 deg to -84 deg as chest.openAnim rises 0 -> 1!
    float t = Clamp(chest.openAnim, 0.0f, 1.0f);
    float eased = 1.0f - powf(1.0f - t, 3.0f);
    float lidAngle = -84.0f * eased;

    rlPushMatrix();
    rlTranslatef(p.x, p.y + 0.42f, p.z - 0.29f);
    rlRotatef(lidAngle, 1.0f, 0.0f, 0.0f);
    DrawCube({0.0f, 0.08f, 0.29f}, 0.90f, 0.16f, 0.60f, wood);
    DrawCube({0.0f, 0.17f, 0.29f}, 0.80f, 0.07f, 0.44f, darkWood);
    DrawCube({-0.33f, 0.10f, 0.29f}, 0.085f, 0.18f, 0.62f, band);
    DrawCube({0.33f, 0.10f, 0.29f}, 0.085f, 0.18f, 0.62f, band);
    DrawCube({0.0f, 0.02f, 0.595f}, 0.15f, 0.15f, 0.05f, band); // Front golden lock clasp
    rlPopMatrix();
}

void DrawSecretWall3D(const SecretWall &sw, const ZoneTheme &theme, const AtmosphereLighting &lighting, bool useShader)
{
    if (sw.isBroken)
        return;

    Vector3 size = {
        sw.box.max.x - sw.box.min.x,
        sw.box.max.y - sw.box.min.y,
        sw.box.max.z - sw.box.min.z};
    Vector3 center = {
        (sw.box.min.x + sw.box.max.x) * 0.5f,
        (sw.box.min.y + sw.box.max.y) * 0.5f,
        (sw.box.min.z + sw.box.max.z) * 0.5f};

    // Subtle weathered tint so observant explorers spot the cracked wall
    Color crackedTint = {
        static_cast<unsigned char>(std::max(0, static_cast<int>(theme.wallColor.r) - 10)),
        static_cast<unsigned char>(std::max(0, static_cast<int>(theme.wallColor.g) - 12)),
        static_cast<unsigned char>(std::max(0, static_cast<int>(theme.wallColor.b) - 16)),
        255};
    Color fill = useShader ? crackedTint : ApplyAmbientLighting(crackedTint, lighting, 0.15f);
    DrawCube(center, size.x, size.y, size.z, fill);
    Color seamCol = (sw.hp <= 1) ? Color{255, 195, 70, 255} : Color{175, 145, 95, 255};
    DrawCubeWires(center, size.x + 0.01f, size.y + 0.01f, size.z + 0.01f, seamCol);
}

void FinalizeZoneFeatures(World &world, Vector3 playerSpawnPos, int zoneIndex)
{
    const NavGrid &grid = world.navGrid;
    if (grid.width <= 4 || grid.height <= 4)
        return;

    // 1. Mark isolated interior wall columns (pillars / forest trees / mine supports)
    world.wallIsPillar.assign(world.wallObstacles.size(), 0);
    for (size_t i = 0; i < world.wallObstacles.size(); ++i)
    {
        Vector3 c = {(world.wallObstacles[i].min.x + world.wallObstacles[i].max.x) * 0.5f,
                     0.0f,
                     (world.wallObstacles[i].min.z + world.wallObstacles[i].max.z) * 0.5f};
        int gx = 0, gy = 0;
        WorldToGrid(grid, c, gx, gy);
        if (gx > 0 && gx < grid.width - 1 && gy > 0 && gy < grid.height - 1)
        {
            int walkN = 0;
            if (IsWalkable(grid, gx + 1, gy))
                walkN++;
            if (IsWalkable(grid, gx - 1, gy))
                walkN++;
            if (IsWalkable(grid, gx, gy + 1))
                walkN++;
            if (IsWalkable(grid, gx, gy - 1))
                walkN++;
            if (walkN >= 3)
                world.wallIsPillar[i] = 1;
        }
    }

    // 2. Promote 1-2 deep non-Boss guardians to Elite Champions
    std::vector<size_t> eliteCandidates;
    for (size_t i = 0; i < world.enemies.size(); ++i)
    {
        if (world.enemies[i].type == EnemyType::Boss)
            continue;
        if (Vector3Distance(world.enemies[i].position, playerSpawnPos) >= 8.0f)
            eliteCandidates.push_back(i);
    }
    std::sort(eliteCandidates.begin(), eliteCandidates.end(),
              [&](size_t a, size_t b)
              {
                  auto score = [&](const Enemy &e) -> float
                  {
                      float s = Vector3Distance(e.position, playerSpawnPos);
                      if (e.type == EnemyType::CursedGuard || e.type == EnemyType::ShadowWraith)
                          s += 7.0f;
                      return s;
                  };
                  return score(world.enemies[a]) > score(world.enemies[b]);
              });

    int elitesSpawned = 0;
    for (size_t idx : eliteCandidates)
    {
        if (elitesSpawned >= 2)
            break;
        bool tooClose = false;
        for (size_t j = 0; j < world.enemies.size(); ++j)
        {
            if (world.enemies[j].isElite &&
                Vector3Distance(world.enemies[idx].position, world.enemies[j].position) < 9.0f)
            {
                tooClose = true;
                break;
            }
        }
        if (!tooClose)
        {
            PromoteEnemyToElite(world.enemies[idx]);
            elitesSpawned++;
        }
    }

    // Record initial enemy spawn roster so dying respawns zone guardians (classic Souls tension!)
    world.enemySpawns.clear();
    for (const auto &e : world.enemies)
        world.enemySpawns.push_back({e.position, e.type, e.isElite});

    // 3. Assign sequential lore IDs (zoneIndex * 3 + 0..2) sorted by distance from player spawn
    std::sort(world.loreTablets.begin(), world.loreTablets.end(),
              [&](const LoreTablet &a, const LoreTablet &b)
              { return Vector3DistanceSqr(a.position, playerSpawnPos) < Vector3DistanceSqr(b.position, playerSpawnPos); });
    for (size_t i = 0; i < world.loreTablets.size(); ++i)
        world.loreTablets[i].loreId = zoneIndex * 3 + std::min(2, static_cast<int>(i));

    // 4. Align every Portal gateway cleanly to its surrounding walls/corridor (stationary 3D orientation!)
    for (auto &portal : world.portals)
    {
        int px = 0, py = 0;
        WorldToGrid(grid, portal.position, px, py);
        bool wallL = !IsWalkable(grid, px - 1, py);
        bool wallR = !IsWalkable(grid, px + 1, py);
        bool wallU = !IsWalkable(grid, px, py - 1);
        bool wallD = !IsWalkable(grid, px, py + 1);

        if (wallL && wallR && !(wallU && wallD))
            portal.yawDeg = 0.0f; // Corridor runs North-South -> arch faces ±Z
        else if (wallU && wallD && !(wallL && wallR))
            portal.yawDeg = 90.0f; // Corridor runs East-West -> arch faces ±X
        else if ((wallL || wallR) && !wallU && !wallD)
            portal.yawDeg = 90.0f; // Placed flush alongside East/West wall -> faces into chamber
        else
            portal.yawDeg = 0.0f;
    }

    // 4b. Align every Locked Door cleanly to its corridor axis so doorModel.glb faces players!
    for (auto &door : world.doors)
    {
        bool wallL = !IsWalkable(grid, door.gridX - 1, door.gridY);
        bool wallR = !IsWalkable(grid, door.gridX + 1, door.gridY);
        bool wallU = !IsWalkable(grid, door.gridX, door.gridY - 1);
        bool wallD = !IsWalkable(grid, door.gridX, door.gridY + 1);
        if (wallU && wallD && !(wallL && wallR))
            door.yawDeg = 90.0f;
        else
            door.yawDeg = 0.0f;
    }

    // 5. Friendly NPC removed per user preference

    // 6. Place Discoverable Sacred Ember Staff Altar in Zone 0 (Sunken Crypt)
    if (zoneIndex == 0)
    {
        Vector3 bestAltar{};
        float bestScore = -1e9f;
        for (int y = 2; y < grid.height - 2; ++y)
        {
            for (int x = 2; x < grid.width - 2; ++x)
            {
                if (!IsWalkable(grid, x, y))
                    continue;
                Vector3 pos = GridToWorld(grid, x, y);
                float dSpawn = Vector3Distance(pos, playerSpawnPos);
                if (dSpawn < 8.0f || dSpawn > 18.0f)
                    continue;
                bool crowded = false;
                for (const auto &b : world.braziers)
                    if (Vector3Distance(pos, b.position) < 2.6f)
                        crowded = true;
                for (const auto &c : world.chests)
                    if (Vector3Distance(pos, c.position) < 2.6f)
                        crowded = true;
                for (const auto &pr : world.portals)
                    if (Vector3Distance(pos, pr.position) < 3.0f)
                        crowded = true;
                if (crowded)
                    continue;
                int wallN = (!IsWalkable(grid, x + 1, y)) + (!IsWalkable(grid, x - 1, y)) +
                            (!IsWalkable(grid, x, y + 1)) + (!IsWalkable(grid, x, y - 1));
                float score = static_cast<float>(wallN) * 3.0f - fabsf(dSpawn - 12.0f);
                if (score > bestScore)
                {
                    bestScore = score;
                    bestAltar = pos;
                }
            }
        }
        if (bestScore > -1e8f)
        {
            world.hasStaffAltar = true;
            world.staffAltarTaken = false;
            world.staffAltarPos = bestAltar;
        }
    }

    // 7. Populate Breakable Wooden Crates/Barrels & Decorative World Props so every realm feels handcrafted
    for (int y = 1; y < grid.height - 1; ++y)
    {
        for (int x = 1; x < grid.width - 1; ++x)
        {
            if (!IsWalkable(grid, x, y))
                continue;
            Vector3 pos = GridToWorld(grid, x, y);
            if (Vector3Distance(pos, playerSpawnPos) < 4.5f)
                continue;
            if (world.hasKeeperNpc && Vector3Distance(pos, world.keeperPos) < 2.6f)
                continue;
            if (world.hasStaffAltar && Vector3Distance(pos, world.staffAltarPos) < 2.6f)
                continue;

            bool nearObj = false;
            for (const auto &b : world.braziers)
                if (Vector3Distance(pos, b.position) < 2.4f)
                    nearObj = true;
            for (const auto &c : world.chests)
                if (Vector3Distance(pos, c.position) < 2.4f)
                    nearObj = true;
            for (const auto &pr : world.portals)
                if (Vector3Distance(pos, pr.position) < 2.6f)
                    nearObj = true;
            for (const auto &t : world.spikeTraps)
                if (Vector3Distance(pos, t.position) < 2.2f)
                    nearObj = true;
            for (const auto &d : world.doors)
                if (Vector3Distance(pos, d.position) < 2.5f)
                    nearObj = true;
            if (nearObj)
                continue;

            int wallN = (!IsWalkable(grid, x + 1, y)) + (!IsWalkable(grid, x - 1, y)) +
                        (!IsWalkable(grid, x, y + 1)) + (!IsWalkable(grid, x, y - 1));
            unsigned int h = PixelHash(x, y, zoneIndex * 97 + 19);

            // Breakable crates/barrels tucked along walls (up to 10 per zone)
            if (wallN >= 1 && world.breakables.size() < 10 && (h % 11) == 0)
            {
                bool spaced = true;
                for (const auto &bp : world.breakables)
                    if (Vector3Distance(pos, bp.position) < 4.2f)
                        spaced = false;
                if (spaced)
                {
                    Vector3 bpPos = {pos.x + (static_cast<float>((h >> 4) % 7) - 3.0f) * 0.14f,
                                     0.0f,
                                     pos.z + (static_cast<float>((h >> 8) % 7) - 3.0f) * 0.14f};
                    world.breakables.push_back({bpPos, ((h >> 2) & 1) != 0, false});
                    continue;
                }
            }

            // Environmental dressing props tailored to each realm
            if (zoneIndex == 1 && (h % 3) == 0)
            {
                Vector3 gp = {pos.x + (static_cast<float>(h % 9) - 4.0f) * 0.22f,
                              0.0f,
                              pos.z + (static_cast<float>((h >> 5) % 9) - 4.0f) * 0.22f};
                WorldPropKind pk = ((h % 9) == 0 && wallN >= 1) ? WorldPropKind::RockCluster : WorldPropKind::GrassTuft;
                world.props.push_back({gp, 0.85f + static_cast<float>(h % 5) * 0.12f, 0.0f, pk});
            }
            else if (zoneIndex == 0 && wallN >= 1 && (h % 9) == 0)
            {
                WorldPropKind pk = ((h & 2) != 0) ? WorldPropKind::BonePile : WorldPropKind::RockCluster;
                world.props.push_back({{pos.x + 0.45f, 0.0f, pos.z - 0.35f}, 0.90f, static_cast<float>((h % 12) * 30), pk});
            }
            else if (zoneIndex == 2 && (h % 7) == 0)
            {
                WorldPropKind pk = ((h & 4) != 0) ? WorldPropKind::MineBeam
                                                  : (((h & 2) != 0) ? WorldPropKind::BonePile : WorldPropKind::RockCluster);
                world.props.push_back({pos, 1.0f, static_cast<float>((h % 12) * 30), pk});
            }
            else if (zoneIndex == 3 && wallN >= 1 && (h % 6) == 0)
            {
                world.props.push_back({{pos.x + 0.38f, 0.0f, pos.z + 0.32f}, 0.95f, 0.0f, WorldPropKind::RockCluster});
            }
        }
    }

    // 7b. Place 1 Pushable-Crate + Floor-Switch Dungeon Puzzle in Crypt (Zone 0) & Mine (Zone 2)
    if (zoneIndex == 0 || zoneIndex == 2)
    {
        bool placed = false;
        for (int y = 2; y < grid.height - 2 && !placed; ++y)
        {
            for (int x = 2; x < grid.width - 2 && !placed; ++x)
            {
                // Require an open 3x2 floor patch so the player can push the crate freely onto the switch
                if (!IsWalkable(grid, x, y) || !IsWalkable(grid, x + 1, y) ||
                    !IsWalkable(grid, x - 1, y) || !IsWalkable(grid, x, y + 1) ||
                    !IsWalkable(grid, x + 1, y + 1))
                    continue;
                Vector3 swPos = GridToWorld(grid, x + 1, y);
                Vector3 boxPos = GridToWorld(grid, x, y);
                Vector3 rewPos = GridToWorld(grid, x + 1, y + 1);
                if (Vector3Distance(boxPos, playerSpawnPos) < 6.5f)
                    continue;
                bool busy = false;
                for (const auto &b : world.braziers)
                    if (Vector3Distance(boxPos, b.position) < 2.8f || Vector3Distance(swPos, b.position) < 2.8f)
                        busy = true;
                for (const auto &c : world.chests)
                    if (Vector3Distance(boxPos, c.position) < 2.8f || Vector3Distance(swPos, c.position) < 2.8f)
                        busy = true;
                for (const auto &pr : world.portals)
                    if (Vector3Distance(boxPos, pr.position) < 3.2f || Vector3Distance(swPos, pr.position) < 3.2f)
                        busy = true;
                if (world.hasStaffAltar &&
                    (Vector3Distance(boxPos, world.staffAltarPos) < 3.0f || Vector3Distance(swPos, world.staffAltarPos) < 3.0f))
                    busy = true;
                if (busy)
                    continue;

                world.pushBoxes.push_back({boxPos, boxPos, 0.0f});
                world.floorSwitches.push_back({swPos, rewPos, 0.0f, false, false});
                placed = true;
            }
        }
    }

    // 7c. Place 1 Fireball-Target Runic Brazier in Mire Woods (Zone 1) & Abandoned Mine (Zone 2)
    if (zoneIndex == 1 || zoneIndex == 2)
    {
        bool placed = false;
        for (int y = grid.height - 3; y >= 2 && !placed; --y)
        {
            for (int x = grid.width - 3; x >= 2 && !placed; --x)
            {
                if (!IsWalkable(grid, x, y) || !IsWalkable(grid, x, y - 1))
                    continue;
                Vector3 pos = GridToWorld(grid, x, y);
                Vector3 rew = GridToWorld(grid, x, y - 1);
                if (Vector3Distance(pos, playerSpawnPos) < 9.5f)
                    continue;
                bool busy = false;
                for (const auto &b : world.braziers)
                    if (Vector3Distance(pos, b.position) < 3.0f)
                        busy = true;
                for (const auto &pr : world.portals)
                    if (Vector3Distance(pos, pr.position) < 3.5f)
                        busy = true;
                for (const auto &sw : world.floorSwitches)
                    if (Vector3Distance(pos, sw.position) < 4.5f)
                        busy = true;
                if (busy)
                    continue;
                world.fireballTargets.push_back({pos, rew, false});
                placed = true;
            }
        }
    }

    // Offshore coastal Sea Stacks rising out of the roaring black Nighttide ocean (outdoor zones!)
    if (zoneIndex == 1 || zoneIndex == 3)
    {
        static constexpr float STACK_COORDS[10][3] = {
            {-38.0f, -2.0f, -32.0f}, {36.0f, -2.0f, -28.0f}, {-42.0f, -2.0f, 8.0f},
            {44.0f, -2.0f, 14.0f}, {-34.0f, -2.0f, 38.0f}, {32.0f, -2.0f, 40.0f},
            {-18.0f, -2.0f, -44.0f}, {22.0f, -2.0f, -42.0f}, {0.0f, -2.0f, 46.0f},
            {-48.0f, -2.0f, -12.0f}};
        for (int i = 0; i < 10; ++i)
        {
            float sc = 0.85f + static_cast<float>(i % 4) * 0.32f;
            world.props.push_back({{STACK_COORDS[i][0], STACK_COORDS[i][1], STACK_COORDS[i][2]},
                                   sc, 0.0f, WorldPropKind::SeaStack});
        }
    }

    // 8. Ground-snap all outdoor entities smoothly onto the 3D rolling Heightmap Terrain!
    auto snapY = [&](Vector3 &v)
    {
        v.y = GetTerrainHeightForStyle(zoneIndex, v.x, v.z);
    };
    for (auto &e : world.enemies)
    {
        snapY(e.position);
        snapY(e.spawnPos);
    }
    for (auto &rec : world.enemySpawns)
        snapY(rec.position);
    for (auto &d : world.doors)
    {
        snapY(d.position);
        d.box = CreateWorldAABB({d.position.x, d.position.y - 0.5f, d.position.z}, {BLOCK_SIZE, WALL_HEIGHT + 1.0f, BLOCK_SIZE});
    }
    for (auto &b : world.braziers)
        snapY(b.position);
    for (auto &c : world.chests)
        snapY(c.position);
    for (auto &pk : world.pickups)
        snapY(pk.position);
    for (auto &pr : world.portals)
        snapY(pr.position);
    for (auto &tb : world.loreTablets)
        snapY(tb.position);
    for (auto &st : world.spikeTraps)
        snapY(st.position);
    for (auto &bp : world.breakables)
        snapY(bp.position);
    for (auto &wp : world.props)
        if (wp.kind != WorldPropKind::SeaStack)
            snapY(wp.position);
    for (auto &pb : world.pushBoxes)
    {
        snapY(pb.position);
        snapY(pb.startPos);
    }
    for (auto &sw : world.floorSwitches)
    {
        snapY(sw.position);
        snapY(sw.rewardPos);
    }
    for (auto &ft : world.fireballTargets)
    {
        snapY(ft.position);
        snapY(ft.rewardPos);
    }
    if (world.hasKeeperNpc)
        snapY(world.keeperPos);
    if (world.hasStaffAltar)
        snapY(world.staffAltarPos);

    // 9. Build a true 3D Multi-Level Mezzanine Balcony + 9-Step Staircase in EVERY Zone!
    // Automatically locates an unobstructed 3x2 open hall so players can climb stairs, walk underneath,
    // fight from high ground, and claim an elevated 2nd-floor Relic Chest!
    {
        bool built = false;
        const bool woodStyle = (zoneIndex == 1 || zoneIndex == 2);
        for (int y = 2; y < grid.height - 3 && !built; ++y)
        {
            for (int x = 2; x < grid.width - 4 && !built; ++x)
            {
                bool allOpen = true;
                for (int dy = 0; dy < 2 && allOpen; ++dy)
                    for (int dx = 0; dx < 3 && allOpen; ++dx)
                        if (!IsWalkable(grid, x + dx, y + dy))
                            allOpen = false;
                if (!allOpen)
                    continue;

                Vector3 pOrigin = GridToWorld(grid, x, y);
                Vector3 pMid = GridToWorld(grid, x + 1, y);
                Vector3 stairMid = GridToWorld(grid, x + 2, y);
                if (Vector3Distance(pMid, playerSpawnPos) < 5.5f)
                    continue;

                bool busy = false;
                auto checkBusy = [&](Vector3 pt, float minR)
                {
                    if (Vector3Distance(pOrigin, pt) < minR || Vector3Distance(pMid, pt) < minR ||
                        Vector3Distance(stairMid, pt) < minR)
                        busy = true;
                };
                for (const auto &b : world.braziers)
                    checkBusy(b.position, 2.8f);
                for (const auto &pr : world.portals)
                    checkBusy(pr.position, 3.2f);
                for (const auto &d : world.doors)
                    checkBusy(d.position, 3.0f);
                for (const auto &t : world.spikeTraps)
                    checkBusy(t.position, 2.6f);
                for (const auto &sw : world.floorSwitches)
                    checkBusy(sw.position, 3.2f);
                for (const auto &pb : world.pushBoxes)
                    checkBusy(pb.position, 3.0f);
                for (const auto &ft : world.fireballTargets)
                    checkBusy(ft.position, 3.0f);
                if (world.hasKeeperNpc)
                    checkBusy(world.keeperPos, 3.2f);
                if (world.hasStaffAltar)
                    checkBusy(world.staffAltarPos, 3.0f);
                if (busy)
                    continue;

                float baseY = GetTerrainHeightForStyle(zoneIndex, pMid.x, pMid.z);
                float deckTopY = baseY + 2.15f;
                float slabThick = 0.24f;

                // Elevated 2nd-floor platform spanning tiles (x..x+1, y..y+1) with 1.91m walk-under headroom!
                WalkablePlatform plat{};
                plat.box.min = {pOrigin.x - 0.85f, deckTopY - slabThick, pOrigin.z - 0.85f};
                plat.box.max = {pMid.x + 0.85f, deckTopY, pOrigin.z + 2.85f};
                plat.groundBaseY = baseY;
                plat.isWood = woodStyle;
                world.platforms.push_back(plat);

                // Smooth 9-step staircase rising West (-X, climbAxis = 1) directly onto the 2nd-floor deck!
                StairRamp stair{};
                stair.minPos = {plat.box.max.x - 0.05f, baseY, pOrigin.z - 0.72f};
                stair.maxPos = {plat.box.max.x + 2.45f, deckTopY, pOrigin.z + 0.88f};
                stair.climbAxis = 1; // climbs from maxX -> minX
                stair.stepCount = 9;
                stair.isWood = woodStyle;
                world.stairRamps.push_back(stair);

                // Elevated High-Ground Relic Chest perched on top of the 2nd-floor mezzanine!
                Vector3 chestPos = {pOrigin.x + 0.65f, deckTopY, pOrigin.z + 1.45f};
                world.chests.push_back({chestPos, false, true, 0.0f});
                built = true;
            }
        }
    }

    // 10. Place 1 Cursed Tide Anchor inside Zones 0 (Crypt), 1 (Mire Woods) & 2 (Abandoned Mine)!
    // Breaking all 3 Tide Anchors across the realms shatters Ser Aldric's Nighttide Ward in Zone 3!
    if (zoneIndex >= 0 && zoneIndex <= 2)
    {
        Vector3 bestAnchor{};
        float bestScore = -1e9f;
        for (int y = 2; y < grid.height - 2; ++y)
        {
            for (int x = 2; x < grid.width - 2; ++x)
            {
                if (!IsWalkable(grid, x, y))
                    continue;
                Vector3 pos = GridToWorld(grid, x, y);
                float dSpawn = Vector3Distance(pos, playerSpawnPos);
                if (dSpawn < 10.0f)
                    continue;

                bool busy = false;
                for (const auto &b : world.braziers)
                    if (Vector3Distance(pos, b.position) < 3.2f)
                        busy = true;
                for (const auto &pr : world.portals)
                    if (Vector3Distance(pos, pr.position) < 3.5f)
                        busy = true;
                for (const auto &d : world.doors)
                    if (Vector3Distance(pos, d.position) < 3.0f)
                        busy = true;
                for (const auto &c : world.chests)
                    if (Vector3Distance(pos, c.position) < 2.8f)
                        busy = true;
                for (const auto &sw : world.floorSwitches)
                    if (Vector3Distance(pos, sw.position) < 3.0f)
                        busy = true;
                for (const auto &pb : world.pushBoxes)
                    if (Vector3Distance(pos, pb.position) < 3.0f)
                        busy = true;
                for (const auto &ft : world.fireballTargets)
                    if (Vector3Distance(pos, ft.position) < 3.0f)
                        busy = true;
                for (const auto &pl : world.platforms)
                    if (pos.x >= pl.box.min.x - 1.5f && pos.x <= pl.box.max.x + 1.5f &&
                        pos.z >= pl.box.min.z - 1.5f && pos.z <= pl.box.max.z + 1.5f)
                        busy = true;
                for (const auto &sr : world.stairRamps)
                    if (pos.x >= sr.minPos.x - 1.5f && pos.x <= sr.maxPos.x + 1.5f &&
                        pos.z >= sr.minPos.z - 1.5f && pos.z <= sr.maxPos.z + 1.5f)
                        busy = true;
                if (world.hasStaffAltar && Vector3Distance(pos, world.staffAltarPos) < 3.5f)
                    busy = true;
                if (busy)
                    continue;

                // Prefer open chamber centers (at least 3 walkable neighbors) deep in the dungeon!
                int openN = IsWalkable(grid, x + 1, y) + IsWalkable(grid, x - 1, y) +
                            IsWalkable(grid, x, y + 1) + IsWalkable(grid, x, y - 1);
                if (openN < 3)
                    continue;
                float score = dSpawn + static_cast<float>(openN) * 2.2f;
                if (score > bestScore)
                {
                    bestScore = score;
                    bestAnchor = pos;
                }
            }
        }
        if (bestScore > -1e8f)
        {
            bestAnchor.y = GetTerrainHeightForStyle(zoneIndex, bestAnchor.x, bestAnchor.z);
            world.tideAnchors.push_back({bestAnchor, 120.0f, 120.0f, false, zoneIndex + 1});
        }
    }

    // 11. Place 1 Phantom Nighttide Chest (materializes & unlocks ONLY at Night for +145 Gold!) in Zones 0..2
    if (zoneIndex >= 0 && zoneIndex <= 2)
    {
        Vector3 bestNight{};
        float bestScore = -1e9f;
        for (int y = 2; y < grid.height - 2; ++y)
        {
            for (int x = 2; x < grid.width - 2; ++x)
            {
                if (!IsWalkable(grid, x, y))
                    continue;
                Vector3 pos = GridToWorld(grid, x, y);
                float dSpawn = Vector3Distance(pos, playerSpawnPos);
                if (dSpawn < 7.5f)
                    continue;
                bool busy = false;
                for (const auto &b : world.braziers)
                    if (Vector3Distance(pos, b.position) < 2.8f)
                        busy = true;
                for (const auto &pr : world.portals)
                    if (Vector3Distance(pos, pr.position) < 3.0f)
                        busy = true;
                for (const auto &d : world.doors)
                    if (Vector3Distance(pos, d.position) < 2.8f)
                        busy = true;
                for (const auto &c : world.chests)
                    if (Vector3Distance(pos, c.position) < 4.0f)
                        busy = true;
                for (const auto &ta : world.tideAnchors)
                    if (Vector3Distance(pos, ta.position) < 4.5f)
                        busy = true;
                for (const auto &pl : world.platforms)
                    if (pos.x >= pl.box.min.x - 1.5f && pos.x <= pl.box.max.x + 1.5f &&
                        pos.z >= pl.box.min.z - 1.5f && pos.z <= pl.box.max.z + 1.5f)
                        busy = true;
                if (busy)
                    continue;
                int wallN = (!IsWalkable(grid, x + 1, y)) + (!IsWalkable(grid, x - 1, y)) +
                            (!IsWalkable(grid, x, y + 1)) + (!IsWalkable(grid, x, y - 1));
                float score = static_cast<float>(wallN) * 3.5f + fminf(dSpawn, 18.0f);
                if (score > bestScore)
                {
                    bestScore = score;
                    bestNight = pos;
                }
            }
        }
        if (bestScore > -1e8f)
        {
            bestNight.y = GetTerrainHeightForStyle(zoneIndex, bestNight.x, bestNight.z);
            world.chests.push_back({bestNight, false, true, 0.0f, true});
        }
    }

    // Fallback: if map PNG didn't place Chests explicitly, place 2 in alcoves
    if (world.chests.empty())
    {
        struct ChestSpot
        {
            Vector3 pos;
            int wallNeighbors;
            float distFromSpawn;
        };
        std::vector<ChestSpot> chestSpots;
        for (int y = 1; y < grid.height - 1; ++y)
        {
            for (int x = 1; x < grid.width - 1; ++x)
            {
                if (!IsWalkable(grid, x, y))
                    continue;
                Vector3 pos = GridToWorld(grid, x, y);
                float spawnDist = Vector3Distance(pos, playerSpawnPos);
                if (spawnDist < 6.0f)
                    continue;
                int walls = (!IsWalkable(grid, x + 1, y)) + (!IsWalkable(grid, x - 1, y)) +
                            (!IsWalkable(grid, x, y + 1)) + (!IsWalkable(grid, x, y - 1));
                if (walls >= 2)
                    chestSpots.push_back({pos, walls, spawnDist});
            }
        }
        std::sort(chestSpots.begin(), chestSpots.end(),
                  [](const ChestSpot &a, const ChestSpot &b)
                  { return a.distFromSpawn > b.distFromSpawn; });
        for (const auto &spot : chestSpots)
        {
            if (world.chests.size() >= 2)
                break;
            bool spaced = true;
            for (const auto &c : world.chests)
                if (Vector3Distance(spot.pos, c.position) < 8.0f)
                    spaced = false;
            if (spaced)
                world.chests.push_back({spot.pos, false, false});
        }
    }
}

void DrawBrazierPedestal(const Brazier &brazier, const AtmosphereLighting &lighting, bool useShader, bool isOutdoor)
{
    const Vector3 p = brazier.position;
    Color stoneBase = {98, 96, 106, 255};
    Color ironBase = {48, 48, 56, 255};
    Color logBase = {86, 56, 34, 255};
    Color coalBase = brazier.isLit ? Color{225, 78, 18, 255} : Color{38, 34, 34, 255};

    Color stoneColor = useShader ? stoneBase : ApplyAmbientLighting(stoneBase, lighting, brazier.isLit ? 0.95f : 0.0f);
    Color ironColor = useShader ? ironBase : ApplyAmbientLighting(ironBase, lighting, brazier.isLit ? 0.65f : 0.0f);
    Color logColor = useShader ? logBase : ApplyAmbientLighting(logBase, lighting, brazier.isLit ? 0.60f : 0.0f);
    Color coalColor = (useShader || brazier.isLit) ? coalBase : ApplyAmbientLighting(coalBase, lighting, 0.0f);

    if (isOutdoor)
    {
        // Original outdoor stone-ring campfire with 8 river stones & 4 crisscrossed charred logs!
        for (int i = 0; i < 8; ++i)
        {
            float ang = static_cast<float>(i) * (PI * 2.0f / 8.0f);
            float r = 0.56f;
            DrawSphere({p.x + cosf(ang) * r, p.y + 0.10f, p.z + sinf(ang) * r}, 0.15f, stoneColor);
        }
        DrawCylinder({p.x, p.y + 0.04f, p.z}, 0.44f, 0.48f, 0.08f, 10, coalColor);
        for (int i = 0; i < 4; ++i)
        {
            rlPushMatrix();
            rlTranslatef(p.x, p.y + 0.16f, p.z);
            rlRotatef(static_cast<float>(i) * 45.0f + 15.0f, 0.0f, 1.0f, 0.0f);
            rlRotatef(28.0f, 1.0f, 0.0f, 0.0f);
            DrawCylinder({0.0f, -0.18f, 0.0f}, 0.065f, 0.075f, 0.66f, 7, logColor);
            rlPopMatrix();
        }
        return;
    }

    // Original indoor Gothic Sanctuary Brazier: stepped octagonal plinth + pillar + horned forged iron bowl
    DrawCylinder({p.x, p.y, p.z}, 0.54f, 0.60f, 0.18f, 8, stoneColor);
    DrawCylinder({p.x, p.y + 0.18f, p.z}, 0.34f, 0.44f, 0.12f, 8, stoneColor);
    DrawCylinder({p.x, p.y + 0.30f, p.z}, 0.22f, 0.26f, 0.52f, 8, stoneColor);
    DrawCylinder({p.x, p.y + 0.80f, p.z}, 0.46f, 0.30f, 0.24f, 8, ironColor);
    DrawCylinder({p.x, p.y + 1.02f, p.z}, 0.38f, 0.38f, 0.06f, 8, coalColor);
    // Four forged iron gothic rim prongs around the fire bowl
    for (int i = 0; i < 4; ++i)
    {
        float ang = static_cast<float>(i) * (PI * 0.5f) + PI * 0.25f;
        DrawCube({p.x + cosf(ang) * 0.42f, p.y + 1.06f, p.z + sinf(ang) * 0.42f}, 0.08f, 0.22f, 0.08f, ironColor);
    }
}

void DrawBrazierFlame(const Brazier &brazier, const AtmosphereLighting &lighting, float timeSec,
                      bool useShader, bool isOutdoor)
{
    (void)brazier;
    (void)lighting;
    (void)timeSec;
    (void)useShader;
    (void)isOutdoor;
    // Sculpted candelabraLit.glb already provides clean 3D candles; real warm illumination comes from GLSL point lights!
}
} // namespace

float GetTerrainHeightForStyle(int styleId, float x, float z)
{
    if (styleId != 1 && styleId != 3)
        return 0.0f;

    // Smooth island perimeter edge: gently rolls inside the playable zone, drops sharply into seabed offshore
    float edgeDist = fmaxf(fabsf(x), fabsf(z));
    float seaBlend = Clamp((edgeDist - 22.8f) / 7.5f, 0.0f, 1.0f);
    seaBlend = seaBlend * seaBlend * (3.0f - 2.0f * seaBlend);

    float landH = 0.0f;
    if (styleId == 1)
    {
        // Mire Woods: rolling misty forest hills & mossy hollows
        landH = 0.45f + 0.36f * sinf(x * 0.14f + 0.4f) * cosf(z * 0.13f - 0.3f) +
                0.22f * sinf((x + z) * 0.19f) + 0.10f * cosf((x - z) * 0.27f);
    }
    else
    {
        // Old Lighthouse: rising coastal cliff promontory sloping upward toward the North spire
        landH = 0.52f + Clamp((-z) * 0.024f, -0.22f, 0.56f) +
                0.24f * sinf(x * 0.16f) * cosf(z * 0.14f) + 0.10f * sinf(x * 0.28f - z * 0.22f);
    }

    float seabed = (styleId == 3) ? -2.4f : -2.1f;
    return Lerp(landH, seabed, seaBlend);
}

float GetOpenWorldHeight(float x, float z)
{
    auto smooth01 = [](float t) -> float
    {
        t = Clamp(t, 0.0f, 1.0f);
        return t * t * (3.0f - 2.0f * t);
    };

    // Organic ~170m coastal island silhouette with northern Lighthouse headland peninsula
    float angle = atan2f(z, x);
    float coastR = 78.0f + 7.5f * sinf(angle * 3.0f + 0.5f) + 4.5f * cosf(angle * 5.0f - 0.7f);
    // Extend Northern Headland peninsula so the Lighthouse at (0, -73) sits firmly on high rock!
    if (z < -30.0f && fabsf(x) < 32.0f)
    {
        float headW = smooth01(1.0f - fabsf(x) / 32.0f);
        coastR += 12.0f * headW;
    }

    float dist = sqrtf(x * x + z * z);
    float seaBlend = smooth01((dist - (coastR - 11.0f)) / 14.0f);

    // Natural rolling highland hills between landmarks
    float hills = 1.50f +
                  0.62f * sinf(x * 0.055f + 0.3f) * cosf(z * 0.058f - 0.2f) +
                  0.32f * sinf((x + z) * 0.092f) +
                  0.14f * cosf((x - z) * 0.14f);

    // 1. Central Oakhaven Sanctuary Plaza (0, 0): 100% FLAT plateau at y = 1.50m (r <= 12.5m)
    float hubMask = smooth01(1.0f - (dist - 12.5f) / 7.5f);
    hills = Lerp(hills, 1.50f, hubMask);

    // 2. East Sunken Crypt Ruins (+46, 0): 100% FLAT cathedral terrace at y = 1.75m
    float cryptDx = fmaxf(0.0f, fabsf(x - 46.0f) - 16.5f);
    float cryptDz = fmaxf(0.0f, fabsf(z) - 14.5f);
    float cryptMask = smooth01(1.0f - sqrtf(cryptDx * cryptDx + cryptDz * cryptDz) / 7.5f);
    hills = Lerp(hills, 1.75f, cryptMask);

    // 3. West Mire Woods Watchtower Clearing (-42, +5) & Sacred Grove (-60, -4): 100% FLAT pads
    float wtDist = sqrtf((x + 42.0f) * (x + 42.0f) + (z - 5.0f) * (z - 5.0f));
    hills = Lerp(hills, 1.40f, smooth01(1.0f - (wtDist - 8.5f) / 6.0f));
    float groveDist = sqrtf((x + 60.0f) * (x + 60.0f) + (z + 4.0f) * (z + 4.0f));
    hills = Lerp(hills, 1.35f, smooth01(1.0f - (groveDist - 9.0f) / 6.0f));

    // 4. South Abandoned Quarry (0, +48): 100% FLAT terraced excavation pit at y = 1.45m
    float quarryDx = fmaxf(0.0f, fabsf(x) - 15.5f);
    float quarryDz = fmaxf(0.0f, fabsf(z - 48.0f) - 16.0f);
    float quarryMask = smooth01(1.0f - sqrtf(quarryDx * quarryDx + quarryDz * quarryDz) / 7.5f);
    hills = Lerp(hills, 1.45f, quarryMask);

    // 5. North Lighthouse Causeway (smooth continuous ramp from z=-14..z=-44) & Cliff Plateau (0, -61)
    if (z < -12.0f)
    {
        float rampT = smooth01((-z - 14.0f) / 30.0f);
        float causewayW = smooth01(1.0f - (fabsf(x) - 5.5f) / 14.0f);
        float targetNorthH = Lerp(1.50f, 3.80f, rampT);
        hills = Lerp(hills, targetNorthH, causewayW * smooth01((-z - 12.0f) / 6.0f));

        // 100% FLAT circular Lighthouse Boss Arena & Tower Headland (y = 3.80m)
        float lhDx = x;
        float lhDz = z + 61.0f;
        float lhDist = sqrtf(lhDx * lhDx + lhDz * lhDz);
        float lhPlateau = smooth01(1.0f - (lhDist - 17.5f) / 7.5f);
        hills = Lerp(hills, 3.80f, lhPlateau);
    }

    // Gentle road grading along East & South stone roads so roads never feel bumpy
    if (x > 11.0f && x < 31.0f && fabsf(z) < 6.0f)
    {
        float rT = smooth01((x - 11.0f) / 20.0f);
        float rW = smooth01(1.0f - (fabsf(z) - 2.6f) / 3.4f);
        hills = Lerp(hills, Lerp(1.50f, 1.75f, rT), rW);
    }
    if (z > 11.0f && z < 33.0f && fabsf(x) < 6.0f)
    {
        float rT = smooth01((z - 11.0f) / 22.0f);
        float rW = smooth01(1.0f - (fabsf(x) - 2.6f) / 3.4f);
        hills = Lerp(hills, Lerp(1.50f, 1.45f, rT), rW);
    }

    return Lerp(hills, -2.8f, seaBlend);
}

const char *GetOpenWorldRegionName(Vector3 pos)
{
    if (pos.z < -30.0f && fabsf(pos.x) < 34.0f)
        return "Old Lighthouse Promontory";
    if (pos.x < -21.0f)
        return "Mire Woods";
    if (pos.x > 25.0f && fabsf(pos.z) < 26.0f)
        return "Sunken Crypt Ruins";
    if (pos.z > 25.0f && fabsf(pos.x) < 26.0f)
        return "Abandoned Quarry";
    return "Oakhaven Sanctuary";
}

float GetWorldGroundHeight(const World &world, float x, float z)
{
    if (world.isOpenWorld)
        return GetOpenWorldHeight(x, z);
    if (!world.theme.isOutdoor)
        return 0.0f;
    return GetTerrainHeightForStyle(world.theme.styleId, x, z);
}

float GetWorldSupportHeight(const World &world, float x, float z, float currentFeetY, float radius)
{
    float supportY = GetWorldGroundHeight(world, x, z);

    // 1. Continuous 3D Staircases (smooth step-up & descent along climbAxis)
    for (const auto &r : world.stairRamps)
    {
        if (x >= r.minPos.x - radius && x <= r.maxPos.x + radius &&
            z >= r.minPos.z - radius && z <= r.maxPos.z + radius)
        {
            float u = 0.0f;
            if (r.climbAxis == 0)
                u = (x - r.minPos.x) / fmaxf(0.01f, r.maxPos.x - r.minPos.x);
            else if (r.climbAxis == 1)
                u = (r.maxPos.x - x) / fmaxf(0.01f, r.maxPos.x - r.minPos.x);
            else if (r.climbAxis == 2)
                u = (z - r.minPos.z) / fmaxf(0.01f, r.maxPos.z - r.minPos.z);
            else
                u = (r.maxPos.z - z) / fmaxf(0.01f, r.maxPos.z - r.minPos.z);

            float rampY = Lerp(r.minPos.y, r.maxPos.y, Clamp(u, 0.0f, 1.0f));
            if (rampY <= currentFeetY + 0.68f)
                supportY = fmaxf(supportY, rampY);
        }
    }

    // 2. Elevated 2nd-Floor Mezzanine Platforms (solid floor when above, headroom underneath!)
    for (const auto &plat : world.platforms)
    {
        if (x >= plat.box.min.x - radius && x <= plat.box.max.x + radius &&
            z >= plat.box.min.z - radius && z <= plat.box.max.z + radius)
        {
            if (plat.box.max.y <= currentFeetY + 0.64f)
                supportY = fmaxf(supportY, plat.box.max.y);
        }
    }

    // 3. Climbable / Jump-Onto 3D Objects: Pushable Puzzle Crates & Intact Crates/Barrels!
    for (const auto &pb : world.pushBoxes)
    {
        if (fabsf(x - pb.position.x) <= 0.42f + radius * 0.6f &&
            fabsf(z - pb.position.z) <= 0.42f + radius * 0.6f)
        {
            float topY = pb.position.y + 0.80f;
            if (topY <= currentFeetY + 0.36f)
                supportY = fmaxf(supportY, topY);
        }
    }
    for (const auto &bp : world.breakables)
    {
        if (bp.isBroken)
            continue;
        if (fabsf(x - bp.position.x) <= 0.38f + radius * 0.6f &&
            fabsf(z - bp.position.z) <= 0.38f + radius * 0.6f)
        {
            float topY = bp.position.y + (bp.isBarrel ? 0.86f : 0.76f);
            if (topY <= currentFeetY + 0.36f)
                supportY = fmaxf(supportY, topY);
        }
    }

    return supportY;
}

void InitWorldAssets(WorldAssets &assets, const LightingSystem &lightingSys)
{
    if (assets.ready)
        return;

    assets.cubeModel = LoadModelFromMesh(GenMeshCube(1.0f, 1.0f, 1.0f));
    assets.planeModel = LoadModelFromMesh(GenMeshPlane(1.0f, 1.0f, 1, 1));
    assets.terrainMireModel = LoadModelFromMesh(GenTerrainMeshForStyle(1));
    assets.terrainCoastModel = LoadModelFromMesh(GenTerrainMeshForStyle(3));
    if (lightingSys.ready)
    {
        ApplyLightingShaderToModel(lightingSys, assets.cubeModel);
        ApplyLightingShaderToModel(lightingSys, assets.planeModel);
        ApplyLightingShaderToModel(lightingSys, assets.terrainMireModel);
        ApplyLightingShaderToModel(lightingSys, assets.terrainCoastModel);
    }

    // Skip prebuilding 36 unused Open-World terrain chunks at startup for instant dungeon boot!
    assets.openTerrainChunks.clear();
    assets.openChunkCenters.clear();

    // Marooned Modular 3D Dungeon Kit (active floor tiles, lava & interior props; walls use full-block textured cubes!)
    TryLoadModularModel("assets/models/floorTileGray.glb", BLOCK_SIZE * 1.015f, 0.0f, true, lightingSys, assets.floorGrayModel);
    TryLoadModularModel("assets/models/floorTileWood.glb", BLOCK_SIZE * 1.015f, 0.0f, true, lightingSys, assets.floorWoodModel);
    TryLoadModularModel("assets/models/lavaTileSquare.glb", BLOCK_SIZE * 1.02f, 0.0f, true, lightingSys, assets.lavaTileModel);
    TryLoadNormalizedModel("assets/models/TableSet.glb", 0.92f, lightingSys, assets.tableSetModel);
    TryLoadNormalizedModel("assets/models/cratePile.glb", 1.25f, lightingSys, assets.cratePileModel);

    // Auto-normalized real 3D .glb dark-fantasy prop models (1.0 unit = 1 meter!)
    TryLoadNormalizedModel("assets/models/chest.glb", 0.64f, lightingSys, assets.chestModel);
    TryLoadNormalizedModel("assets/models/candelabraLit.glb", 1.16f, lightingSys, assets.candelabraModel);
    TryLoadNormalizedModel("assets/models/box.glb", 0.78f, lightingSys, assets.crateModel);
    TryLoadNormalizedModel("assets/models/barrel.glb", 0.88f, lightingSys, assets.barrelModel);
    TryLoadNormalizedModel("assets/models/brokeBarrel.glb", 0.40f, lightingSys, assets.brokeBarrelModel);
    TryLoadNormalizedModel("assets/models/bonePile.glb", 0.42f, lightingSys, assets.bonePileModel);
    TryLoadNormalizedModel("assets/models/doorModel.glb", 3.55f, lightingSys, assets.doorModel);

    auto tryLoadTileTex = [](const char *path, Texture2D &outTex) -> bool
    {
        if (!FileExists(path))
            return false;
        Texture2D t = LoadTexture(path);
        if (t.id == 0)
            return false;
        GenTextureMipmaps(&t);
        SetTextureFilter(t, TEXTURE_FILTER_TRILINEAR);
        SetTextureWrap(t, TEXTURE_WRAP_REPEAT);
        outTex = t;
        return true;
    };

    static constexpr const char *WALL_PATHS[4] = {
        "assets/textures/wall_crypt.png",
        "assets/textures/wall_woods.png",
        "assets/textures/wall_mine.png",
        "assets/textures/wall_lighthouse.png"};
    static constexpr const char *FLOOR_PATHS[4] = {
        "assets/textures/floor_crypt.png",
        "assets/textures/floor_woods.png",
        "assets/textures/floor_mine.png",
        "assets/textures/floor_lighthouse.png"};

    for (int s = 0; s < 4; ++s)
    {
        if (!tryLoadTileTex(WALL_PATHS[s], assets.wallTextures[static_cast<size_t>(s)]))
            assets.wallTextures[static_cast<size_t>(s)] = GenStoneWallTexture(s);
        if (!tryLoadTileTex(FLOOR_PATHS[s], assets.floorTextures[static_cast<size_t>(s)]))
            assets.floorTextures[static_cast<size_t>(s)] = GenFloorTexture(s);
    }
    assets.ceilingTextures[0] = GenCeilingTexture(0);
    assets.ceilingTextures[1] = GenCeilingTexture(2);
    if (!tryLoadTileTex("assets/textures/bark.png", assets.barkTexture))
        assets.barkTexture = GenBarkTexture();
    if (!tryLoadTileTex("assets/textures/door_wood.png", assets.doorTexture))
        assets.doorTexture = GenLockedDoorTexture();
    tryLoadTileTex("assets/textures/ceilingTilesTexture.png", assets.ceilingTileTex);
    tryLoadTileTex("assets/textures/wallBaseGray.png", assets.dungeonStoneGrayTex);
    tryLoadTileTex("assets/textures/wallBaseColor.png", assets.dungeonStoneWarmTex);
    tryLoadTileTex("assets/textures/woodgrain.png", assets.dungeonWoodTex);
    assets.ready = true;
}

void UnloadWorldAssets(WorldAssets &assets)
{
    if (!assets.ready)
        return;

    // Detach shared textures before unloading models so we unload each texture once cleanly
    Texture2D emptyTex{};
    assets.cubeModel.materials[0].maps[MATERIAL_MAP_DIFFUSE].texture = emptyTex;
    assets.planeModel.materials[0].maps[MATERIAL_MAP_DIFFUSE].texture = emptyTex;
    assets.terrainMireModel.materials[0].maps[MATERIAL_MAP_DIFFUSE].texture = emptyTex;
    assets.terrainCoastModel.materials[0].maps[MATERIAL_MAP_DIFFUSE].texture = emptyTex;
    UnloadModel(assets.cubeModel);
    UnloadModel(assets.planeModel);
    UnloadModel(assets.terrainMireModel);
    UnloadModel(assets.terrainCoastModel);
    for (auto &chunk : assets.openTerrainChunks)
    {
        chunk.materials[0].maps[MATERIAL_MAP_DIFFUSE].texture = emptyTex;
        UnloadModel(chunk);
    }
    assets.openTerrainChunks.clear();
    assets.openChunkCenters.clear();

    auto unloadMod = [](ModularModel &mm)
    {
        if (mm.loaded)
            UnloadModel(mm.model);
        mm = {};
    };
    unloadMod(assets.wallSegModel);
    unloadMod(assets.woodWallModel);
    unloadMod(assets.floorGrayModel);
    unloadMod(assets.floorWoodModel);
    unloadMod(assets.doorwayGrayModel);
    unloadMod(assets.doorwayWoodModel);
    unloadMod(assets.lavaTileModel);

    auto unloadNorm = [](NormalizedModel &nm)
    {
        if (nm.loaded)
            UnloadModel(nm.model);
        nm = {};
    };
    unloadNorm(assets.stonePillarModel);
    unloadNorm(assets.tableSetModel);
    unloadNorm(assets.cratePileModel);
    unloadNorm(assets.chestModel);
    unloadNorm(assets.brazierModel);
    unloadNorm(assets.candelabraModel);
    unloadNorm(assets.crateModel);
    unloadNorm(assets.barrelModel);
    unloadNorm(assets.brokeBarrelModel);
    unloadNorm(assets.bonePileModel);
    unloadNorm(assets.doorModel);
    unloadNorm(assets.treeModel);
    unloadNorm(assets.keeperModel);

    for (auto &t : assets.wallTextures)
        if (t.id != 0)
            UnloadTexture(t);
    for (auto &t : assets.floorTextures)
        if (t.id != 0)
            UnloadTexture(t);
    for (auto &t : assets.ceilingTextures)
        if (t.id != 0)
            UnloadTexture(t);
    if (assets.barkTexture.id != 0)
        UnloadTexture(assets.barkTexture);
    if (assets.doorTexture.id != 0)
        UnloadTexture(assets.doorTexture);
    if (assets.ceilingTileTex.id != 0)
        UnloadTexture(assets.ceilingTileTex);
    if (assets.dungeonStoneGrayTex.id != 0)
        UnloadTexture(assets.dungeonStoneGrayTex);
    if (assets.dungeonStoneWarmTex.id != 0)
        UnloadTexture(assets.dungeonStoneWarmTex);
    if (assets.dungeonWoodTex.id != 0)
        UnloadTexture(assets.dungeonWoodTex);

    assets = {};
}

void InitWorld(World &world)
{
    ClearWorldData(world);
    world.wallObstacles.push_back(CreateWorldAABB({0.0f, 0.0f, -3.0f}, {2.0f, 1.0f, 1.5f}));
    world.wallObstacles.push_back(CreateWorldAABB({0.0f, 0.0f, -5.0f}, {2.0f, 2.0f, 2.0f}));
    world.wallObstacles.push_back(CreateWorldAABB({4.0f, 0.0f, -8.0f}, {2.0f, 3.0f, 2.0f}));
    world.wallObstacles.push_back(CreateWorldAABB({-4.0f, 0.0f, -8.0f}, {2.0f, 2.0f, 2.0f}));
    world.wallObstacles.push_back(CreateWorldAABB({0.0f, 0.0f, 5.0f}, {2.0f, 2.0f, 2.0f}));

    RefreshWorldObstacles(world);
    InitNavGrid(world.navGrid, 0, 0, BLOCK_SIZE);
}

bool LoadDungeonFromImage(World &world, const char *imagePath, Vector3 &playerSpawnPos,
                          int zoneIndex, int ngPlusLevel)
{
    Image mapImage = LoadImage(imagePath);
    if (mapImage.data == nullptr)
        return false;

    ClearWorldData(world);

    float halfWidth = static_cast<float>(mapImage.width) * 0.5f;
    float halfHeight = static_cast<float>(mapImage.height) * 0.5f;
    playerSpawnPos = {0.0f, 0.0f, 0.0f};

    InitNavGrid(world.navGrid, mapImage.width, mapImage.height, BLOCK_SIZE);
    size_t cellCount = static_cast<size_t>(mapImage.width) * static_cast<size_t>(mapImage.height);
    world.wallGrid.assign(cellCount, 0);
    world.explored.assign(cellCount, 0);
    for (int y = 0; y < mapImage.height; y++)
    {
        for (int x = 0; x < mapImage.width; x++)
        {
            Color pixelColor = GetImageColor(mapImage, x, y);
            float worldX = (x - halfWidth) * BLOCK_SIZE;
            float worldZ = (y - halfHeight) * BLOCK_SIZE;
            Vector3 tilePos = {worldX, 0.0f, worldZ};

            switch (ClassifyMapPixel(pixelColor))
            {
            case MapTileKind::Wall:
                world.wallObstacles.push_back(CreateWorldAABB(tilePos, {BLOCK_SIZE, WALL_HEIGHT, BLOCK_SIZE}));
                SetTileWalkable(world.navGrid, x, y, false);
                world.wallGrid[static_cast<size_t>(y * mapImage.width + x)] = 1;
                break;

            case MapTileKind::PlayerSpawn:
                playerSpawnPos = tilePos;
                break;

            case MapTileKind::Skeleton:
            {
                Enemy enemy;
                InitEnemy(enemy, tilePos, EnemyType::Skeleton);
                world.enemies.push_back(enemy);
                break;
            }

            case MapTileKind::Goblin:
            {
                Enemy enemy;
                InitEnemy(enemy, tilePos, EnemyType::Goblin);
                world.enemies.push_back(enemy);
                break;
            }

            case MapTileKind::ShadowWraith:
            {
                Enemy enemy;
                InitEnemy(enemy, tilePos, EnemyType::ShadowWraith);
                world.enemies.push_back(enemy);
                break;
            }

            case MapTileKind::Boss:
            {
                break;
            }

            case MapTileKind::CursedGuard:
            {
                Enemy enemy;
                InitEnemy(enemy, tilePos, EnemyType::CursedGuard);
                world.enemies.push_back(enemy);
                break;
            }

            case MapTileKind::LockedDoor:
            {
                Door door;
                door.position = tilePos;
                door.box = CreateWorldAABB(tilePos, {BLOCK_SIZE, WALL_HEIGHT, BLOCK_SIZE});
                door.gridX = x;
                door.gridY = y;
                world.doors.push_back(door);
                SetTileWalkable(world.navGrid, x, y, false);
                break;
            }

            case MapTileKind::Brazier:
            {
                Brazier brazier;
                brazier.position = tilePos;
                brazier.isLit = false;
                brazier.flickerPhase = static_cast<float>(x * 7 + y * 13) * 0.37f;
                world.braziers.push_back(brazier);
                break;
            }

            case MapTileKind::KeyPickup:
                SpawnPickup(world.pickups, ItemType::Key, tilePos, 1);
                break;

            case MapTileKind::PotionPickup:
                SpawnPickup(world.pickups, ItemType::HealthPotion, tilePos, 1);
                break;

            case MapTileKind::FuelPickup:
                SpawnPickup(world.pickups, ItemType::Fuel, tilePos, 1);
                break;

            case MapTileKind::Empty:
                break;

            case MapTileKind::Portal:
            {
                Portal portal;
                portal.position = tilePos;
                portal.isReturn = false;
                world.portals.push_back(portal);
                break;
            }

            case MapTileKind::ReturnPortal:
            {
                Portal portal;
                portal.position = tilePos;
                portal.isReturn = true;
                world.portals.push_back(portal);
                break;
            }

            case MapTileKind::Chest:
                world.chests.push_back({tilePos, false, false});
                break;

            case MapTileKind::SecretWall:
                // Treated as solid stone wall (cracked secret walls removed per design direction)
                world.wallObstacles.push_back(CreateWorldAABB(tilePos, {BLOCK_SIZE, WALL_HEIGHT, BLOCK_SIZE}));
                SetTileWalkable(world.navGrid, x, y, false);
                world.wallGrid[static_cast<size_t>(y * mapImage.width + x)] = 1;
                break;

            case MapTileKind::SpikeTrap:
            {
                SpikeTrap trap{};
                trap.position = tilePos;
                trap.cycleOffset = fmodf(static_cast<float>(x * 3 + y * 5) * 0.65f, 4.05f);
                trap.phaseTimer = trap.cycleOffset;
                world.spikeTraps.push_back(trap);
                break;
            }

            case MapTileKind::LoreTablet:
                // Stone lore tablets removed from world per design direction
                break;
            }
        }
    }

    FinalizeZoneFeatures(world, playerSpawnPos, zoneIndex);
    playerSpawnPos.y = GetTerrainHeightForStyle(zoneIndex, playerSpawnPos.x, playerSpawnPos.z);
    if (ngPlusLevel > 0)
    {
        for (auto &enemy : world.enemies)
            ApplyEnemyNgPlusScaling(enemy, ngPlusLevel);
    }
    RefreshWorldObstacles(world);
    UnloadImage(mapImage);
    return true;
}

bool IsPointInLava(const World &world, Vector3 pos)
{
    if (pos.y > 0.35f)
        return false;
    for (const auto &fl : world.modFloors)
    {
        if (!fl.isLava)
            continue;
        if (fabsf(pos.x - fl.position.x) <= BLOCK_SIZE * 0.46f &&
            fabsf(pos.z - fl.position.z) <= BLOCK_SIZE * 0.46f)
            return true;
    }
    return false;
}

bool LoadMaroonedDungeon(World &world, const char *imagePath, Vector3 &playerSpawnPos,
                         int zoneIndex, int ngPlusLevel)
{
    Image mapImage = LoadImage(imagePath);
    if (mapImage.data == nullptr)
        return false;

    ClearWorldData(world);
    world.isModularDungeon = true;

    const int w = mapImage.width;
    const int h = mapImage.height;
    InitNavGrid(world.navGrid, w, h, BLOCK_SIZE);
    size_t cellCount = static_cast<size_t>(w * h);
    world.wallGrid.assign(cellCount, 0);
    world.explored.assign(cellCount, 0);

    std::vector<Color> pixels(cellCount);
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x)
            pixels[static_cast<size_t>(y * w + x)] = GetImageColor(mapImage, x, y);

    auto pixAt = [&](int x, int y) -> Color
    {
        if (x < 0 || x >= w || y < 0 || y >= h)
            return BLANK;
        return pixels[static_cast<size_t>(y * w + x)];
    };
    auto eqRGB = [](Color c, int r, int g, int b) -> bool
    {
        return c.a > 0 && c.r == r && c.g == g && c.b == b;
    };
    auto isWoodWallCol = [&](Color c) -> bool
    {
        return eqRGB(c, 78, 46, 26) || eqRGB(c, 137, 77, 40) || eqRGB(c, 13, 1, 1);
    };
    auto isSolidWall = [&](Color c) -> bool
    {
        if (c.a == 0)
            return false;
        // Include WindowedWall (83,104,120) as solid masonry so there are ZERO weird walkable slits!
        return eqRGB(c, 0, 0, 0) || isWoodWallCol(c) || eqRGB(c, 64, 0, 64) || eqRGB(c, 83, 104, 120);
    };

    playerSpawnPos = {0.0f, 0.0f, 0.0f};
    bool hasSpawn = false;
    Vector3 deepestExitCandidate{};
    bool hasDeepestExit = false;
    int keyCountPlaced = 0;

    // 1. Floors, Lava, Modular Wall Pairs (exact Marooned architecture!) & Tile Entities
    for (int y = 0; y < h; ++y)
    {
        for (int x = 0; x < w; ++x)
        {
            Color c = pixAt(x, y);
            if (c.a == 0)
            {
                SetTileWalkable(world.navGrid, x, y, false);
                continue;
            }

            Vector3 tilePos = GridToWorld(world.navGrid, x, y);

            // Solid Walls -> TRUE FULL-BLOCK 2.0m x 4.5m x 2.0m solid masonry cubes (ZERO half-blocks or thin slabs!)
            if (isSolidWall(c))
            {
                SetTileWalkable(world.navGrid, x, y, false);
                world.wallGrid[static_cast<size_t>(y * w + x)] = 1;
                bool woodW = isWoodWallCol(c);

                // Only emit geometry/colliders for exposed wall blocks bordering at least one non-wall cell
                bool exposed = false;
                for (int dy = -1; dy <= 1 && !exposed; ++dy)
                {
                    for (int dx = -1; dx <= 1 && !exposed; ++dx)
                    {
                        if (dx == 0 && dy == 0)
                            continue;
                        Color nc = pixAt(x + dx, y + dy);
                        if (nc.a > 0 && !isSolidWall(nc))
                            exposed = true;
                    }
                }
                if (exposed)
                {
                    world.modWalls.push_back({tilePos, 0.0f, woodW});
                    world.wallObstacles.push_back(CreateWorldAABB(tilePos, {BLOCK_SIZE, WALL_HEIGHT, BLOCK_SIZE}));
                    world.wallIsPillar.push_back(0);
                }
                continue;
            }

            // Floor or Glowing Lava Pit tile (full 2.0m x 2.0m tile on walkable/lava cells only)
            bool isLava = eqRGB(c, 200, 0, 0);
            bool isWoodFloor = eqRGB(c, 196, 155, 96);
            world.modFloors.push_back({tilePos, isWoodFloor, isLava});
            if (isLava)
            {
                SetTileWalkable(world.navGrid, x, y, false);
                continue;
            }

            // Check flanking walls for sculpted Marooned Doorway Archways (doorWayGray.glb / woodDoorWay.glb)
            bool wL = isSolidWall(pixAt(x - 1, y));
            bool wR = isSolidWall(pixAt(x + 1, y));
            bool wU = isSolidWall(pixAt(x, y - 1));
            bool wD = isSolidWall(pixAt(x, y + 1));
            bool anyWoodNeighbor = isWoodWallCol(pixAt(x - 1, y)) || isWoodWallCol(pixAt(x + 1, y)) ||
                                   isWoodWallCol(pixAt(x, y - 1)) || isWoodWallCol(pixAt(x, y + 1));

            auto addDoorwayArch = [&]() -> float
            {
                if (wL && wR)
                {
                    world.modDoorways.push_back({tilePos, 90.0f, anyWoodNeighbor});
                    return 0.0f; // door plane faces ±Z, full 2.0m archway cleanly framed by adjacent walls!
                }
                else if (wU && wD)
                {
                    world.modDoorways.push_back({tilePos, 0.0f, anyWoodNeighbor});
                    return 90.0f; // door plane faces ±X
                }
                return 0.0f;
            };

            if (eqRGB(c, 0, 255, 0)) // PlayerStart
            {
                playerSpawnPos = tilePos;
                hasSpawn = true;
            }
            else if (eqRGB(c, 128, 0, 128) || eqRGB(c, 0, 255, 128) || eqRGB(c, 96, 0, 0)) // Interactive Swinging Wooden Door!
            {
                float doorYaw = addDoorwayArch();
                Door door{};
                door.position = tilePos;
                door.box = (fabsf(sinf(doorYaw * DEG2RAD)) > 0.5f)
                               ? CreateWorldAABB(tilePos, {0.42f, WALL_HEIGHT, BLOCK_SIZE})
                               : CreateWorldAABB(tilePos, {BLOCK_SIZE, WALL_HEIGHT, 0.42f});
                door.gridX = x;
                door.gridY = y;
                door.yawDeg = doorYaw;
                door.isOpen = false;
                door.isLocked = false; // Opens freely with [E] — real swinging dungeon door!
                world.doors.push_back(door);
                SetTileWalkable(world.navGrid, x, y, false);
            }
            else if (eqRGB(c, 0, 255, 255) || eqRGB(c, 0, 64, 64) || eqRGB(c, 230, 225, 200)) // Locked Iron Door (requires Brass Key)
            {
                float doorYaw = addDoorwayArch();
                Door door{};
                door.position = tilePos;
                door.box = (fabsf(sinf(doorYaw * DEG2RAD)) > 0.5f)
                               ? CreateWorldAABB(tilePos, {0.42f, WALL_HEIGHT, BLOCK_SIZE})
                               : CreateWorldAABB(tilePos, {BLOCK_SIZE, WALL_HEIGHT, 0.42f});
                door.gridX = x;
                door.gridY = y;
                door.yawDeg = doorYaw;
                door.isOpen = false;
                door.isLocked = true;
                world.doors.push_back(door);
                SetTileWalkable(world.navGrid, x, y, false);
            }
            else if (eqRGB(c, 255, 128, 0) || eqRGB(c, 200, 0, 200)) // NextLevel Portal / Boss Sanctum
            {
                float pYaw = addDoorwayArch();
                if (zoneIndex < 3)
                {
                    Portal pr{};
                    pr.position = tilePos;
                    pr.isReturn = false;
                    pr.yawDeg = pYaw;
                    world.portals.push_back(pr);
                }
                else
                {
                    deepestExitCandidate = tilePos;
                    hasDeepestExit = true;
                }
            }
            else if (eqRGB(c, 0, 128, 128)) // ExitTeal -> Return Portal
            {
                float pYaw = addDoorwayArch();
                if (zoneIndex > 0)
                {
                    Portal pr{};
                    pr.position = tilePos;
                    pr.isReturn = true;
                    pr.yawDeg = pYaw;
                    world.portals.push_back(pr);
                }
            }
            else if (eqRGB(c, 255, 255, 0) || eqRGB(c, 255, 255, 100) ||
                     eqRGB(c, 255, 216, 0) || eqRGB(c, 100, 149, 237)) // Candelabra Light / Brazier
            {
                Brazier b{};
                b.position = tilePos;
                b.isLit = true; // Marooned candelabras glow warmly throughout the halls!
                b.lightRadius = 8.2f;
                b.flickerPhase = static_cast<float>(x * 7 + y * 13) * 0.37f;
                b.flameStrength = 1.0f;
                world.braziers.push_back(b);
            }
            else if (eqRGB(c, 0, 0, 255)) // Breakable Wooden Barrel (tucked cleanly in room corners; non-explosive)
            {
                world.breakables.push_back({tilePos, true, false, false});
            }
            else if (eqRGB(c, 0, 128, 255)) // Chest
            {
                world.chests.push_back({tilePos, false, false, 0.0f, false});
            }
            else if (eqRGB(c, 139, 69, 19)) // Pushable Box
            {
                world.pushBoxes.push_back({tilePos, tilePos, 0.0f});
            }
            else if (eqRGB(c, 178, 190, 181)) // Floor Switch
            {
                world.floorSwitches.push_back({tilePos, tilePos, 0.0f, false, false});
            }
            else if (eqRGB(c, 255, 99, 71)) // Fireball Target Switch
            {
                world.fireballTargets.push_back({tilePos, tilePos, false});
            }
            else if (eqRGB(c, 127, 0, 0)) // TableSet decor
            {
                world.modDecors.push_back({tilePos, static_cast<float>((x + y) % 4) * 90.0f, 0});
            }
            else if (eqRGB(c, 128, 0, 0) && zoneIndex == 0) // MagicStaffDarkRed -> Ember Staff Altar
            {
                world.hasStaffAltar = true;
                world.staffAltarTaken = false;
                world.staffAltarPos = tilePos;
            }
            else if (eqRGB(c, 255, 200, 0) || eqRGB(c, 180, 190, 205) || eqRGB(c, 192, 192, 192)) // Brass Key
            {
                SpawnPickup(world.pickups, ItemType::Key, tilePos, 1);
                keyCountPlaced++;
            }
            else if (eqRGB(c, 255, 105, 180) || eqRGB(c, 200, 17, 17)) // Health Flask
            {
                SpawnPickup(world.pickups, ItemType::HealthPotion, tilePos, 1);
            }
            else if (eqRGB(c, 0, 0, 128)) // Mana Flask
            {
                SpawnPickup(world.pickups, ItemType::ManaPotion, tilePos, 1);
            }
            else if (eqRGB(c, 255, 66, 52) || eqRGB(c, 173, 216, 230)) // Floor Spike Trap
            {
                SpikeTrap tr{};
                tr.position = tilePos;
                tr.cycleOffset = fmodf(static_cast<float>(x * 3 + y * 5) * 0.65f, 4.05f);
                tr.phaseTimer = tr.cycleOffset;
                world.spikeTraps.push_back(tr);
            }
            else if (eqRGB(c, 255, 0, 0)) // Skeleton (or Ash Cultist ranged hexer in mid/deep halls!)
            {
                Enemy e;
                EnemyType et = (((x + y) % 4) == 0) ? EnemyType::AshCultist : EnemyType::Skeleton;
                InitEnemy(e, tilePos, et);
                world.enemies.push_back(e);
            }
            else if (eqRGB(c, 64, 64, 64) || eqRGB(c, 96, 96, 96) ||
                     eqRGB(c, 51, 130, 9) || eqRGB(c, 75, 0, 130)) // Goblin Raider / Ash Cultist
            {
                Enemy e;
                EnemyType et = (((x * 2 + y) % 4) == 0) ? EnemyType::AshCultist : EnemyType::Goblin;
                InitEnemy(e, tilePos, et);
                world.enemies.push_back(e);
            }
            else if (eqRGB(c, 200, 200, 200) || eqRGB(c, 148, 0, 211) ||
                     eqRGB(c, 0, 211, 211) || eqRGB(c, 200, 0, 243) || eqRGB(c, 64, 160, 255)) // Shadow Wraith / Ash Cultist
            {
                Enemy e;
                EnemyType et = (((x + y) % 2) == 0) ? EnemyType::AshCultist : EnemyType::ShadowWraith;
                InitEnemy(e, tilePos, et);
                world.enemies.push_back(e);
            }
            else if (eqRGB(c, 255, 0, 255) || eqRGB(c, 255, 100, 255)) // Cursed Guard / Crypt Brute Executioner
            {
                Enemy e;
                EnemyType et = (((x + y) % 2) == 0) ? EnemyType::CryptBrute : EnemyType::CursedGuard;
                InitEnemy(e, tilePos, et);
                world.enemies.push_back(e);
            }
        }
    }

    if (!hasSpawn)
    {
        for (int y = 1; y < h - 1 && !hasSpawn; ++y)
            for (int x = 1; x < w - 1 && !hasSpawn; ++x)
                if (IsWalkable(world.navGrid, x, y))
                {
                    playerSpawnPos = GridToWorld(world.navGrid, x, y);
                    hasSpawn = true;
                }
    }

    // 2. Pair any FloorSwitch / FireballTarget rewards to an adjacent walkable tile
    for (auto &sw : world.floorSwitches)
    {
        int sx = 0, sy = 0;
        WorldToGrid(world.navGrid, sw.position, sx, sy);
        static constexpr int OFF[4][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
        for (const auto &o : OFF)
        {
            if (IsWalkable(world.navGrid, sx + o[0], sy + o[1]))
            {
                sw.rewardPos = GridToWorld(world.navGrid, sx + o[0], sy + o[1]);
                break;
            }
        }
    }
    for (auto &ft : world.fireballTargets)
    {
        int sx = 0, sy = 0;
        WorldToGrid(world.navGrid, ft.position, sx, sy);
        static constexpr int OFF[4][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
        for (const auto &o : OFF)
        {
            if (IsWalkable(world.navGrid, sx + o[0], sy + o[1]))
            {
                ft.rewardPos = GridToWorld(world.navGrid, sx + o[0], sy + o[1]);
                break;
            }
        }
    }

    // 3. All dungeon Candelabras stay permanently lit (no tedious fire-lighting / Fuel micromanagement!)
    if (world.braziers.empty())
    {
        world.braziers.push_back({playerSpawnPos, true, 8.2f, 0.0f, 1.0f});
    }
    for (auto &b : world.braziers)
        b.isLit = true;

    // 4. Guarantee ZERO softlocks: BFS from playerSpawnPos (unlocked doors are passable!) to ensure Keys >= Locked Doors!
    int lockedDoorCount = 0;
    for (const auto &d : world.doors)
        if (d.isLocked)
            lockedDoorCount++;
    if (lockedDoorCount > keyCountPlaced)
    {
        int sx = 0, sy = 0;
        WorldToGrid(world.navGrid, playerSpawnPos, sx, sy);
        std::vector<uint8_t> visited(cellCount, 0);
        std::vector<std::pair<int, int>> queue;
        auto isUnlockedDoorTile = [&](int tx, int ty) -> bool
        {
            for (const auto &d : world.doors)
                if (!d.isLocked && d.gridX == tx && d.gridY == ty)
                    return true;
            return false;
        };
        if (sx >= 0 && sx < w && sy >= 0 && sy < h)
        {
            visited[static_cast<size_t>(sy * w + sx)] = 1;
            queue.push_back({sx, sy});
        }
        size_t head = 0;
        std::vector<Vector3> candidates;
        while (head < queue.size())
        {
            auto [cx, cy] = queue[head++];
            Vector3 wp = GridToWorld(world.navGrid, cx, cy);
            if (IsWalkable(world.navGrid, cx, cy) && Vector3Distance(wp, playerSpawnPos) > 4.0f)
                candidates.push_back(wp);
            static constexpr int DIRS[4][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
            for (const auto &d : DIRS)
            {
                int nx = cx + d[0], ny = cy + d[1];
                if (nx < 0 || nx >= w || ny < 0 || ny >= h)
                    continue;
                size_t ni = static_cast<size_t>(ny * w + nx);
                if (visited[ni] || (!IsWalkable(world.navGrid, nx, ny) && !isUnlockedDoorTile(nx, ny)))
                    continue;
                visited[ni] = 1;
                queue.push_back({nx, ny});
            }
        }
        int needed = lockedDoorCount - keyCountPlaced;
        std::sort(candidates.begin(), candidates.end(),
                  [&](const Vector3 &a, const Vector3 &b)
                  { return Vector3DistanceSqr(a, playerSpawnPos) > Vector3DistanceSqr(b, playerSpawnPos); });
        for (int k = 0; k < needed && !candidates.empty(); ++k)
        {
            size_t idx = (static_cast<size_t>(k) * candidates.size()) / static_cast<size_t>(std::max(1, needed));
            SpawnPickup(world.pickups, ItemType::Key, candidates[idx], 1);
        }
    }

    // 5. Compute smart spawn camera facing (face down the longest open corridor/hallway, NEVER into a wall!)
    {
        int sx = 0, sy = 0;
        WorldToGrid(world.navGrid, playerSpawnPos, sx, sy);
        static constexpr int DIRS[4][2] = {{0, -1}, {1, 0}, {0, 1}, {-1, 0}}; // N, E, S, W
        static constexpr float YAWS[4] = {0.0f, PI * 0.5f, PI, -PI * 0.5f};
        int bestClear = -1;
        float bestYaw = 0.0f;
        for (int d = 0; d < 4; ++d)
        {
            int clearSteps = 0;
            for (int step = 1; step <= 8; ++step)
            {
                int nx = sx + DIRS[d][0] * step;
                int ny = sy + DIRS[d][1] * step;
                if (nx < 0 || nx >= w || ny < 0 || ny >= h)
                    break;
                if (world.wallGrid[static_cast<size_t>(ny * w + nx)] != 0)
                    break;
                clearSteps++;
            }
            if (clearSteps > bestClear)
            {
                bestClear = clearSteps;
                bestYaw = YAWS[d];
            }
        }
        world.spawnYawRad = bestYaw;
    }

    // Strict logical tile finder: NEVER blocks doors, narrow corridors, switches, boxes, traps, or stacks duplicates!
    auto isTileClearOfAllObjects = [&](Vector3 p, float minGap) -> bool
    {
        for (const auto &d : world.doors)
            if (Vector3Distance(p, d.position) < fmaxf(minGap, 2.75f))
                return false;
        for (const auto &b : world.braziers)
            if (Vector3Distance(p, b.position) < minGap)
                return false;
        for (const auto &pr : world.portals)
            if (Vector3Distance(p, pr.position) < minGap + 1.0f)
                return false;
        for (const auto &c : world.chests)
            if (Vector3Distance(p, c.position) < minGap)
                return false;
        for (const auto &ta : world.tideAnchors)
            if (Vector3Distance(p, ta.position) < minGap + 1.2f)
                return false;
        for (const auto &pb : world.pushBoxes)
            if (Vector3Distance(p, pb.position) < minGap + 0.4f)
                return false;
        for (const auto &sw : world.floorSwitches)
            if (Vector3Distance(p, sw.position) < minGap + 0.4f)
                return false;
        for (const auto &tr : world.spikeTraps)
            if (Vector3Distance(p, tr.position) < minGap)
                return false;
        for (const auto &bp : world.breakables)
            if (Vector3Distance(p, bp.position) < minGap * 0.85f)
                return false;
        for (const auto &dc : world.modDecors)
            if (Vector3Distance(p, dc.position) < minGap)
                return false;
        for (const auto &wp : world.props)
            if (Vector3Distance(p, wp.position) < minGap)
                return false;
        if (world.hasStaffAltar && Vector3Distance(p, world.staffAltarPos) < minGap + 0.5f)
            return false;
        if (world.hasKeeperNpc && Vector3Distance(p, world.keeperPos) < minGap)
            return false;
        return true;
    };

    // preferWall: true = tuck neatly into a room corner/wall (chests, bone piles, crate piles);
    //             false = place dramatically in an open chamber center (Tide Anchor, Ember Staff Altar)!
    auto findLogicalTile = [&](float minDFromSpawn, float maxDFromSpawn, float minObjGap,
                               int minOpenNeighbors, bool preferWall) -> Vector3
    {
        Vector3 best{};
        float bestSc = -1e9f;
        for (int y = 2; y < h - 2; ++y)
        {
            for (int x = 2; x < w - 2; ++x)
            {
                if (!IsWalkable(world.navGrid, x, y))
                    continue;
                int openN = IsWalkable(world.navGrid, x + 1, y) + IsWalkable(world.navGrid, x - 1, y) +
                            IsWalkable(world.navGrid, x, y + 1) + IsWalkable(world.navGrid, x, y - 1);
                if (openN < minOpenNeighbors)
                    continue;
                int wallN = (world.wallGrid[static_cast<size_t>(y * w + (x + 1))] != 0) +
                            (world.wallGrid[static_cast<size_t>(y * w + (x - 1))] != 0) +
                            (world.wallGrid[static_cast<size_t>((y + 1) * w + x)] != 0) +
                            (world.wallGrid[static_cast<size_t>((y - 1) * w + x)] != 0);
                if (preferWall && wallN == 0)
                    continue;

                Vector3 p = GridToWorld(world.navGrid, x, y);
                float d = Vector3Distance(p, playerSpawnPos);
                if (d < minDFromSpawn || d > maxDFromSpawn)
                    continue;
                if (!isTileClearOfAllObjects(p, minObjGap))
                    continue;

                float sc = preferWall
                               ? (static_cast<float>(wallN) * 4.0f + fminf(d, 26.0f) * 0.6f)
                               : (d + static_cast<float>(openN) * 3.5f - static_cast<float>(wallN) * 1.5f);
                if (sc > bestSc)
                {
                    bestSc = sc;
                    best = p;
                }
            }
        }
        return (bestSc > -1e8f) ? best : Vector3{9999.0f, 0.0f, 9999.0f};
    };

    // 6. Zone 0: Place Sacred Ember Staff Altar in a proper chamber if not explicitly marked on map
    if (zoneIndex == 0)
    {
        if (!world.hasStaffAltar)
        {
            Vector3 altarPt = findLogicalTile(8.0f, 20.0f, 2.6f, 3, false);
            if (altarPt.x < 9000.0f)
            {
                world.hasStaffAltar = true;
                world.staffAltarTaken = false;
                world.staffAltarPos = altarPt;
            }
        }
    }

    if (zoneIndex == 3)
    {
        // Place the Grand Nighttide Anchor in the deepest inner sanctum of the Molten Foundry
        Vector3 sanctumPos = hasDeepestExit ? deepestExitCandidate : findLogicalTile(18.0f, 999.0f, 2.5f, 4, false);
        if (sanctumPos.x >= 9000.0f)
            sanctumPos = findLogicalTile(12.0f, 999.0f, 2.0f, 3, false);
        if (sanctumPos.x < 9000.0f)
            world.tideAnchors.push_back({sanctumPos, 240.0f, 240.0f, false, 4});
    }

    // 7. Place 1 Tide Anchor (center of a spacious deep room) + Zone Named Mini-Boss guardian + Phantom Night Chest in Zones 0..2
    if (zoneIndex >= 0 && zoneIndex <= 2)
    {
        Vector3 taPos = findLogicalTile(12.0f, 999.0f, 3.0f, 4, false);
        if (taPos.x >= 9000.0f)
            taPos = findLogicalTile(10.0f, 999.0f, 2.6f, 3, false);
        if (taPos.x < 9000.0f)
        {
            world.tideAnchors.push_back({taPos, 120.0f, 120.0f, false, zoneIndex + 1});

            // Spawn the Zone's Named Mini-Boss right beside the Tide Anchor!
            EnemyType mbType = (zoneIndex == 0)
                                   ? EnemyType::CryptBrute
                                   : ((zoneIndex == 1) ? EnemyType::AshCultist : EnemyType::ShadowWraith);
            Vector3 mbPos = taPos;
            int tx = 0, ty = 0;
            WorldToGrid(world.navGrid, taPos, tx, ty);
            static constexpr int MB_OFF[4][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
            for (const auto &o : MB_OFF)
            {
                if (IsWalkable(world.navGrid, tx + o[0], ty + o[1]))
                {
                    mbPos = GridToWorld(world.navGrid, tx + o[0], ty + o[1]);
                    break;
                }
            }
            Enemy miniBoss;
            InitEnemy(miniBoss, mbPos, mbType);
            PromoteEnemyToMiniBoss(miniBoss, zoneIndex);
            world.enemies.push_back(miniBoss);
        }

        Vector3 ncPos = findLogicalTile(9.0f, 999.0f, 2.8f, 3, true);
        if (ncPos.x < 9000.0f)
            world.chests.push_back({ncPos, false, true, 0.0f, true});
    }

    // Ensure every dungeon has 2-3 wall-tucked Treasure Chests + wall-tucked BonePiles & CratePiles (NEVER blocking doors/halls!)
    while (world.chests.size() < 3)
    {
        Vector3 cp = findLogicalTile(7.5f, 999.0f, 3.0f, 3, true);
        if (cp.x >= 9000.0f)
            break;
        world.chests.push_back({cp, false, false, 0.0f, false});
    }
    for (int i = 0; i < 6; ++i)
    {
        Vector3 dp = findLogicalTile(5.0f, 999.0f, 3.2f, 3, true);
        if (dp.x >= 9000.0f)
            break;
        if (i % 2 == 0)
            world.props.push_back({dp, 1.0f, static_cast<float>(i * 60), WorldPropKind::BonePile});
        else
            world.modDecors.push_back({dp, static_cast<float>(i * 45), 1}); // CratePile tucked against room wall!
    }

    // Ensure a Return Portal exists cleanly against the rear wall of the spawn chamber in Zones 1..3
    if (zoneIndex > 0)
    {
        bool hasRet = false;
        for (const auto &pr : world.portals)
            if (pr.isReturn)
                hasRet = true;
        if (!hasRet)
        {
            Vector3 rpPos = findLogicalTile(2.0f, 6.0f, 1.8f, 2, true);
            if (rpPos.x < 9000.0f)
            {
                int rx = 0, ry = 0;
                WorldToGrid(world.navGrid, rpPos, rx, ry);
                bool wallLR = (world.wallGrid[static_cast<size_t>(ry * w + (rx + 1))] != 0) ||
                              (world.wallGrid[static_cast<size_t>(ry * w + (rx - 1))] != 0);
                Portal rp{};
                rp.position = rpPos;
                rp.isReturn = true;
                rp.yawDeg = wallLR ? 90.0f : 0.0f;
                world.portals.push_back(rp);
            }
        }
    }

    // Promote 1-2 distant non-boss enemies to Elite & record spawn roster + NG+ scaling
    int elites = 0;
    for (auto &e : world.enemies)
    {
        if (e.type != EnemyType::Boss && !e.isMiniBoss && elites < 2 &&
            Vector3Distance(e.position, playerSpawnPos) > 14.0f)
        {
            PromoteEnemyToElite(e);
            elites++;
        }
        if (ngPlusLevel > 0)
            ApplyEnemyNgPlusScaling(e, ngPlusLevel);
        world.enemySpawns.push_back({e.position, e.type, e.isElite, e.isMiniBoss, e.miniBossId});
    }

    // Starter Health Flask tucked in a visible side corner near spawn
    Vector3 flaskPt = findLogicalTile(3.0f, 8.5f, 2.0f, 3, true);
    if (flaskPt.x < 9000.0f)
        SpawnPickup(world.pickups, ItemType::HealthPotion, flaskPt, 1);

    RefreshWorldObstacles(world);
    UnloadImage(mapImage);
    return true;
}

void RespawnZoneEnemies(World &world, int ngPlusLevel)
{
    // Preserve defeated Mini-Boss state; respawn standard & Elite zone guardians on player death/rest
    bool miniBossAlive = false;
    for (const auto &e : world.enemies)
    {
        if (e.isMiniBoss && e.state != EnemyState::Dead)
            miniBossAlive = true;
    }

    world.enemies.clear();
    for (const auto &rec : world.enemySpawns)
    {
        if (rec.type == EnemyType::Boss)
            continue;
        if (rec.isMiniBoss && !miniBossAlive)
            continue; // Once a Named Mini-Boss is slain, it stays defeated!
        Enemy e;
        InitEnemy(e, rec.position, rec.type);
        if (rec.isMiniBoss)
            PromoteEnemyToMiniBoss(e, rec.miniBossId - 1);
        else if (rec.isElite)
            PromoteEnemyToElite(e);
        if (ngPlusLevel > 0)
            ApplyEnemyNgPlusScaling(e, ngPlusLevel);
        world.enemies.push_back(e);
    }
}

bool IsNearKeeperNpc(const World &world, Vector3 pos, float maxDist)
{
    if (!world.hasKeeperNpc)
        return false;
    float dx = world.keeperPos.x - pos.x;
    float dz = world.keeperPos.z - pos.z;
    return (dx * dx + dz * dz) <= (maxDist * maxDist);
}

TrapUpdateResult UpdateSpikeTraps(World &world, Player &player, float dt)
{
    TrapUpdateResult res{};
    constexpr float CYCLE_LEN = 4.05f;

    for (auto &trap : world.spikeTraps)
    {
        if (trap.playerHitCooldown > 0.0f)
            trap.playerHitCooldown = fmaxf(0.0f, trap.playerHitCooldown - dt);

        trap.phaseTimer = fmodf(trap.phaseTimer + dt, CYCLE_LEN);
        trap.isWarning = (trap.phaseTimer >= 2.35f && trap.phaseTimer < 2.95f);
        trap.isActive = (trap.phaseTimer >= 2.95f);

        if (!trap.isActive)
            continue;

        // Player impaled on floor spikes (compare relative to trap elevation so outdoor hills work!)
        if (trap.playerHitCooldown <= 0.0f && player.position.y < trap.position.y + 0.45f)
        {
            float dx = player.position.x - trap.position.x;
            float dz = player.position.z - trap.position.z;
            if (fabsf(dx) <= 0.85f && fabsf(dz) <= 0.85f)
            {
                DamageResult dr = DamagePlayer(player, 24.0f, trap.position);
                trap.playerHitCooldown = 0.95f;
                if (dr == DamageResult::Hit || dr == DamageResult::Blocked)
                {
                    res.playerHit = true;
                    res.hitPos = trap.position;
                }
            }
        }

        // Enemies lured onto active spikes take lethal iron damage!
        for (auto &enemy : world.enemies)
        {
            if (enemy.state == EnemyState::Dead || enemy.hitFlashTimer > 0.0f)
                continue;
            float dx = enemy.position.x - trap.position.x;
            float dz = enemy.position.z - trap.position.z;
            if (fabsf(dx) <= 0.90f && fabsf(dz) <= 0.90f)
            {
                bool wasElite = enemy.isElite;
                if (DamageEnemy(enemy, 32.0f, -1, trap.position, 2.0f, false, false))
                {
                    if (enemy.state == EnemyState::Dead)
                    {
                        DropEnemyLoot(world.pickups, enemy);
                        res.enemyKilled = true;
                        res.enemyWasElite = wasElite;
                        res.killPos = enemy.position;
                    }
                }
            }
        }
    }

    return res;
}

const Door *FindNearestClosedDoor(const World &world, Vector3 pos, float maxDist)
{
    int idx = FindNearestClosedDoorIndex(world, pos, maxDist);
    return (idx >= 0) ? &world.doors[static_cast<size_t>(idx)] : nullptr;
}

bool TryOpenNearestDoor(World &world, Player &player, float maxDist)
{
    int idx = FindNearestClosedDoorIndex(world, player.position, maxDist);
    if (idx < 0)
        return false;

    Door &door = world.doors[static_cast<size_t>(idx)];
    if (door.isLocked)
    {
        if (GetItemCount(player, ItemType::Key) <= 0)
            return false;
        player.inventory[ItemType::Key] -= 1;
    }

    door.isOpen = true;
    SetTileWalkable(world.navGrid, door.gridX, door.gridY, true);
    RefreshWorldObstacles(world);
    return true;
}

void SyncWorldDoorsToGrid(World &world)
{
    for (const auto &door : world.doors)
        SetTileWalkable(world.navGrid, door.gridX, door.gridY, door.isOpen);
    for (const auto &sw : world.secretWalls)
    {
        SetTileWalkable(world.navGrid, sw.gridX, sw.gridY, sw.isBroken);
        if (sw.isBroken && sw.gridY >= 0 && sw.gridY < world.navGrid.height &&
            sw.gridX >= 0 && sw.gridX < world.navGrid.width)
        {
            world.wallGrid[static_cast<size_t>(sw.gridY * world.navGrid.width + sw.gridX)] = 0;
        }
    }
    RefreshWorldObstacles(world);
}

const Brazier *FindNearestUnlitBrazier(const World &world, Vector3 pos, float maxDist)
{
    int idx = FindNearestUnlitBrazierIndex(world, pos, maxDist);
    return (idx >= 0) ? &world.braziers[static_cast<size_t>(idx)] : nullptr;
}

bool TryLightNearestBrazier(World &world, Player &player, bool isRainingOutdoors, float maxDist)
{
    if (isRainingOutdoors)
        return false;

    if (GetItemCount(player, ItemType::Fuel) <= 0)
        return false;

    int idx = FindNearestUnlitBrazierIndex(world, player.position, maxDist);
    if (idx < 0)
        return false;

    player.inventory[ItemType::Fuel] -= 1;
    Brazier &brazier = world.braziers[static_cast<size_t>(idx)];
    brazier.isLit = true;
    brazier.flameStrength = 1.0f;
    return true;
}

bool UpdateBraziers(World &world, float rainIntensity, float dt)
{
    bool anyExtinguished = false;
    bool wetOutdoors = world.theme.isOutdoor && (rainIntensity > 0.35f);

    for (auto &brazier : world.braziers)
    {
        if (!brazier.isLit)
            continue;

        if (wetOutdoors)
        {
            // Heavy outdoor rain dampens and extinguishes open braziers over ~10 seconds
            brazier.flameStrength -= dt * 0.10f * rainIntensity;
            if (brazier.flameStrength <= 0.0f)
            {
                brazier.flameStrength = 0.0f;
                brazier.isLit = false;
                anyExtinguished = true;
            }
        }
        else if (brazier.flameStrength < 1.0f)
        {
            brazier.flameStrength = fminf(1.0f, brazier.flameStrength + dt * 0.35f);
        }
    }

    return anyExtinguished;
}

float ComputeFirelightAt(const World &world, Vector3 pos, float timeSec)
{
    float total = 0.0f;
    for (const auto &brazier : world.braziers)
    {
        if (!brazier.isLit)
            continue;
        float dx = brazier.position.x - pos.x;
        float dz = brazier.position.z - pos.z;
        float distSq = dx * dx + dz * dz;
        float rSq = brazier.lightRadius * brazier.lightRadius;
        if (distSq >= rSq)
            continue;

        float dist = sqrtf(distSq);
        float atten = 1.0f - (dist / brazier.lightRadius);
        float flick = 0.90f + 0.10f * sinf(timeSec * 10.0f + brazier.flickerPhase);
        total += atten * atten * flick;
    }
    return Clamp(total, 0.0f, 1.2f);
}

bool IsPointInBrazierLight(const World &world, Vector3 pos)
{
    for (const auto &brazier : world.braziers)
    {
        if (!brazier.isLit)
            continue;
        float dx = brazier.position.x - pos.x;
        float dz = brazier.position.z - pos.z;
        if (dx * dx + dz * dz <= brazier.lightRadius * brazier.lightRadius)
            return true;
    }
    return false;
}

int CountLitBraziers(const World &world)
{
    int count = 0;
    for (const auto &brazier : world.braziers)
    {
        if (brazier.isLit)
            count++;
    }
    return count;
}

void RevealMinimapAround(World &world, Vector3 pos, float radius)
{
    const NavGrid &grid = world.navGrid;
    if (grid.width <= 0 || grid.height <= 0 || world.explored.size() != static_cast<size_t>(grid.width * grid.height))
        return;

    int cx = 0;
    int cy = 0;
    WorldToGrid(grid, pos, cx, cy);
    int tileRad = static_cast<int>(ceilf(radius / grid.blockSize));
    float radSq = radius * radius;

    int minY = std::max(0, cy - tileRad);
    int maxY = std::min(grid.height - 1, cy + tileRad);
    int minX = std::max(0, cx - tileRad);
    int maxX = std::min(grid.width - 1, cx + tileRad);

    for (int y = minY; y <= maxY; ++y)
    {
        for (int x = minX; x <= maxX; ++x)
        {
            Vector3 cellPos = GridToWorld(grid, x, y);
            float dx = cellPos.x - pos.x;
            float dz = cellPos.z - pos.z;
            if (dx * dx + dz * dz <= radSq)
                world.explored[static_cast<size_t>(y * grid.width + x)] = 1;
        }
    }
}

bool IsTileExplored(const World &world, int gx, int gy)
{
    const NavGrid &grid = world.navGrid;
    if (gx < 0 || gx >= grid.width || gy < 0 || gy >= grid.height)
        return false;
    size_t idx = static_cast<size_t>(gy * grid.width + gx);
    return idx < world.explored.size() && world.explored[idx] != 0;
}

const Portal *FindNearestPortal(const World &world, Vector3 pos, float maxDist)
{
    const Portal *nearest = nullptr;
    float bestDistSq = maxDist * maxDist;

    for (const auto &portal : world.portals)
    {
        float dx = portal.position.x - pos.x;
        float dz = portal.position.z - pos.z;
        float distSq = dx * dx + dz * dz;
        if (distSq <= bestDistSq)
        {
            bestDistSq = distSq;
            nearest = &portal;
        }
    }

    return nearest;
}

const Chest *FindNearestClosedChest(const World &world, Vector3 pos, float maxDist, bool isNight)
{
    const Chest *nearest = nullptr;
    float bestDistSq = maxDist * maxDist;

    for (const auto &chest : world.chests)
    {
        if (chest.isOpen)
            continue;
        if (chest.isNightOnly && !isNight)
            continue;
        if (fabsf(chest.position.y - pos.y) > 1.75f)
            continue;
        float dx = chest.position.x - pos.x;
        float dz = chest.position.z - pos.z;
        float distSq = dx * dx + dz * dz;
        if (distSq <= bestDistSq)
        {
            bestDistSq = distSq;
            nearest = &chest;
        }
    }

    return nearest;
}

bool TryOpenNearestChest(World &world, Player &player, Vector3 &outChestPos, int &outGoldAmount,
                         float maxDist, bool isNight)
{
    int bestIdx = -1;
    float bestDistSq = maxDist * maxDist;

    for (size_t i = 0; i < world.chests.size(); ++i)
    {
        const Chest &chest = world.chests[i];
        if (chest.isOpen)
            continue;
        if (chest.isNightOnly && !isNight)
            continue;
        if (fabsf(chest.position.y - player.position.y) > 1.75f)
            continue;
        float dx = chest.position.x - player.position.x;
        float dz = chest.position.z - player.position.z;
        float distSq = dx * dx + dz * dz;
        if (distSq <= bestDistSq)
        {
            bestDistSq = distSq;
            bestIdx = static_cast<int>(i);
        }
    }

    if (bestIdx < 0)
        return false;

    Chest &chest = world.chests[static_cast<size_t>(bestIdx)];
    chest.isOpen = true;
    outChestPos = chest.position;
    outGoldAmount = chest.isNightOnly ? 145 : (chest.isSecret ? 125 : 70);

    // Rich Gold treasury + survival Flasks (no Fuel clutter!)
    player.inventory[ItemType::Gold] += outGoldAmount;
    SpawnPickup(world.pickups, ItemType::HealthPotion,
                {chest.position.x - 0.35f, chest.position.y, chest.position.z + 0.22f}, 1);
    SpawnPickup(world.pickups, ItemType::ManaPotion,
                {chest.position.x + 0.35f, chest.position.y, chest.position.z + 0.22f}, 1);
    return true;
}

int CountRemainingTideAnchors(const World &world)
{
    int rem = 0;
    for (const auto &a : world.tideAnchors)
        if (!a.destroyed)
            rem++;
    return rem;
}

int DamageTideAnchorRay(World &world, Ray ray, float maxDist, float damage, Vector3 &outHitPos)
{
    int bestIdx = -1;
    float bestDist = maxDist + 0.2f;
    Vector3 bestPoint{};

    for (size_t i = 0; i < world.tideAnchors.size(); ++i)
    {
        const TideAnchor &a = world.tideAnchors[i];
        if (a.destroyed)
            continue;
        BoundingBox box = {
            {a.position.x - 0.85f, a.position.y, a.position.z - 0.85f},
            {a.position.x + 0.85f, a.position.y + 3.2f, a.position.z + 0.85f}};
        RayCollision hit = GetRayCollisionBox(ray, box);
        if (hit.hit && hit.distance >= 0.0f && hit.distance <= bestDist)
        {
            bestDist = hit.distance;
            bestPoint = hit.point;
            bestIdx = static_cast<int>(i);
        }
    }

    if (bestIdx < 0)
        return 0;

    outHitPos = bestPoint;
    TideAnchor &a = world.tideAnchors[static_cast<size_t>(bestIdx)];
    a.hp -= damage;
    if (a.hp <= 0.0f)
    {
        a.hp = 0.0f;
        a.destroyed = true;
        return 2;
    }
    return 1;
}

bool DamageTideAnchorRadius(World &world, Vector3 center, float radius, float damage, Vector3 &outDestroyedPos)
{
    bool anyDestroyed = false;
    float rSq = (radius + 1.15f) * (radius + 1.15f);
    for (auto &a : world.tideAnchors)
    {
        if (a.destroyed)
            continue;
        float dx = a.position.x - center.x;
        float dz = a.position.z - center.z;
        if (dx * dx + dz * dz <= rSq)
        {
            a.hp -= damage;
            if (a.hp <= 0.0f)
            {
                a.hp = 0.0f;
                a.destroyed = true;
                outDestroyedPos = {a.position.x, a.position.y + 1.8f, a.position.z};
                anyDestroyed = true;
            }
        }
    }
    return anyDestroyed;
}

bool BuildOpenWorldIsland(World &world, Vector3 &playerSpawnPos, int ngPlusLevel)
{
    ClearWorldData(world);
    world.isOpenWorld = true;
    world.theme = {"Isle of Oakhaven", {72, 92, 118, 255}, {210, 210, 210, 255}, {148, 152, 162, 255}, {62, 66, 76, 255}, true, 1};

    // 90x90 open-world NavGrid spanning -90..+90m (blockSize = 2.0m)
    InitNavGrid(world.navGrid, 90, 90, BLOCK_SIZE);
    size_t cellCount = static_cast<size_t>(90 * 90);
    world.wallGrid.assign(cellCount, 0);
    world.explored.assign(cellCount, 0);

    auto groundPt = [](float x, float z) -> Vector3
    {
        return {x, GetOpenWorldHeight(x, z), z};
    };

    // wallMat: 0=CryptWall, 1=Column(with plinth+cap), 2=ForestTree, 3=QuarryMine, 4=TimberPost, 5=CoastWall
    auto addBlock = [&](float x, float z, float w, float h, float d, uint8_t wallMat = 0)
    {
        float gy = GetOpenWorldHeight(x, z);
        AABB box = {
            {x - w * 0.5f, gy - 1.2f, z - d * 0.5f},
            {x + w * 0.5f, gy + h, z + d * 0.5f}};
        world.wallObstacles.push_back(box);
        world.wallIsPillar.push_back(wallMat);

        // Mark covered NavGrid tiles as unwalkable so AI navigates cleanly around walls!
        int gx0 = 0, gy0 = 0, gx1 = 0, gy1 = 0;
        WorldToGrid(world.navGrid, {x - w * 0.45f, 0.0f, z - d * 0.45f}, gx0, gy0);
        WorldToGrid(world.navGrid, {x + w * 0.45f, 0.0f, z + d * 0.45f}, gx1, gy1);
        for (int ty = std::max(0, std::min(gy0, gy1)); ty <= std::min(world.navGrid.height - 1, std::max(gy0, gy1)); ++ty)
        {
            for (int tx = std::max(0, std::min(gx0, gx1)); tx <= std::min(world.navGrid.width - 1, std::max(gx0, gx1)); ++tx)
            {
                SetTileWalkable(world.navGrid, tx, ty, false);
                world.wallGrid[static_cast<size_t>(ty * world.navGrid.width + tx)] = 1;
            }
        }
    };

    // Visual-only architectural piece (floor flagstones, arch lintels, overhead mine beams!)
    auto addArchVisual = [&](Vector3 center, Vector3 size, int matType, Color tint = WHITE)
    {
        world.archVisuals.push_back({center, size, matType, tint});
    };

    // Handcrafted Stone Gateway Archway (2 solid columns + carved overhead lintel!)
    auto addStoneArch = [&](float cx, float cz, float span, float h, bool alongZ, uint8_t pillarMat = 1, int lintelMat = 0)
    {
        float gy = GetOpenWorldHeight(cx, cz);
        float half = span * 0.5f;
        if (alongZ) // archway opens East-West; pillars sit at cz - half & cz + half
        {
            addBlock(cx, cz - half, 1.35f, h, 1.35f, pillarMat);
            addBlock(cx, cz + half, 1.35f, h, 1.35f, pillarMat);
            addArchVisual({cx, gy + h + 0.38f, cz}, {1.65f, 0.85f, span + 1.8f}, lintelMat, Color{148, 152, 164, 255});
            addArchVisual({cx, gy + h + 0.92f, cz}, {1.20f, 0.35f, span + 0.6f}, lintelMat, Color{118, 122, 134, 255});
        }
        else // archway opens North-South; pillars sit at cx - half & cx + half
        {
            addBlock(cx - half, cz, 1.35f, h, 1.35f, pillarMat);
            addBlock(cx + half, cz, 1.35f, h, 1.35f, pillarMat);
            addArchVisual({cx, gy + h + 0.38f, cz}, {span + 1.8f, 0.85f, 1.65f}, lintelMat, Color{148, 152, 164, 255});
            addArchVisual({cx, gy + h + 0.92f, cz}, {span + 0.6f, 0.35f, 1.20f}, lintelMat, Color{118, 122, 134, 255});
        }
    };

    auto addMezzanine = [&](float cx, float cz, float widthX, float depthZ, float height, int climbAxis, bool isWood, bool withChest)
    {
        float baseY = GetOpenWorldHeight(cx, cz);
        float deckTopY = baseY + height;
        WalkablePlatform plat{};
        plat.box.min = {cx - widthX * 0.5f, deckTopY - 0.24f, cz - depthZ * 0.5f};
        plat.box.max = {cx + widthX * 0.5f, deckTopY, cz + depthZ * 0.5f};
        plat.groundBaseY = baseY;
        plat.isWood = isWood;
        world.platforms.push_back(plat);

        StairRamp st{};
        st.climbAxis = climbAxis;
        st.stepCount = 9;
        st.isWood = isWood;
        if (climbAxis == 1) // climb -X (stairs on +X east side)
        {
            st.minPos = {plat.box.max.x - 0.05f, baseY, cz - 0.90f};
            st.maxPos = {plat.box.max.x + 2.75f, deckTopY, cz + 0.90f};
        }
        else if (climbAxis == 0) // climb +X (stairs on -X west side)
        {
            st.minPos = {plat.box.min.x - 2.75f, baseY, cz - 0.90f};
            st.maxPos = {plat.box.min.x + 0.05f, deckTopY, cz + 0.90f};
        }
        else if (climbAxis == 2) // climb +Z (stairs on -Z north side)
        {
            st.minPos = {cx - 0.90f, baseY, plat.box.min.z - 2.75f};
            st.maxPos = {cx + 0.90f, deckTopY, plat.box.min.z + 0.05f};
        }
        else // climb -Z (stairs on +Z south side)
        {
            st.minPos = {cx - 0.90f, baseY, plat.box.max.z - 0.05f};
            st.maxPos = {cx + 0.90f, deckTopY, plat.box.max.z + 2.75f};
        }
        world.stairRamps.push_back(st);

        if (withChest)
            world.chests.push_back({{cx, deckTopY, cz}, false, true, 0.0f, false});
    };

    auto addEnemy = [&](float x, float z, EnemyType type, bool elite = false)
    {
        Enemy e;
        InitEnemy(e, groundPt(x, z), type);
        if (elite)
            PromoteEnemyToElite(e);
        if (ngPlusLevel > 0)
            ApplyEnemyNgPlusScaling(e, ngPlusLevel);
        world.enemies.push_back(e);
        world.enemySpawns.push_back({e.position, type, elite});
    };

    auto addBrazier = [&](float x, float z, bool lit)
    {
        Brazier b{};
        b.position = groundPt(x, z);
        b.isLit = lit;
        b.lightRadius = 7.8f;
        b.flickerPhase = x * 0.31f + z * 0.19f;
        b.flameStrength = 1.0f;
        world.braziers.push_back(b);
    };

    // =========================================================================
    // 1. CENTRAL OAKHAVEN SANCTUARY COURTYARD (0, 0) — 100% Flat at y = 1.50m
    //    Player spawns facing directly North through the glowing Sanctuary fire,
    //    through the North Stone Archway, straight up to the 28m Lighthouse!
    // =========================================================================
    constexpr float HUB_Y = 1.50f;
    playerSpawnPos = {0.0f, HUB_Y, 6.2f};
    addBrazier(0.0f, 0.0f, true); // Central Sanctuary Fire (already lit)
    world.hasRestBrazier = true;
    world.lastRestBrazierPos = playerSpawnPos;
    world.hasKeeperNpc = false;

    // Flagstone Courtyard Plaza Paving (crisp stone terrace flush with y = 1.50m)
    addArchVisual({0.0f, HUB_Y - 0.04f, 0.0f}, {20.4f, 0.12f, 20.4f}, 1, Color{150, 152, 162, 255});
    addArchVisual({0.0f, HUB_Y - 0.02f, 0.0f}, {7.5f, 0.12f, 7.5f}, 6, Color{178, 174, 164, 255});

    // 4 Cardinal Stone Gateway Archways (N=Lighthouse, E=Crypt, S=Quarry, W=Mire Woods)
    addStoneArch(0.0f, -10.5f, 6.4f, 4.1f, false, 1, 5); // North Archway -> Old Lighthouse
    addStoneArch(0.0f, 10.5f, 6.0f, 3.8f, false, 1, 0);  // South Archway -> Abandoned Quarry
    addStoneArch(10.5f, 0.0f, 6.0f, 3.9f, true, 1, 0);   // East Archway -> Sunken Crypt
    addStoneArch(-10.5f, 0.0f, 6.0f, 3.7f, true, 1, 0);  // West Archway -> Mire Woods

    // Low ruined courtyard parapet walls connecting the 4 corners cleanly
    addBlock(-7.6f, -10.5f, 6.2f, 1.55f, 1.15f, 5);
    addBlock(7.6f, -10.5f, 6.2f, 1.65f, 1.15f, 5);
    addBlock(-7.6f, 10.5f, 6.2f, 1.45f, 1.15f, 0);
    addBlock(7.6f, 10.5f, 6.2f, 1.55f, 1.15f, 0);
    addBlock(-10.5f, -7.6f, 1.15f, 1.50f, 6.2f, 0);
    addBlock(-10.5f, 7.6f, 1.15f, 1.65f, 6.2f, 0);
    addBlock(10.5f, -7.6f, 1.15f, 1.75f, 6.2f, 0);
    addBlock(10.5f, 7.6f, 1.15f, 1.45f, 6.2f, 0);

    // Logical Sanctuary corner supplies (tucked neatly against courtyard wall corners!)
    SpawnPickup(world.pickups, ItemType::Fuel, {-6.2f, HUB_Y, 5.8f}, 1);
    world.breakables.push_back({{-8.6f, HUB_Y, 7.8f}, false, false});
    world.breakables.push_back({{-8.6f, HUB_Y, 6.7f}, true, false});
    world.breakables.push_back({{8.6f, HUB_Y, 7.4f}, true, false});

    // Roadside stone milestone pillars along East & South roads so routes feel ancient & intentional
    addBlock(20.0f, -3.8f, 0.9f, 2.1f, 0.9f, 1);
    addBlock(20.0f, 3.8f, 0.9f, 1.7f, 0.9f, 1);
    addBlock(-3.8f, 21.0f, 0.9f, 2.0f, 0.9f, 3);
    addBlock(3.8f, 21.0f, 0.9f, 1.6f, 0.9f, 3);

    // =========================================================================
    // 2. EAST REGION — SUNKEN CRYPT CATHEDRAL RUINS (+46, 0) — 100% Flat y = 1.75m
    //    Structured gothic nave with flagstone floor, entry arch, side-chapel
    //    Ember Staff Altar, southern 2nd-floor Choir Loft, Push-Box & Tide Anchor I!
    // =========================================================================
    constexpr float CRYPT_Y = 1.75f;
    addBrazier(28.0f, 3.4f, false); // Roadside crypt entrance brazier
    // Full dark Crypt Flagstone Nave Floor + Apse Floor (no grass inside the temple!)
    addArchVisual({46.0f, CRYPT_Y - 0.04f, 0.0f}, {29.0f, 0.12f, 24.4f}, 1, Color{130, 134, 146, 255});
    addArchVisual({46.0f, CRYPT_Y - 0.02f, 0.0f}, {27.0f, 0.12f, 5.4f}, 6, Color{162, 164, 174, 255});

    // Grand Western Cathedral Entry Archway connected directly to East Road!
    addStoneArch(31.5f, 0.0f, 6.2f, 4.4f, true, 1, 0);
    addBlock(31.5f, -8.2f, 1.5f, 3.8f, 8.2f, 0);
    addBlock(31.5f, 8.2f, 1.5f, 3.2f, 8.2f, 0);

    // Ruined Outer Nave Walls (varied broken heights for authentic gothic ruin silhouette)
    addBlock(40.0f, -12.4f, 14.0f, 4.1f, 1.6f, 0);
    addBlock(54.0f, -12.4f, 12.0f, 2.9f, 1.6f, 0);
    addBlock(40.0f, 12.4f, 14.0f, 3.7f, 1.6f, 0);
    addBlock(54.0f, 12.4f, 12.0f, 4.2f, 1.6f, 0);
    // Eastern Apse Sanctum Back Walls framing Tide Anchor I
    addBlock(61.2f, -7.2f, 1.8f, 4.6f, 10.5f, 0);
    addBlock(61.2f, 7.2f, 1.8f, 4.6f, 10.5f, 0);
    addBlock(62.2f, 0.0f, 1.6f, 3.4f, 6.2f, 0);

    // 6 Carved Nave Columns with broken stone transverse arch ribs overhead!
    for (int i = 0; i < 3; ++i)
    {
        float px = 38.5f + static_cast<float>(i) * 7.5f;
        addBlock(px, -6.2f, 1.35f, 4.2f, 1.35f, 1);
        addBlock(px, 6.2f, 1.35f, 4.2f, 1.35f, 1);
        if (i == 0 || i == 2)
            addArchVisual({px, CRYPT_Y + 4.45f, 0.0f}, {1.2f, 0.72f, 13.6f}, 0, Color{136, 140, 152, 255});
    }

    // Northern Side-Chapel Shrine: Discoverable Sacred Ember Staff Altar!
    world.hasStaffAltar = true;
    world.staffAltarTaken = false;
    world.staffAltarPos = {44.0f, CRYPT_Y, -9.2f};
    addArchVisual({44.0f, CRYPT_Y + 0.03f, -9.2f}, {5.4f, 0.14f, 4.2f}, 6, Color{185, 175, 155, 255});

    // Southern 2nd-Floor Stone Choir Loft Mezzanine flush against Southern Nave Wall!
    addMezzanine(48.0f, 9.2f, 4.6f, 4.0f, 2.15f, 0, false, true);

    // Central Transept Push-Box + Floor Switch Puzzle on flat flagstones
    world.pushBoxes.push_back({{40.5f, CRYPT_Y, 2.2f}, {40.5f, CRYPT_Y, 2.2f}, 0.0f});
    world.floorSwitches.push_back({{44.5f, CRYPT_Y, 2.2f}, {44.5f, CRYPT_Y, -1.6f}, 0.0f, false, false});

    // Tide Anchor I enshrined inside the Eastern Apse Sanctum!
    world.tideAnchors.push_back({{58.0f, CRYPT_Y, 0.0f}, 120.0f, 120.0f, false, 1});

    // Bone piles & crypt crates tucked logically beside columns and alcoves
    world.props.push_back({{41.2f, CRYPT_Y, -10.4f}, 1.0f, 25.0f, WorldPropKind::BonePile});
    world.props.push_back({{46.8f, CRYPT_Y, -10.4f}, 0.95f, 140.0f, WorldPropKind::BonePile});
    world.props.push_back({{34.5f, CRYPT_Y, -10.0f}, 1.05f, 80.0f, WorldPropKind::BonePile});
    world.props.push_back({{58.5f, CRYPT_Y, 9.8f}, 1.0f, 210.0f, WorldPropKind::BonePile});
    world.breakables.push_back({{34.5f, CRYPT_Y, 9.8f}, false, false});
    world.breakables.push_back({{35.7f, CRYPT_Y, 10.2f}, true, false});
    world.breakables.push_back({{57.5f, CRYPT_Y, -9.8f}, true, false});
    SpawnPickup(world.pickups, ItemType::ManaPotion, {37.0f, CRYPT_Y, -2.5f}, 1);

    // Crypt Guardians (logical patrol positions inside the Cathedral)
    addEnemy(27.0f, -1.8f, EnemyType::Skeleton);
    addEnemy(41.0f, -2.8f, EnemyType::Skeleton);
    addEnemy(48.0f, -5.5f, EnemyType::CursedGuard);
    addEnemy(53.0f, 3.2f, EnemyType::Skeleton);
    addEnemy(55.5f, -1.5f, EnemyType::CursedGuard, true);

    // =========================================================================
    // 3. WEST REGION — MIRE WOODS & TIMBER WATCHTOWER (-46, 0)
    //    Timber palisade gate, organic clustered forest, flat Watchtower camp
    //    with stacked crates beneath deck, Fireball Target & Standing Stone Grove!
    // =========================================================================
    // Timber Palisade Entrance Gate at x = -22 framing the winding Mire Trail!
    {
        float gateY = GetOpenWorldHeight(-22.0f, 0.0f);
        addBlock(-22.0f, -3.2f, 0.85f, 3.8f, 0.85f, 4);
        addBlock(-22.0f, 3.2f, 0.85f, 3.8f, 0.85f, 4);
        addArchVisual({-22.0f, gateY + 3.55f, 0.0f}, {0.75f, 0.52f, 7.6f}, 4, Color{112, 82, 54, 255});
        addBlock(-22.0f, -6.2f, 0.75f, 2.2f, 4.6f, 4);
        addBlock(-22.0f, 6.2f, 0.75f, 2.2f, 4.6f, 4);
    }

    // Watchtower Camp Clearing (-42, +5) — 100% Flat at y = 1.40m
    constexpr float WT_Y = 1.40f;
    addBrazier(-35.5f, 3.2f, false); // Campfire right outside the Watchtower stairs!
    addMezzanine(-42.0f, 6.0f, 4.6f, 4.2f, 2.25f, 1, true, true);
    // Logical stacked supply crates & barrels sheltered right underneath/beside Watchtower!
    world.breakables.push_back({{-43.2f, WT_Y, 6.6f}, false, false});
    world.breakables.push_back({{-42.0f, WT_Y, 7.0f}, true, false});
    world.breakables.push_back({{-40.8f, WT_Y, 6.5f}, false, false});
    SpawnPickup(world.pickups, ItemType::Fuel, {-33.5f, WT_Y, 4.5f}, 1);

    // Runic Fireball Target Obelisk on a mossy knoll across the clearing
    world.fireballTargets.push_back({groundPt(-47.0f, -10.5f), groundPt(-45.0f, -8.5f), false});

    // Deep Mire Sacred Grove (-60, -4) — 100% Flat at y = 1.35m with 6 Standing Stones & Tide Anchor II!
    constexpr float GROVE_Y = 1.35f;
    addBrazier(-54.0f, 4.5f, false);
    addArchVisual({-60.0f, GROVE_Y - 0.04f, -4.0f}, {11.0f, 0.10f, 11.0f}, 1, Color{102, 112, 108, 255});
    for (int i = 0; i < 6; ++i)
    {
        float ang = static_cast<float>(i) * (PI * 2.0f / 6.0f) + 0.35f;
        float sx = -60.0f + cosf(ang) * 6.8f;
        float sz = -4.0f + sinf(ang) * 6.8f;
        // Leave eastern entrance gap toward trail
        if (cosf(ang) > 0.72f)
            continue;
        addBlock(sx, sz, 1.15f, 2.8f + static_cast<float>(i % 3) * 0.55f, 1.15f, 1);
    }
    world.tideAnchors.push_back({{-60.0f, GROVE_Y, -4.0f}, 120.0f, 120.0f, false, 2});

    // Mire Woods Guardians (stalking the trail, Watchtower & Sacred Grove)
    addEnemy(-27.0f, -2.5f, EnemyType::Goblin);
    addEnemy(-38.0f, 1.5f, EnemyType::Goblin);
    addEnemy(-46.0f, -3.5f, EnemyType::ShadowWraith);
    addEnemy(-56.0f, -7.5f, EnemyType::Goblin, true);
    addEnemy(-58.0f, 1.0f, EnemyType::ShadowWraith);

    // =========================================================================
    // 4. SOUTH REGION — ABANDONED QUARRY & MINE WORKS (0, +48) — 100% Flat y = 1.45m
    //    Uses wall_mine.png (wallMat = 3), overhead wooden Mine Support Arches,
    //    walled Spike Trap tunnel choke, Mine Scaffolding & Tide Anchor III!
    // =========================================================================
    constexpr float QUARRY_Y = 1.45f;
    addBrazier(4.2f, 29.5f, false); // Quarry entrance brazier
    // Slate quarry excavation floor
    addArchVisual({0.0f, QUARRY_Y - 0.04f, 48.0f}, {28.0f, 0.12f, 30.0f}, 3, Color{138, 128, 118, 255});

    // Fortified Quarry Entry Gorge (z = 33..41) with overhead Mine Timber Beams & embedded Spike Traps!
    addBlock(-5.5f, 36.5f, 4.0f, 4.4f, 9.0f, 3);
    addBlock(5.5f, 36.5f, 4.0f, 4.4f, 9.0f, 3);
    for (int i = 0; i < 3; ++i)
    {
        float bz = 33.2f + static_cast<float>(i) * 3.4f;
        // Heavy timber mine portal frame spanning across the gorge!
        addArchVisual({-3.2f, QUARRY_Y + 2.1f, bz}, {0.42f, 4.2f, 0.42f}, 4, Color{102, 74, 48, 255});
        addArchVisual({3.2f, QUARRY_Y + 2.1f, bz}, {0.42f, 4.2f, 0.42f}, 4, Color{102, 74, 48, 255});
        addArchVisual({0.0f, QUARRY_Y + 4.15f, bz}, {7.2f, 0.46f, 0.52f}, 4, Color{114, 82, 52, 255});

        // 3 Iron Spike Traps logically embedded inside the fortified mine tunnel (with room to time or sidestep!)
        SpikeTrap tr{};
        tr.position = {(i == 1) ? 0.0f : ((i == 0) ? -1.1f : 1.1f), QUARRY_Y, bz};
        tr.cycleOffset = static_cast<float>(i) * 1.25f;
        tr.phaseTimer = tr.cycleOffset;
        world.spikeTraps.push_back(tr);
    }

    // Terraced Quarry Cliff Walls enclosing East, West & South Pit Head (wall_mine.png!)
    addBlock(-14.2f, 49.0f, 3.2f, 4.8f, 19.0f, 3);
    addBlock(14.2f, 49.0f, 3.2f, 4.6f, 19.0f, 3);
    addBlock(-9.5f, 61.5f, 11.0f, 5.2f, 3.0f, 3);
    addBlock(9.5f, 61.5f, 11.0f, 5.2f, 3.0f, 3);
    addBlock(0.0f, 63.2f, 9.0f, 4.2f, 2.2f, 3);

    // 2-Story Wooden Mine Scaffolding flush against West Quarry Wall + stacked barrels beneath!
    addMezzanine(-9.8f, 48.0f, 4.6f, 4.4f, 2.20f, 1, true, true);
    world.breakables.push_back({{-10.8f, QUARRY_Y, 47.4f}, true, false});
    world.breakables.push_back({{-9.5f, QUARRY_Y, 48.6f}, false, false});
    world.breakables.push_back({{-11.2f, QUARRY_Y, 52.5f}, true, false});
    world.props.push_back({{11.5f, QUARRY_Y, 43.0f}, 1.25f, 40.0f, WorldPropKind::RockCluster});
    world.props.push_back({{11.2f, QUARRY_Y, 58.0f}, 1.10f, 160.0f, WorldPropKind::BonePile});

    // Quarry Sorting Floor Push-Box + Switch & Eastern Cliff Fireball Target
    world.pushBoxes.push_back({{6.5f, QUARRY_Y, 45.5f}, {6.5f, QUARRY_Y, 45.5f}, 0.0f});
    world.floorSwitches.push_back({{6.5f, QUARRY_Y, 49.5f}, {9.8f, QUARRY_Y, 49.5f}, 0.0f, false, false});
    world.fireballTargets.push_back({{10.2f, QUARRY_Y, 55.5f}, {7.8f, QUARRY_Y, 55.5f}, false});
    SpawnPickup(world.pickups, ItemType::Fuel, {2.8f, QUARRY_Y, 27.5f}, 1);

    // Tide Anchor III inside the Deep Quarry Pit Head!
    world.tideAnchors.push_back({{0.0f, QUARRY_Y, 59.5f}, 120.0f, 120.0f, false, 3});

    // Quarry Guardians
    addEnemy(-2.5f, 31.0f, EnemyType::Skeleton);
    addEnemy(3.5f, 44.5f, EnemyType::CursedGuard);
    addEnemy(-4.5f, 54.5f, EnemyType::CursedGuard, true);
    addEnemy(5.5f, 56.5f, EnemyType::ShadowWraith);

    // =========================================================================
    // 5. NORTH REGION — OLD LIGHTHOUSE PROMONTORY (0, -58) — 100% Flat y = 3.80m
    //    Climbing Coastal Causeway -> Twin Watch Braziers -> Circular Flagstone
    //    Boss Arena -> Ser Aldric -> Detailed 28m Oakhaven Lighthouse at (0, -73)!
    // =========================================================================
    constexpr float LH_Y = 3.80f;

    // Coastal Causeway stone parapet pillars climbing North from z = -18 to -42
    for (int i = 0; i < 4; ++i)
    {
        float pz = -18.0f - static_cast<float>(i) * 7.5f;
        addBlock(-5.6f, pz, 1.25f, 2.3f + (i % 2) * 0.45f, 1.25f, 5);
        addBlock(5.6f, pz, 1.25f, 2.3f + ((i + 1) % 2) * 0.45f, 1.25f, 5);
    }
    // Twin Braziers flanking the top of the Lighthouse Causeway
    addBrazier(-5.2f, -43.5f, false);
    addBrazier(5.2f, -43.5f, false);
    SpawnPickup(world.pickups, ItemType::HealthPotion, {-2.4f, GetOpenWorldHeight(-2.4f, -34.0f), -34.0f}, 1);

    // Grand Circular Flagstone Boss Arena Plateau at (0, -58, y = 3.80m)
    addArchVisual({0.0f, LH_Y - 0.04f, -58.0f}, {26.0f, 0.12f, 24.0f}, 6, Color{144, 150, 162, 255});
    addArchVisual({0.0f, LH_Y - 0.02f, -58.0f}, {15.0f, 0.12f, 15.0f}, 1, Color{168, 172, 182, 255});

    // Low ruined coastal stone ring parapet framing the Boss Arena cliff edges (leaves South entry & North Lighthouse open)
    for (int i = 0; i < 12; ++i)
    {
        float ang = static_cast<float>(i) * (PI * 2.0f / 12.0f);
        float px = cosf(ang) * 14.5f;
        float pz = -58.0f + sinf(ang) * 13.5f;
        // Keep South entry causeway & North Lighthouse walkway open!
        if (fabsf(px) < 5.5f && pz > -47.0f)
            continue;
        if (fabsf(px) < 5.5f && pz < -68.0f)
            continue;
        addBlock(px, pz, 2.4f, 1.45f + static_cast<float>(i % 3) * 0.45f, 1.3f, 5);
    }

    // 2nd-Floor Coastal Stone Watch Balcony flush inside Eastern Boss Arena edge!
    addMezzanine(10.2f, -56.0f, 4.2f, 4.2f, 2.25f, 0, false, true);
    world.breakables.push_back({{-10.2f, LH_Y, -51.5f}, true, false});
    world.breakables.push_back({{-11.0f, LH_Y, -52.6f}, false, false});

    // Deepest sanctum guarded by Royal Cursed Guards (Final Boss removed)
    addEnemy(0.0f, -60.0f, EnemyType::CursedGuard);

    // Solid circular collider for the towering 28m Oakhaven Lighthouse base at (0, -73)!
    addBlock(0.0f, -73.0f, 7.6f, 22.0f, 7.6f, 2); // wallMat=2 skips cube draw (drawn as sculpted Lighthouse spire!)

    // =========================================================================
    // 6. SCENIC PHANTOM NIGHTTIDE CHESTS & HIDDEN ALCOVE CHESTS (logical spots!)
    // =========================================================================
    // 3 Phantom Nighttide Chests on scenic coastal overlooks (materialize ONLY at Night!)
    world.chests.push_back({groundPt(-30.0f, -32.0f), false, true, 0.0f, true}); // NW Ocean Cliff Overlook
    world.chests.push_back({groundPt(32.0f, -26.0f), false, true, 0.0f, true});  // NE Crypt Ruin Overlook
    world.chests.push_back({groundPt(28.0f, 32.0f), false, true, 0.0f, true});   // SE Quarry Cove Overlook
    // Marker ruin stones beside each scenic overlook so players spot them naturally!
    addBlock(-31.8f, -33.2f, 1.2f, 2.2f, 1.2f, 5);
    addBlock(33.5f, -27.2f, 1.2f, 2.4f, 1.2f, 0);
    addBlock(29.5f, 33.4f, 1.2f, 2.1f, 1.2f, 3);

    // 2 Standard Treasure Chests tucked logically behind landmark ruins (not random grass!)
    world.chests.push_back({{56.5f, CRYPT_Y, -10.0f}, false, false, 0.0f, false}); // Crypt NE corner alcove
    world.chests.push_back({{-11.2f, QUARRY_Y, 58.2f}, false, false, 0.0f, false}); // Quarry SW rock ledge

    // =========================================================================
    // 7. ORGANIC CLUSTERED PINE FOREST (~135 natural trees, ZERO grid look!)
    //    Dense wild forest in West Mire Woods & picturesque clusters along ridges
    // =========================================================================
    for (int i = 0; i < 420 && world.forestTrees.size() < 138; ++i)
    {
        unsigned int h = PixelHash(i * 13 + 7, i * 29 + 3, 991);
        float ang = static_cast<float>(h % 3600) * (PI * 2.0f / 3600.0f);
        float rad = 16.5f + static_cast<float>((h >> 12) % 560) * 0.1f;
        float wx = cosf(ang) * rad;
        float wz = sinf(ang) * rad;

        // Concentrate lush forest in West Mire Woods & outer green ridges; sparse elsewhere
        bool inWestWoods = (wx < -18.0f && fabsf(wz) < 42.0f);
        if (!inWestWoods && (h % 3) != 0)
            continue;

        // Keep ALL 4 roads, Sanctuary, Crypt, Quarry, Watchtower, Grove & Lighthouse clear!
        if (sqrtf(wx * wx + wz * wz) < 16.5f)
            continue;
        if (fabsf(wx) < 8.8f && wz < 36.0f)
            continue; // North Causeway & South Road
        if (fabsf(wz) < 6.8f && wx > 8.0f && wx < 66.0f)
            continue; // East Crypt Road
        if (wx < -8.0f && wx > -64.0f)
        {
            float trailZ = 2.0f * sinf(wx * 0.13f);
            if (fabsf(wz - trailZ) < 5.0f)
                continue; // West Mire winding trail
        }
        if (wx > 27.0f && wx < 66.0f && fabsf(wz) < 16.5f)
            continue; // Crypt Ruins footprint
        if (fabsf(wx) < 18.5f && wz > 28.0f && wz < 67.0f)
            continue; // Quarry footprint
        if (fabsf(wx) < 21.0f && wz < -38.0f)
            continue; // Lighthouse arena & headland
        if (sqrtf((wx + 42.0f) * (wx + 42.0f) + (wz - 5.0f) * (wz - 5.0f)) < 9.5f)
            continue; // Watchtower clearing
        if (sqrtf((wx + 60.0f) * (wx + 60.0f) + (wz + 4.0f) * (wz + 4.0f)) < 9.5f)
            continue; // Mire Sacred Grove

        Vector3 tp = groundPt(wx, wz);
        if (tp.y < 0.55f)
            continue; // Never grow pine trees inside ocean surf!

        bool tooClose = false;
        for (const auto &prev : world.forestTrees)
            if (Vector3DistanceSqr(tp, prev) < 4.6f * 4.6f)
            {
                tooClose = true;
                break;
            }
        for (const auto &b : world.braziers)
            if (Vector3Distance(tp, b.position) < 4.8f)
                tooClose = true;
        for (const auto &ft : world.fireballTargets)
            if (Vector3Distance(tp, ft.position) < 4.8f)
                tooClose = true;
        for (const auto &c : world.chests)
            if (Vector3Distance(tp, c.position) < 4.0f)
                tooClose = true;
        if (tooClose)
            continue;

        world.forestTrees.push_back(tp);
        world.wallObstacles.push_back({{tp.x - 0.42f, tp.y - 0.5f, tp.z - 0.42f},
                                       {tp.x + 0.42f, tp.y + 4.6f, tp.z + 0.42f}});
        world.wallIsPillar.push_back(2);

        // Organic woodland dressing (grass tufts & mossy boulders clustered around trees!)
        if ((h & 3) == 0)
            world.props.push_back({groundPt(wx + 1.3f, wz - 1.1f), 0.95f + static_cast<float>(h % 4) * 0.14f, 0.0f, WorldPropKind::GrassTuft});
        else if ((h % 7) == 0)
            world.props.push_back({groundPt(wx - 1.4f, wz + 1.2f), 1.05f + static_cast<float>(h % 3) * 0.2f, 0.0f, WorldPropKind::RockCluster});
    }

    // 14 Dramatic Offshore Sea Stacks encircling the 170m island!
    for (int i = 0; i < 14; ++i)
    {
        float ang = static_cast<float>(i) * (PI * 2.0f / 14.0f) + 0.22f;
        float rad = 96.0f + static_cast<float>((i * 19) % 22);
        float sc = 1.25f + static_cast<float>(i % 4) * 0.45f;
        world.props.push_back({{cosf(ang) * rad, -2.4f, sinf(ang) * rad}, sc, 0.0f, WorldPropKind::SeaStack});
    }

    RefreshWorldObstacles(world);
    return true;
}

bool IsNearStaffAltar(const World &world, Vector3 pos, float maxDist)
{
    if (!world.hasStaffAltar || world.staffAltarTaken)
        return false;
    float dx = world.staffAltarPos.x - pos.x;
    float dz = world.staffAltarPos.z - pos.z;
    return (dx * dx + dz * dz) <= (maxDist * maxDist);
}

bool TryClaimStaffAltar(World &world, Player &player, Vector3 &outAltarPos, float maxDist)
{
    if (!IsNearStaffAltar(world, player.position, maxDist))
        return false;
    world.staffAltarTaken = true;
    player.hasEmberStaff = true;
    outAltarPos = world.staffAltarPos;
    return true;
}

static void SpawnBreakableLoot(World &world, Vector3 pos, int ngPlusLevel)
{
    float ngMult = 1.0f + static_cast<float>(std::max(0, ngPlusLevel)) * 0.45f;
    int roll = GetRandomValue(0, 99);
    if (roll < 55)
    {
        int gold = static_cast<int>(roundf(static_cast<float>(GetRandomValue(10, 22)) * ngMult));
        SpawnPickup(world.pickups, ItemType::Gold, pos, gold);
    }
    else if (roll < 80)
    {
        SpawnPickup(world.pickups, ItemType::HealthPotion, pos, 1);
    }
    else
    {
        SpawnPickup(world.pickups, ItemType::ManaPotion, pos, 1);
    }
}

bool DamageBreakableRay(World &world, Ray ray, float maxDist, Vector3 &outBrokenPos, int ngPlusLevel,
                        bool *outWasExplosive)
{
    if (outWasExplosive != nullptr)
        *outWasExplosive = false;

    int bestIdx = -1;
    float bestDist = maxDist + 0.1f;

    for (size_t i = 0; i < world.breakables.size(); ++i)
    {
        const BreakableProp &bp = world.breakables[i];
        if (bp.isBroken)
            continue;
        BoundingBox box = {
            {bp.position.x - 0.48f, bp.position.y, bp.position.z - 0.48f},
            {bp.position.x + 0.48f, bp.position.y + 1.05f, bp.position.z + 0.48f}};
        RayCollision hit = GetRayCollisionBox(ray, box);
        if (hit.hit && hit.distance >= 0.0f && hit.distance <= bestDist)
        {
            bestDist = hit.distance;
            bestIdx = static_cast<int>(i);
        }
    }

    if (bestIdx < 0)
        return false;

    BreakableProp &bp = world.breakables[static_cast<size_t>(bestIdx)];
    bp.isBroken = true;
    outBrokenPos = {bp.position.x, bp.position.y + 0.45f, bp.position.z};
    if (bp.isExplosive)
    {
        if (outWasExplosive != nullptr)
            *outWasExplosive = true;
    }
    else
    {
        SpawnBreakableLoot(world, bp.position, ngPlusLevel);
    }
    return true;
}

bool DamageBreakableRadius(World &world, Vector3 center, float radius, Vector3 &outBrokenPos, int ngPlusLevel)
{
    bool any = false;
    float rSq = (radius + 0.6f) * (radius + 0.6f);
    for (auto &bp : world.breakables)
    {
        if (bp.isBroken)
            continue;
        float dx = bp.position.x - center.x;
        float dz = bp.position.z - center.z;
        if (dx * dx + dz * dz <= rSq)
        {
            bp.isBroken = true;
            outBrokenPos = {bp.position.x, bp.position.y + 0.45f, bp.position.z};
            SpawnBreakableLoot(world, bp.position, ngPlusLevel);
            any = true;
        }
    }
    return any;
}

const LoreTablet *FindNearestLoreTablet(const World &world, Vector3 pos, float maxDist)
{
    const LoreTablet *nearest = nullptr;
    float bestDistSq = maxDist * maxDist;
    for (const auto &tab : world.loreTablets)
    {
        float dx = tab.position.x - pos.x;
        float dz = tab.position.z - pos.z;
        float distSq = dx * dx + dz * dz;
        if (distSq <= bestDistSq)
        {
            bestDistSq = distSq;
            nearest = &tab;
        }
    }
    return nearest;
}

int TryReadNearestLoreTablet(World &world, Vector3 pos, bool &outFirstTimeRead, float maxDist)
{
    int bestIdx = -1;
    float bestDistSq = maxDist * maxDist;
    for (size_t i = 0; i < world.loreTablets.size(); ++i)
    {
        float dx = world.loreTablets[i].position.x - pos.x;
        float dz = world.loreTablets[i].position.z - pos.z;
        float distSq = dx * dx + dz * dz;
        if (distSq <= bestDistSq)
        {
            bestDistSq = distSq;
            bestIdx = static_cast<int>(i);
        }
    }
    if (bestIdx < 0)
        return -1;

    LoreTablet &tab = world.loreTablets[static_cast<size_t>(bestIdx)];
    outFirstTimeRead = !tab.isRead;
    tab.isRead = true;
    return tab.loreId;
}

static void BreakSecretWall(World &world, SecretWall &sw)
{
    sw.isBroken = true;
    sw.hp = 0;
    SetTileWalkable(world.navGrid, sw.gridX, sw.gridY, true);
    if (sw.gridY >= 0 && sw.gridY < world.navGrid.height &&
        sw.gridX >= 0 && sw.gridX < world.navGrid.width)
    {
        world.wallGrid[static_cast<size_t>(sw.gridY * world.navGrid.width + sw.gridX)] = 0;
    }
    RefreshWorldObstacles(world);

    // Reveal a hidden Secret Relic Chest right inside the shattered masonry!
    world.chests.push_back({sw.position, false, true});
}

int DamageSecretWallRay(World &world, Ray ray, float maxDist, int damage, Vector3 &outHitPos)
{
    int bestIdx = -1;
    float bestDist = maxDist + 0.05f;
    Vector3 bestPoint{};

    for (size_t i = 0; i < world.secretWalls.size(); ++i)
    {
        const SecretWall &sw = world.secretWalls[i];
        if (sw.isBroken)
            continue;
        RayCollision hit = GetRayCollisionBox(ray, {sw.box.min, sw.box.max});
        if (hit.hit && hit.distance >= 0.0f && hit.distance <= bestDist)
        {
            bestDist = hit.distance;
            bestPoint = hit.point;
            bestIdx = static_cast<int>(i);
        }
    }

    if (bestIdx < 0)
        return 0;

    outHitPos = bestPoint;
    SecretWall &sw = world.secretWalls[static_cast<size_t>(bestIdx)];
    sw.hp -= damage;
    if (sw.hp <= 0)
    {
        BreakSecretWall(world, sw);
        return 2;
    }
    return 1;
}

bool DamageSecretWallRadius(World &world, Vector3 center, float radius, int damage, Vector3 &outBrokenPos)
{
    bool anyBroken = false;
    float rSq = (radius + 1.1f) * (radius + 1.1f);
    for (auto &sw : world.secretWalls)
    {
        if (sw.isBroken)
            continue;
        float dx = sw.position.x - center.x;
        float dz = sw.position.z - center.z;
        if (dx * dx + dz * dz <= rSq)
        {
            sw.hp -= damage;
            if (sw.hp <= 0)
            {
                BreakSecretWall(world, sw);
                outBrokenPos = sw.position;
                anyBroken = true;
            }
        }
    }
    return anyBroken;
}

void UpdateWorldAnimations(World &world, float dt)
{
    for (auto &door : world.doors)
    {
        float target = door.isOpen ? 1.0f : 0.0f;
        if (door.openAnim < target)
            door.openAnim = fminf(target, door.openAnim + dt / 0.65f);
        else if (door.openAnim > target)
            door.openAnim = fmaxf(target, door.openAnim - dt / 0.65f);
    }
    for (auto &chest : world.chests)
    {
        float target = chest.isOpen ? 1.0f : 0.0f;
        if (chest.openAnim < target)
            chest.openAnim = fminf(target, chest.openAnim + dt / 0.45f);
        else if (chest.openAnim > target)
            chest.openAnim = fmaxf(target, chest.openAnim - dt / 0.45f);
    }
    for (auto &sw : world.floorSwitches)
    {
        float target = sw.isPressed ? 1.0f : 0.0f;
        if (sw.pressAnim < target)
            sw.pressAnim = fminf(target, sw.pressAnim + dt * 4.5f);
        else if (sw.pressAnim > target)
            sw.pressAnim = fmaxf(target, sw.pressAnim - dt * 4.5f);
    }
}

PuzzleUpdateResult UpdateWorldPuzzles(World &world, Player &player, float dt)
{
    PuzzleUpdateResult res{};
    constexpr float BOX_HALF = 0.40f;

    // 1. Pushable Crates: walking horizontally against a puzzle crate slides it (standing ON TOP lets you jump!)
    for (auto &pb : world.pushBoxes)
    {
        if (fabsf(player.position.y - pb.position.y) > 0.55f)
            continue;
        float dx = pb.position.x - player.position.x;
        float dz = pb.position.z - player.position.z;
        float distSq = dx * dx + dz * dz;
        if (distSq > 0.0001f && distSq < 0.88f * 0.88f)
        {
            Vector3 pushDir{};
            if (fabsf(dx) >= fabsf(dz))
                pushDir = {(dx >= 0.0f) ? 1.0f : -1.0f, 0.0f, 0.0f};
            else
                pushDir = {0.0f, 0.0f, (dz >= 0.0f) ? 1.0f : -1.0f};

            Vector3 nextPos = {pb.position.x + pushDir.x * 2.4f * dt,
                               pb.position.y,
                               pb.position.z + pushDir.z * 2.4f * dt};
            AABB boxAabb = {
                {nextPos.x - BOX_HALF, nextPos.y + 0.05f, nextPos.z - BOX_HALF},
                {nextPos.x + BOX_HALF, nextPos.y + 0.80f, nextPos.z + BOX_HALF}};
            bool blocked = CheckWorldCollision(boxAabb, world.obstacles);
            if (!blocked)
            {
                pb.position.x = nextPos.x;
                pb.position.z = nextPos.z;
                pb.position.y = GetWorldGroundHeight(world, pb.position.x, pb.position.z);
                res.boxPushed = true;
            }
        }
    }

    // 2. Floor Switches: depressed visually by Player, permanently latched by a PushableBox -> spawns Secret Chest!
    for (auto &sw : world.floorSwitches)
    {
        bool boxOnSwitch = false;
        for (const auto &pb : world.pushBoxes)
        {
            float dx = pb.position.x - sw.position.x;
            float dz = pb.position.z - sw.position.z;
            if (dx * dx + dz * dz <= 0.90f * 0.90f)
            {
                boxOnSwitch = true;
                break;
            }
        }
        float pdx = player.position.x - sw.position.x;
        float pdz = player.position.z - sw.position.z;
        bool playerOnSwitch = (pdx * pdx + pdz * pdz <= 0.78f * 0.78f);

        sw.isPressed = sw.rewardSpawned || boxOnSwitch || playerOnSwitch;
        if (boxOnSwitch && !sw.rewardSpawned)
        {
            sw.rewardSpawned = true;
            sw.isPressed = true;
            world.chests.push_back({sw.rewardPos, false, true, 0.0f});
            res.switchActivated = true;
            res.rewardPos = sw.rewardPos;
        }
    }

    return res;
}

bool TriggerFireballTargetRadius(World &world, Vector3 center, float radius, Vector3 &outLitPos)
{
    bool anyLit = false;
    float rSq = (radius + 1.25f) * (radius + 1.25f);
    for (auto &ft : world.fireballTargets)
    {
        if (ft.isLit)
            continue;
        float dx = ft.position.x - center.x;
        float dz = ft.position.z - center.z;
        if (dx * dx + dz * dz <= rSq)
        {
            ft.isLit = true;
            world.chests.push_back({ft.rewardPos, false, true, 0.0f});
            outLitPos = {ft.position.x, ft.position.y + 1.90f, ft.position.z};
            anyLit = true;
        }
    }
    return anyLit;
}

void DrawWorldLit(const World &world, const AtmosphereLighting &lighting, float timeSec,
                  bool useShader, const LightingSystem *lightingSys, const WorldAssets *assets, Vector3 camPos)
{
    const bool useTexturedModels = (useShader && lightingSys != nullptr && lightingSys->ready &&
                                    assets != nullptr && assets->ready);
    const int styleIdx = std::max(0, std::min(3, world.theme.styleId));

    auto withinDist = [&](float x, float z, float maxR) -> bool
    {
        if (!world.isOpenWorld && !world.isModularDungeon)
            return true;
        float dx = x - camPos.x;
        float dz = z - camPos.z;
        return (dx * dx + dz * dz) <= (maxR * maxR);
    };

    if (useTexturedModels)
    {
        // --- PASS 1: World-space textured architecture OR Marooned 3D Modular Dungeon Kit ---
        Model cube = assets->cubeModel;
        Model plane = assets->planeModel;

        if (world.isModularDungeon)
        {
            // Marooned Real 3D Modular Dungeon Kit! (Sculpted floors, beveled walls, gothic stone arches, glowing lava!)
            SetLightingSurfaceDetail(*lightingSys, 0.0f);

            // 1A. Sculpted 3D Stone & Wood Floor Tiles + Glowing Lava Pits (distance-culled at 36m -> 100 FPS!)
            for (const auto &fl : world.modFloors)
            {
                if (!withinDist(fl.position.x, fl.position.z, 36.0f))
                    continue;
                if (fl.isLava && assets->lavaTileModel.loaded)
                {
                    float pulse = 0.85f + 0.15f * sinf(timeSec * 3.2f + fl.position.x * 0.7f + fl.position.z * 0.5f);
                    Color lCol = {ClampByte(static_cast<int>(255 * pulse)),
                                  ClampByte(static_cast<int>(145 * pulse)), 70, 255};
                    DrawModularModel(assets->lavaTileModel, {fl.position.x, -0.04f, fl.position.z}, 0.0f, lCol);
                }
                else if (fl.isWood && assets->floorWoodModel.loaded)
                {
                    DrawModularModel(assets->floorWoodModel, fl.position, 0.0f, WHITE);
                }
                else if (assets->floorGrayModel.loaded)
                {
                    DrawModularModel(assets->floorGrayModel, fl.position, 0.0f, WHITE);
                }
            }

            // 1B. TRUE FULL-BLOCK Solid Masonry & Ship-Timber Walls (exact 2.0m x 4.5m x 2.0m cubes!)
            SetLightingSurfaceDetail(*lightingSys, 2.0f);
            Texture2D stoneTex = (styleIdx >= 2 && assets->dungeonStoneWarmTex.id != 0)
                                     ? assets->dungeonStoneWarmTex
                                     : ((assets->dungeonStoneGrayTex.id != 0)
                                            ? assets->dungeonStoneGrayTex
                                            : assets->wallTextures[static_cast<size_t>(styleIdx)]);
            Texture2D woodTex = (assets->dungeonWoodTex.id != 0) ? assets->dungeonWoodTex : assets->barkTexture;
            Color stoneTint = (styleIdx == 1)
                                  ? Color{178, 198, 194, 255}
                                  : ((styleIdx == 2)
                                         ? Color{186, 174, 178, 255}
                                         : ((styleIdx == 3) ? Color{198, 166, 158, 255} : Color{188, 192, 204, 255}));
            Color woodTint = Color{184, 152, 122, 255};

            // Pass 1B-i: Full-block Stone Walls
            cube.materials[0].maps[MATERIAL_MAP_DIFFUSE].texture = stoneTex;
            for (const auto &mw : world.modWalls)
            {
                if (mw.isWood || !withinDist(mw.position.x, mw.position.z, 40.0f))
                    continue;
                DrawModelEx(cube, {mw.position.x, WALL_HEIGHT * 0.5f, mw.position.z},
                            {0.0f, 1.0f, 0.0f}, 0.0f, {BLOCK_SIZE, WALL_HEIGHT, BLOCK_SIZE}, stoneTint);
            }
            // Pass 1B-ii: Full-block Timber Walls
            cube.materials[0].maps[MATERIAL_MAP_DIFFUSE].texture = woodTex;
            for (const auto &mw : world.modWalls)
            {
                if (!mw.isWood || !withinDist(mw.position.x, mw.position.z, 40.0f))
                    continue;
                DrawModelEx(cube, {mw.position.x, WALL_HEIGHT * 0.5f, mw.position.z},
                            {0.0f, 1.0f, 0.0f}, 0.0f, {BLOCK_SIZE, WALL_HEIGHT, BLOCK_SIZE}, woodTint);
            }

            // 1C. Full-Depth Solid Overhead Lintels above Doorways & Portals (flush 2.0m x 0.96m x 2.0m block!)
            constexpr float LINTEL_H = 0.96f;
            for (const auto &md : world.modDoorways)
            {
                if (!withinDist(md.position.x, md.position.z, 40.0f))
                    continue;
                cube.materials[0].maps[MATERIAL_MAP_DIFFUSE].texture = md.isWood ? woodTex : stoneTex;
                DrawModelEx(cube, {md.position.x, WALL_HEIGHT - LINTEL_H * 0.5f, md.position.z},
                            {0.0f, 1.0f, 0.0f}, 0.0f, {BLOCK_SIZE, LINTEL_H, BLOCK_SIZE},
                            md.isWood ? woodTint : stoneTint);
            }

            // 1D. Real Marooned Stone Tile Ceiling (ceilingTilesTexture.png — +0.006m avoids any wall-top Z-fighting!)
            SetLightingSurfaceDetail(*lightingSys, 2.0f);
            plane.materials[0].maps[MATERIAL_MAP_DIFFUSE].texture =
                (assets->ceilingTileTex.id != 0) ? assets->ceilingTileTex : assets->ceilingTextures[0];
            DrawModelEx(plane, {0.0f, WALL_HEIGHT + 0.006f, 0.0f}, {1.0f, 0.0f, 0.0f}, 180.0f,
                        {140.0f, 1.0f, 140.0f}, Color{135, 138, 150, 255});
        }
        else if (world.isOpenWorld && !assets->openTerrainChunks.empty())
        {
            SetLightingSurfaceDetail(*lightingSys, 3.0f);
            Texture2D groundTex = assets->floorTextures[1];
            for (size_t ci = 0; ci < assets->openTerrainChunks.size(); ++ci)
            {
                const Vector3 &cc = assets->openChunkCenters[ci];
                if (!withinDist(cc.x, cc.z, 118.0f))
                    continue;
                Model chunk = assets->openTerrainChunks[ci];
                chunk.materials[0].maps[MATERIAL_MAP_DIFFUSE].texture = groundTex;
                // Use WHITE tint so each chunk's per-vertex biome & cobble road colors shine cleanly!
                DrawModelEx(chunk, {0.0f, -0.01f, 0.0f}, {0.0f, 1.0f, 0.0f}, 0.0f, {1.0f, 1.0f, 1.0f}, world.theme.floorColor);
            }
            SetLightingSurfaceDetail(*lightingSys, 2.0f);
        }
        else if (world.theme.isOutdoor)
        {
            SetLightingSurfaceDetail(*lightingSys, 3.0f);
            Model terrain = (styleIdx == 3) ? assets->terrainCoastModel : assets->terrainMireModel;
            terrain.materials[0].maps[MATERIAL_MAP_DIFFUSE].texture = assets->floorTextures[static_cast<size_t>(styleIdx)];
            DrawModelEx(terrain, {0.0f, -0.01f, 0.0f}, {0.0f, 1.0f, 0.0f}, 0.0f, {1.0f, 1.0f, 1.0f}, world.theme.floorColor);
            SetLightingSurfaceDetail(*lightingSys, 2.0f);
        }
        else
        {
            SetLightingSurfaceDetail(*lightingSys, 2.0f);
            plane.materials[0].maps[MATERIAL_MAP_DIFFUSE].texture = assets->floorTextures[static_cast<size_t>(styleIdx)];
            DrawModelEx(plane, {0.0f, -0.01f, 0.0f}, {0.0f, 1.0f, 0.0f}, 0.0f, {200.0f, 1.0f, 200.0f}, world.theme.floorColor);
        }

        // Enclosed dungeon ceilings for legacy indoor realms
        if (!world.isModularDungeon && !world.theme.isOutdoor)
        {
            plane.materials[0].maps[MATERIAL_MAP_DIFFUSE].texture =
                (styleIdx == 2) ? assets->ceilingTextures[1] : assets->ceilingTextures[0];
            Color ceilTint = {
                ClampByte(static_cast<int>(world.theme.wallColor.r) * 75 / 100),
                ClampByte(static_cast<int>(world.theme.wallColor.g) * 75 / 100),
                ClampByte(static_cast<int>(world.theme.wallColor.b) * 78 / 100),
                255};
            DrawModelEx(plane, {0.0f, WALL_HEIGHT, 0.0f}, {1.0f, 0.0f, 0.0f}, 180.0f,
                        {120.0f, 1.0f, 120.0f}, ceilTint);
        }

        // Walls, ruins, pillars, quarry rock, timber gates & forest trunks (skip raw cubes for Modular 3D Dungeons!)
        if (world.isModularDungeon)
        {
            // Already rendered with sculpted wallSegment.glb / woodWall.glb / doorWayGray.glb in Pass 1!
        }
        else if (world.isOpenWorld)
        {
            // 1A. Ruin walls, pillars, quarry rock & timber posts grouped by material texture
            for (size_t wi = 0; wi < world.wallObstacles.size(); ++wi)
            {
                uint8_t mat = (wi < world.wallIsPillar.size()) ? world.wallIsPillar[wi] : 0;
                if (mat == 2)
                    continue; // forest tree trunk or lighthouse collider drawn separately
                const AABB &wall = world.wallObstacles[wi];
                Vector3 center = {(wall.min.x + wall.max.x) * 0.5f,
                                  (wall.min.y + wall.max.y) * 0.5f,
                                  (wall.min.z + wall.max.z) * 0.5f};
                if (!withinDist(center.x, center.z, 92.0f))
                    continue;
                Vector3 size = {wall.max.x - wall.min.x, wall.max.y - wall.min.y, wall.max.z - wall.min.z};

                Color tint = world.theme.wallColor;
                if (mat == 3) // Quarry Mine rock (uses wall_mine.png!)
                {
                    cube.materials[0].maps[MATERIAL_MAP_DIFFUSE].texture = assets->wallTextures[2];
                    tint = Color{150, 134, 120, 255};
                }
                else if (mat == 4) // Timber palisade & gate posts
                {
                    cube.materials[0].maps[MATERIAL_MAP_DIFFUSE].texture = assets->barkTexture;
                    tint = Color{118, 86, 56, 255};
                }
                else if (mat == 5) // Coastal Lighthouse masonry
                {
                    cube.materials[0].maps[MATERIAL_MAP_DIFFUSE].texture = assets->wallTextures[3];
                    tint = Color{144, 152, 166, 255};
                }
                else // Crypt stone & carved columns (wall_crypt.png!)
                {
                    cube.materials[0].maps[MATERIAL_MAP_DIFFUSE].texture = assets->wallTextures[0];
                    tint = (mat == 1) ? Color{158, 162, 174, 255} : Color{136, 140, 152, 255};
                }
                DrawModelEx(cube, center, {0.0f, 1.0f, 0.0f}, 0.0f, size, tint);
            }

            // 1B. Architectural Visuals: Flagstone Plazas, Cathedral Floors, Arch Lintels & Mine Timber Beams!
            for (const auto &av : world.archVisuals)
            {
                if (!withinDist(av.pos.x, av.pos.z, 92.0f))
                    continue;
                switch (av.matType)
                {
                case 1:
                    cube.materials[0].maps[MATERIAL_MAP_DIFFUSE].texture = assets->floorTextures[0];
                    break;
                case 2:
                    cube.materials[0].maps[MATERIAL_MAP_DIFFUSE].texture = assets->wallTextures[2];
                    break;
                case 3:
                    cube.materials[0].maps[MATERIAL_MAP_DIFFUSE].texture = assets->floorTextures[2];
                    break;
                case 4:
                    cube.materials[0].maps[MATERIAL_MAP_DIFFUSE].texture = assets->barkTexture;
                    break;
                case 5:
                    cube.materials[0].maps[MATERIAL_MAP_DIFFUSE].texture = assets->wallTextures[3];
                    break;
                case 6:
                    cube.materials[0].maps[MATERIAL_MAP_DIFFUSE].texture = assets->floorTextures[3];
                    break;
                default:
                    cube.materials[0].maps[MATERIAL_MAP_DIFFUSE].texture = assets->wallTextures[0];
                    break;
                }
                DrawModelEx(cube, av.pos, {0.0f, 1.0f, 0.0f}, 0.0f, av.size, av.tint);
            }

            // 1C. Open-world pine tree trunks (batched barkTexture, distance-culled at 78m!)
            cube.materials[0].maps[MATERIAL_MAP_DIFFUSE].texture = assets->barkTexture;
            for (const auto &tp : world.forestTrees)
            {
                if (!withinDist(tp.x, tp.z, 78.0f))
                    continue;
                unsigned int h = PixelHash(static_cast<int>(roundf(tp.x)), static_cast<int>(roundf(tp.z)), 401);
                float trunkW = 0.68f + static_cast<float>((h >> 8) % 5) * 0.07f;
                float trunkH = 4.4f + static_cast<float>((h >> 12) % 6) * 0.48f;
                DrawModelEx(cube, {tp.x, tp.y + trunkH * 0.5f - 0.5f, tp.z},
                            {0.0f, 1.0f, 0.0f}, static_cast<float>((h % 6) * 15),
                            {trunkW, trunkH + 1.0f, trunkW}, Color{98, 72, 50, 255});
            }
            cube.materials[0].maps[MATERIAL_MAP_DIFFUSE].texture = assets->wallTextures[0];
        }
        else
        {
            Texture2D wallTex = assets->wallTextures[static_cast<size_t>(styleIdx)];
            cube.materials[0].maps[MATERIAL_MAP_DIFFUSE].texture =
                (styleIdx == 1 && !assets->treeModel.loaded) ? assets->barkTexture : wallTex;
            if (styleIdx == 1 && assets->treeModel.loaded)
                SetLightingSurfaceDetail(*lightingSys, 0.0f);

            for (size_t wi = 0; wi < world.wallObstacles.size(); ++wi)
            {
                const AABB &wall = world.wallObstacles[wi];
                bool isPillar = (wi < world.wallIsPillar.size() && world.wallIsPillar[wi] != 0);
                Vector3 size = {wall.max.x - wall.min.x, wall.max.y - wall.min.y, wall.max.z - wall.min.z};
                Vector3 center = {(wall.min.x + wall.max.x) * 0.5f,
                                  (wall.min.y + wall.max.y) * 0.5f,
                                  (wall.min.z + wall.max.z) * 0.5f};

                if (styleIdx == 1)
                {
                    unsigned int h = PixelHash(static_cast<int>(roundf(center.x)), static_cast<int>(roundf(center.z)), 401);
                    float ox = (static_cast<float>(h % 7) - 3.0f) * 0.08f;
                    float oz = (static_cast<float>((h >> 4) % 7) - 3.0f) * 0.08f;
                    float gy = GetTerrainHeightForStyle(1, center.x + ox, center.z + oz);
                    float trunkW = isPillar ? 0.88f : (0.76f + static_cast<float>((h >> 8) % 5) * 0.07f);
                    float trunkH = isPillar ? 5.2f : (4.3f + static_cast<float>((h >> 12) % 6) * 0.38f);
                    if (assets->treeModel.loaded)
                    {
                        DrawNormalizedModel(assets->treeModel, {center.x + ox, gy - 0.1f, center.z + oz},
                                            static_cast<float>((h % 12) * 30), 1.0f, WHITE);
                    }
                    else
                    {
                        DrawModelEx(cube, {center.x + ox, gy + trunkH * 0.5f - 0.6f, center.z + oz},
                                    {0.0f, 1.0f, 0.0f}, static_cast<float>((h % 6) * 15),
                                    {trunkW, trunkH + 1.2f, trunkW}, Color{98, 72, 50, 255});
                    }
                }
                else if (styleIdx == 3)
                {
                    unsigned int h = PixelHash(static_cast<int>(roundf(center.x)), static_cast<int>(roundf(center.z)), 709);
                    float gy = GetTerrainHeightForStyle(3, center.x, center.z);
                    float wallH = isPillar ? 3.2f : (1.50f + static_cast<float>(h % 5) * 0.16f);
                    Vector3 drawSize = {size.x, wallH + 1.8f, size.z};
                    Vector3 drawCenter = {center.x, gy + wallH * 0.5f - 0.9f, center.z};
                    DrawModelEx(cube, drawCenter, {0.0f, 1.0f, 0.0f}, 0.0f, drawSize, world.theme.wallColor);
                }
                else
                {
                    DrawModelEx(cube, center, {0.0f, 1.0f, 0.0f}, 0.0f, size, world.theme.wallColor);
                }
            }
            if (styleIdx == 1)
            {
                cube.materials[0].maps[MATERIAL_MAP_DIFFUSE].texture = wallTex;
                SetLightingSurfaceDetail(*lightingSys, 2.0f);
            }
        }

        // Stone lintel caps above Doors ONLY for legacy non-modular indoor realms
        if (!world.isModularDungeon && !world.theme.isOutdoor)
        {
            for (const auto &door : world.doors)
            {
                Vector3 lintelPos = {door.position.x, door.position.y + 3.85f, door.position.z};
                DrawModelEx(cube, lintelPos, {0.0f, 1.0f, 0.0f}, 0.0f, {BLOCK_SIZE, 1.30f, BLOCK_SIZE}, world.theme.wallColor);
            }
        }

        // 3D Multi-Level Upper Platforms (textured stone/wood decks!)
        SetLightingSurfaceDetail(*lightingSys, 2.0f);
        for (const auto &plat : world.platforms)
        {
            cube.materials[0].maps[MATERIAL_MAP_DIFFUSE].texture =
                plat.isWood ? assets->barkTexture : assets->floorTextures[static_cast<size_t>(styleIdx)];
            Vector3 pSize = {plat.box.max.x - plat.box.min.x, plat.box.max.y - plat.box.min.y, plat.box.max.z - plat.box.min.z};
            Vector3 pCenter = {(plat.box.min.x + plat.box.max.x) * 0.5f,
                               (plat.box.min.y + plat.box.max.y) * 0.5f,
                               (plat.box.min.z + plat.box.max.z) * 0.5f};
            Color deckCol = plat.isWood ? Color{122, 86, 56, 255} : Color{134, 138, 152, 255};
            DrawModelEx(cube, pCenter, {0.0f, 1.0f, 0.0f}, 0.0f, pSize, deckCol);
        }

        // Swinging 3D Dungeon Doors! (Normal doors & Locked Iron Gates swing smoothly 0° -> 92° on their side hinge!)
        SetLightingSurfaceDetail(*lightingSys, 0.0f);
        cube.materials[0].maps[MATERIAL_MAP_DIFFUSE].texture = assets->doorTexture;
        for (const auto &door : world.doors)
        {
            if (!withinDist(door.position.x, door.position.z, 38.0f))
                continue;
            // Smooth cubic ease-out swing around side hinge (stays visibly swung open against archway jamb!)
            float u = Clamp(door.openAnim, 0.0f, 1.0f);
            float swingT = 1.0f - (1.0f - u) * (1.0f - u) * (1.0f - u);
            float baseYawRad = door.yawDeg * DEG2RAD;
            float swingRad = swingT * (92.0f * DEG2RAD);
            float finalYawDeg = door.yawDeg + swingT * 92.0f;

            // Compute hinge pivot at one side of the 1.96m door leaf so it swings cleanly off the jamb!
            float halfW = 0.96f;
            Vector3 hingeOffset = {-cosf(baseYawRad) * halfW, 0.0f, sinf(baseYawRad) * halfW};
            Vector3 hingePos = Vector3Add(door.position, hingeOffset);
            float curRad = baseYawRad + swingRad;
            Vector3 swungCenter = {
                hingePos.x + cosf(curRad) * halfW,
                door.position.y,
                hingePos.z - sinf(curRad) * halfW};

            Color doorTint = door.isLocked ? Color{210, 185, 145, 255} : WHITE;
            if (assets->doorModel.loaded)
            {
                DrawNormalizedModel(assets->doorModel, swungCenter, finalYawDeg, 1.0f, doorTint);
            }
            else
            {
                DrawModelEx(cube, {swungCenter.x, swungCenter.y + 1.75f, swungCenter.z},
                            {0.0f, 1.0f, 0.0f}, finalYawDeg, {1.94f, 3.50f, 0.24f}, doorTint);
            }
        }

        // --- PASS 2: Procedural trims, forest canopies & undergrowth, outdoor gate frames, landmark & puzzle elements ---
        SetLightingModelIdentity(*lightingSys);
        SetLightingSurfaceDetail(*lightingSys, 1.0f);
        BeginShaderMode(lightingSys->shader);

        // Natural outdoor Gateposts (timber palisade frame in Mire Woods, coastal stone pillars at Lighthouse)
        if (world.theme.isOutdoor)
        {
            Color postCol = (styleIdx == 1) ? Color{82, 56, 36, 255} : Color{92, 96, 108, 255};
            for (const auto &door : world.doors)
            {
                bool rot90 = (fabsf(sinf(door.yawDeg * DEG2RAD)) > 0.5f);
                Vector3 side = rot90 ? Vector3{0.0f, 0.0f, 0.96f} : Vector3{0.96f, 0.0f, 0.0f};
                Vector3 p = door.position;
                DrawCube({p.x - side.x, p.y + 1.38f, p.z - side.z}, 0.34f, 2.76f, 0.34f, postCol);
                DrawCube({p.x + side.x, p.y + 1.38f, p.z + side.z}, 0.34f, 2.76f, 0.34f, postCol);
                if (styleIdx == 1)
                    DrawCube({p.x, p.y + 2.72f, p.z}, rot90 ? 0.32f : 2.36f, 0.24f, rot90 ? 2.36f : 0.32f, postCol);
            }
        }

        if (world.isOpenWorld)
        {
            // Carved stone plinths & capitals on all Open-World columns (wallMat == 1)
            for (size_t wi = 0; wi < world.wallObstacles.size(); ++wi)
            {
                if (wi >= world.wallIsPillar.size() || world.wallIsPillar[wi] != 1)
                    continue;
                const AABB &wall = world.wallObstacles[wi];
                float cx = (wall.min.x + wall.max.x) * 0.5f;
                float cz = (wall.min.z + wall.max.z) * 0.5f;
                if (!withinDist(cx, cz, 76.0f))
                    continue;
                float gy = GetOpenWorldHeight(cx, cz);
                float sx = (wall.max.x - wall.min.x) + 0.34f;
                float sz = (wall.max.z - wall.min.z) + 0.34f;
                Color trim = {104, 108, 120, 255};
                DrawCube({cx, gy + 0.22f, cz}, sx, 0.44f, sz, trim);
                DrawCube({cx, wall.max.y - 0.18f, cz}, sx + 0.12f, 0.36f, sz + 0.12f, trim);
            }

            // Open-World Batched GPU Wind-Sway pine canopies (SINGLE batch, distance-culled at 78m -> 100 FPS!)
            const Color pineDark = {24, 48, 30, 255};
            const Color pineMid = {34, 64, 38, 255};
            rlDrawRenderBatchActive();
            SetLightingSurfaceDetail(*lightingSys, 4.0f);
            for (const auto &tp : world.forestTrees)
            {
                if (!withinDist(tp.x, tp.z, 78.0f))
                    continue;
                unsigned int h = PixelHash(static_cast<int>(roundf(tp.x)), static_cast<int>(roundf(tp.z)), 401);
                float trunkH = 4.4f + static_cast<float>((h >> 12) % 6) * 0.48f;
                float canopyR = 1.65f + static_cast<float>((h >> 6) % 4) * 0.18f;
                DrawCylinder({tp.x, tp.y + trunkH * 0.54f, tp.z}, canopyR * 0.24f, canopyR, 1.95f, 6, pineDark);
                DrawCylinder({tp.x, tp.y + trunkH * 0.54f + 1.55f, tp.z}, 0.02f, canopyR * 0.68f, 1.85f, 6, pineMid);
            }
            rlDrawRenderBatchActive();
            SetLightingSurfaceDetail(*lightingSys, 1.0f);

            // Sculpted 28-meter Oakhaven Lighthouse Tower at (0, -73) — visible from EVERYWHERE on the island!
            float lhY = GetOpenWorldHeight(0.0f, -73.0f);
            const Color lhStone = {112, 118, 132, 255};
            const Color lhBand = {74, 78, 92, 255};
            const Color lhIron = {38, 42, 52, 255};
            // Stepped octagonal foundation plinth
            DrawCylinder({0.0f, lhY - 1.2f, -73.0f}, 5.6f, 6.2f, 2.4f, 8, lhBand);
            // Tapered stone tower shaft with architectural dark stone bands
            DrawCylinder({0.0f, lhY + 1.2f, -73.0f}, 3.6f, 4.9f, 19.5f, 10, lhStone);
            DrawCylinder({0.0f, lhY + 7.2f, -73.0f}, 4.55f, 4.65f, 0.75f, 10, lhBand);
            DrawCylinder({0.0f, lhY + 14.0f, -73.0f}, 4.10f, 4.20f, 0.75f, 10, lhBand);
            // Recessed arched stone doorway facing South toward the Boss Arena!
            DrawCube({0.0f, lhY + 2.4f, -68.2f}, 2.4f, 3.4f, 1.2f, lhBand);
            DrawCube({0.0f, lhY + 2.1f, -67.65f}, 1.5f, 2.6f, 0.25f, Color{24, 22, 28, 255});
            // Corbelled stone observation gallery + dark iron lantern cage + pointed slate roof
            DrawCylinder({0.0f, lhY + 20.6f, -73.0f}, 4.6f, 3.9f, 1.4f, 10, lhBand);
            DrawCylinder({0.0f, lhY + 22.0f, -73.0f}, 2.9f, 2.9f, 3.2f, 8, lhIron);
            for (int p = 0; p < 8; ++p)
            {
                float pa = static_cast<float>(p) * (PI * 2.0f / 8.0f);
                DrawCube({cosf(pa) * 4.3f, lhY + 22.5f, -73.0f + sinf(pa) * 4.3f}, 0.22f, 1.15f, 0.22f, lhIron);
            }
            DrawCylinder({0.0f, lhY + 25.2f, -73.0f}, 0.15f, 3.8f, 3.4f, 8, Color{48, 52, 66, 255});
        }
        else if (!world.isModularDungeon && styleIdx == 1 && !assets->treeModel.loaded)
        {
            // Batched Pass 2A: Low-poly forest undergrowth & mossy boulders (ZERO high-poly DrawSphere!)
            const Color bushCol = {38, 66, 36, 255};
            const Color pineDark = {24, 48, 30, 255};
            const Color pineMid = {34, 64, 38, 255};
            const Color mossRock = {74, 82, 76, 255};

            for (size_t wi = 0; wi < world.wallObstacles.size(); ++wi)
            {
                bool isPillar = (wi < world.wallIsPillar.size() && world.wallIsPillar[wi] != 0);
                if (isPillar)
                    continue;
                const AABB &wall = world.wallObstacles[wi];
                float cx = (wall.min.x + wall.max.x) * 0.5f;
                float cz = (wall.min.z + wall.max.z) * 0.5f;
                unsigned int h = PixelHash(static_cast<int>(roundf(cx)), static_cast<int>(roundf(cz)), 401);
                float ox = (static_cast<float>(h % 7) - 3.0f) * 0.08f;
                float oz = (static_cast<float>((h >> 4) % 7) - 3.0f) * 0.08f;
                float gy = GetTerrainHeightForStyle(1, cx + ox, cz + oz);
                if ((h & 3) == 0)
                {
                    DrawCube({cx - ox, gy + 0.52f, cz - oz}, 1.52f, 1.04f, 1.44f, mossRock);
                }
                else
                {
                    // Crisp low-poly 5-sided bush mound (10 tris instead of 512-tri DrawSphere!)
                    DrawCylinder({cx - ox * 1.1f, gy, cz + oz * 0.8f}, 0.45f, 1.15f, 1.12f, 5, bushCol);
                }
            }

            // Batched Pass 2B: SINGLE GPU Wind-Sway batch for ALL pine canopies (1 flush instead of 500!)
            rlDrawRenderBatchActive();
            SetLightingSurfaceDetail(*lightingSys, 4.0f);
            for (size_t wi = 0; wi < world.wallObstacles.size(); ++wi)
            {
                bool isPillar = (wi < world.wallIsPillar.size() && world.wallIsPillar[wi] != 0);
                const AABB &wall = world.wallObstacles[wi];
                float cx = (wall.min.x + wall.max.x) * 0.5f;
                float cz = (wall.min.z + wall.max.z) * 0.5f;
                unsigned int h = PixelHash(static_cast<int>(roundf(cx)), static_cast<int>(roundf(cz)), 401);
                float ox = (static_cast<float>(h % 7) - 3.0f) * 0.08f;
                float oz = (static_cast<float>((h >> 4) % 7) - 3.0f) * 0.08f;
                float gy = GetTerrainHeightForStyle(1, cx + ox, cz + oz);
                float trunkH = isPillar ? 5.2f : (4.3f + static_cast<float>((h >> 12) % 6) * 0.38f);
                float canopyR = isPillar ? 1.75f : (1.55f + static_cast<float>((h >> 6) % 4) * 0.14f);

                DrawCylinder({cx + ox, gy + trunkH * 0.56f, cz + oz}, canopyR * 0.24f, canopyR, 1.75f, 6, pineDark);
                DrawCylinder({cx + ox, gy + trunkH * 0.56f + 1.45f, cz + oz}, 0.02f, canopyR * 0.68f, 1.65f, 6, pineMid);
            }
            rlDrawRenderBatchActive();
            SetLightingSurfaceDetail(*lightingSys, 1.0f);
        }

        for (size_t wi = 0; wi < world.wallObstacles.size(); ++wi)
        {
            if (world.isModularDungeon || world.isOpenWorld || styleIdx == 1)
                break;
            bool isPillar = (wi < world.wallIsPillar.size() && world.wallIsPillar[wi] != 0);
            const AABB &wall = world.wallObstacles[wi];
            Vector3 size = {wall.max.x - wall.min.x, wall.max.y - wall.min.y, wall.max.z - wall.min.z};
            Vector3 center = {(wall.min.x + wall.max.x) * 0.5f,
                              (wall.min.y + wall.max.y) * 0.5f,
                              (wall.min.z + wall.max.z) * 0.5f};

            if (!isPillar)
            {
                // Coastal Lighthouse broken stone merlons along top of low sea walls
                if (!world.isModularDungeon && !world.isOpenWorld && styleIdx == 3)
                {
                    unsigned int h = PixelHash(static_cast<int>(roundf(center.x)), static_cast<int>(roundf(center.z)), 709);
                    if ((h & 1) == 0)
                    {
                        float gy = GetTerrainHeightForStyle(3, center.x, center.z);
                        float wallH = 1.50f + static_cast<float>(h % 5) * 0.16f;
                        DrawCube({center.x, gy + wallH + 0.24f, center.z}, 1.15f, 0.48f, 1.15f, Color{96, 100, 112, 255});
                    }
                }
                continue;
            }

            if (styleIdx == 0)
            {
                Color trim = {68, 72, 82, 255};
                DrawCube({center.x, 0.25f, center.z}, size.x + 0.24f, 0.50f, size.z + 0.24f, trim);
                DrawCube({center.x, size.y - 0.25f, center.z}, size.x + 0.24f, 0.50f, size.z + 0.24f, trim);
            }
            else if (styleIdx == 2)
            {
                Color timber = {78, 52, 32, 255};
                DrawCube({center.x, 2.25f, center.z}, size.x + 0.16f, 0.26f, size.z + 0.16f, timber);
                DrawCube({center.x, size.y - 0.18f, center.z}, size.x + 0.36f, 0.32f, size.z + 0.36f, timber);
            }
            else if (styleIdx == 3)
            {
                float gy = GetTerrainHeightForStyle(3, center.x, center.z);
                Color cap = {92, 96, 108, 255};
                DrawCube({center.x, gy + 0.22f, center.z}, size.x + 0.22f, 0.44f, size.z + 0.22f, cap);
                DrawCube({center.x, gy + 3.25f, center.z}, size.x + 0.26f, 0.38f, size.z + 0.26f, cap);
            }
        }

        if (!world.isModularDungeon && !world.isOpenWorld && styleIdx == 3)
        {
            Vector3 spire = {0.0f, 0.0f, -34.0f};
            DrawCube({spire.x, 8.0f, spire.z}, 5.6f, 16.0f, 5.6f, Color{92, 96, 108, 255});
            DrawCube({spire.x, 16.8f, spire.z}, 6.6f, 1.4f, 6.6f, Color{68, 72, 82, 255});
            DrawCube({spire.x, 18.8f, spire.z}, 4.0f, 2.8f, 4.0f, Color{42, 46, 56, 255});
            DrawCube({spire.x, 20.9f, spire.z}, 4.8f, 1.4f, 4.8f, Color{58, 62, 74, 255});
        }

        // 3D Multi-Level Platform support pillars, edge trims & cascading 9-step staircases!
        for (const auto &plat : world.platforms)
        {
            Color supCol = plat.isWood ? Color{86, 58, 36, 255} : Color{86, 90, 102, 255};
            Color trimCol = plat.isWood ? Color{112, 78, 48, 255} : Color{112, 116, 130, 255};
            float colH = fmaxf(0.2f, plat.box.min.y - plat.groundBaseY);
            float colMidY = plat.groundBaseY + colH * 0.5f;
            float px[2] = {plat.box.min.x + 0.18f, plat.box.max.x - 0.18f};
            float pz[2] = {plat.box.min.z + 0.18f, plat.box.max.z - 0.18f};
            for (float cx : px)
                for (float cz : pz)
                    DrawCube({cx, colMidY, cz}, 0.26f, colH, 0.26f, supCol);

            // Low architectural railing along back & far-side edges (leaves front & stair landing wide open!)
            float railY = plat.box.max.y + 0.36f;
            float wX = plat.box.max.x - plat.box.min.x;
            float wZ = plat.box.max.z - plat.box.min.z;
            DrawCube({plat.box.min.x + 0.08f, railY, (plat.box.min.z + plat.box.max.z) * 0.5f}, 0.14f, 0.72f, wZ, trimCol);
            DrawCube({(plat.box.min.x + plat.box.max.x) * 0.5f, railY, plat.box.max.z - 0.08f}, wX, 0.72f, 0.14f, trimCol);
        }

        for (const auto &st : world.stairRamps)
        {
            Color stepCol = st.isWood ? Color{106, 72, 44, 255} : Color{104, 108, 122, 255};
            Color sideCol = st.isWood ? Color{76, 50, 30, 255} : Color{76, 80, 92, 255};
            int steps = std::max(3, st.stepCount);
            float lenX = st.maxPos.x - st.minPos.x;
            float lenZ = st.maxPos.z - st.minPos.z;
            float totalH = st.maxPos.y - st.minPos.y;
            for (int i = 0; i < steps; ++i)
            {
                float u0 = static_cast<float>(i) / static_cast<float>(steps);
                float u1 = static_cast<float>(i + 1) / static_cast<float>(steps);
                float uMid = (u0 + u1) * 0.5f;
                float stepTop = st.minPos.y + totalH * u1;
                float stepH = fmaxf(0.12f, stepTop - st.minPos.y);
                Vector3 c{};
                Vector3 sz{};
                if (st.climbAxis == 0)
                {
                    c = {Lerp(st.minPos.x, st.maxPos.x, uMid), st.minPos.y + stepH * 0.5f, (st.minPos.z + st.maxPos.z) * 0.5f};
                    sz = {lenX / static_cast<float>(steps) + 0.03f, stepH, lenZ};
                }
                else if (st.climbAxis == 1)
                {
                    c = {Lerp(st.maxPos.x, st.minPos.x, uMid), st.minPos.y + stepH * 0.5f, (st.minPos.z + st.maxPos.z) * 0.5f};
                    sz = {lenX / static_cast<float>(steps) + 0.03f, stepH, lenZ};
                }
                else if (st.climbAxis == 2)
                {
                    c = {(st.minPos.x + st.maxPos.x) * 0.5f, st.minPos.y + stepH * 0.5f, Lerp(st.minPos.z, st.maxPos.z, uMid)};
                    sz = {lenX, stepH, lenZ / static_cast<float>(steps) + 0.03f};
                }
                else
                {
                    c = {(st.minPos.x + st.maxPos.x) * 0.5f, st.minPos.y + stepH * 0.5f, Lerp(st.maxPos.z, st.minPos.z, uMid)};
                    sz = {lenX, stepH, lenZ / static_cast<float>(steps) + 0.03f};
                }
                DrawCube(c, sz.x, sz.y, sz.z, (i % 2 == 0) ? stepCol : sideCol);
            }
        }

        // Only draw procedural models when custom user-supplied .glb is absent (ZERO Z-fighting!)
        const bool hasZoneBrazierGlb = world.theme.isOutdoor ? assets->brazierModel.loaded : assets->candelabraModel.loaded;
        if (!hasZoneBrazierGlb)
        {
            for (const auto &brazier : world.braziers)
                DrawBrazierPedestal(brazier, lighting, true, world.theme.isOutdoor);
        }
        if (!assets->chestModel.loaded)
        {
            for (const auto &chest : world.chests)
            {
                if (chest.isNightOnly && !lighting.isNight)
                    continue;
                if (!withinDist(chest.position.x, chest.position.z, 68.0f))
                    continue;
                DrawChest3D(chest, lighting, true);
            }
        }
        for (const auto &anchor : world.tideAnchors)
        {
            if (withinDist(anchor.position.x, anchor.position.z, 98.0f))
                DrawTideAnchor3D(anchor, lighting, true);
        }
        for (const auto &trap : world.spikeTraps)
            DrawSpikeTrap3D(trap, lighting, true, world.isModularDungeon ? 0 : (world.isOpenWorld ? 2 : styleIdx));
        for (const auto &sw : world.floorSwitches)
            DrawFloorSwitch3D(sw, lighting, true);
        for (const auto &ft : world.fireballTargets)
            DrawFireballTarget3D(ft, lighting, true);
        for (const auto &bp : world.breakables)
        {
            if (!withinDist(bp.position.x, bp.position.z, 62.0f))
                continue;
            if (bp.isBroken)
            {
                if (bp.isBarrel && !assets->brokeBarrelModel.loaded)
                    DrawBreakable3D(bp, lighting, true);
                continue;
            }
            if ((bp.isBarrel && !assets->barrelModel.loaded) || (!bp.isBarrel && !assets->crateModel.loaded))
                DrawBreakable3D(bp, lighting, true);
        }
        if (!assets->crateModel.loaded)
        {
            for (const auto &pb : world.pushBoxes)
                DrawPushableBox3D(pb, lighting, true);
        }
        for (const auto &wp : world.props)
        {
            if (wp.kind == WorldPropKind::BonePile && assets->bonePileModel.loaded)
                continue;
            if (wp.kind != WorldPropKind::SeaStack && !withinDist(wp.position.x, wp.position.z, 48.0f))
                continue;
            DrawWorldProp3D(wp, lighting, true, timeSec);
        }
        if (world.hasKeeperNpc && !assets->keeperModel.loaded)
            DrawKeeperNpcBody(world.keeperPos, lighting, true);
        if (world.hasStaffAltar)
            DrawStaffAltar3D(world.staffAltarPos, lighting, true);

        EndShaderMode();

        // --- PASS 3: Auto-Normalized Real 3D .glb Dark-Fantasy World Props ---
        SetLightingSurfaceDetail(*lightingSys, 0.0f);
        if (hasZoneBrazierGlb)
        {
            const NormalizedModel &bm = world.theme.isOutdoor ? assets->brazierModel : assets->candelabraModel;
            for (const auto &brazier : world.braziers)
            {
                Color tint = brazier.isLit ? WHITE : Color{175, 172, 180, 255};
                DrawNormalizedModel(bm, brazier.position, 0.0f, 1.0f, tint);
            }
        }
        if (assets->chestModel.loaded)
        {
            for (const auto &chest : world.chests)
            {
                if (chest.isNightOnly && !lighting.isNight)
                    continue;
                if (!withinDist(chest.position.x, chest.position.z, 40.0f))
                    continue;
                // Celebratory bounce while opening (0..1) + spectral cyan-gold tint for Night Chests!
                float bounce = 1.0f + sinf(chest.openAnim * PI) * 0.14f;
                Color tint = chest.isOpen
                                 ? Color{135, 128, 122, 255}
                                 : (chest.isNightOnly ? Color{150, 235, 255, 255}
                                                      : (chest.isSecret ? Color{255, 225, 255, 255} : WHITE));
                DrawNormalizedModel(assets->chestModel, chest.position, 0.0f, bounce, tint);
            }
        }
        // Marooned 3D Modular Decor Props (TableSet, CratePile, StonePillar)
        for (const auto &dec : world.modDecors)
        {
            if (!withinDist(dec.position.x, dec.position.z, 38.0f))
                continue;
            if (dec.kind == 0 && assets->tableSetModel.loaded)
                DrawNormalizedModel(assets->tableSetModel, dec.position, dec.yawDeg, 1.0f, WHITE);
            else if (dec.kind == 1 && assets->cratePileModel.loaded)
                DrawNormalizedModel(assets->cratePileModel, dec.position, dec.yawDeg, 1.0f, WHITE);
            else if (dec.kind == 2 && assets->stonePillarModel.loaded)
                DrawNormalizedModel(assets->stonePillarModel, dec.position, dec.yawDeg, 1.0f, WHITE);
        }
        if (assets->keeperModel.loaded && world.hasKeeperNpc)
            DrawNormalizedModel(assets->keeperModel, world.keeperPos, 0.0f, 1.0f, WHITE);

        for (const auto &bp : world.breakables)
        {
            if (!bp.isBroken)
            {
                if (bp.isBarrel && assets->barrelModel.loaded)
                {
                    Color barrelTint = bp.isExplosive ? Color{255, 88, 68, 255} : WHITE;
                    DrawNormalizedModel(assets->barrelModel, bp.position, 0.0f, 1.0f, barrelTint);
                }
                else if (!bp.isBarrel && assets->crateModel.loaded)
                {
                    DrawNormalizedModel(assets->crateModel, bp.position, 0.0f, 1.0f, WHITE);
                }
            }
            else if (bp.isBarrel && assets->brokeBarrelModel.loaded)
            {
                // Persistent splintered barrel debris remains on the dungeon floor!
                DrawNormalizedModel(assets->brokeBarrelModel, bp.position, 22.0f, 1.0f, Color{200, 190, 180, 255});
            }
        }
        if (assets->crateModel.loaded)
        {
            for (const auto &pb : world.pushBoxes)
                DrawNormalizedModel(assets->crateModel, pb.position, pb.yawDeg, 1.04f, Color{235, 205, 150, 255});
        }
        if (assets->bonePileModel.loaded)
        {
            for (const auto &wp : world.props)
            {
                if (wp.kind == WorldPropKind::BonePile)
                    DrawNormalizedModel(assets->bonePileModel, wp.position, wp.yawDeg, wp.scale, WHITE);
            }
        }
        return;
    }

    // Fallback untextured path (with or without shader)
    if (useShader && lightingSys != nullptr && lightingSys->ready)
    {
        SetLightingModelIdentity(*lightingSys);
        SetLightingSurfaceDetail(*lightingSys, 1.0f);
        BeginShaderMode(lightingSys->shader);
    }

    Color floorColor = useShader ? world.theme.floorColor : ApplyAmbientLighting(world.theme.floorColor, lighting, 0.0f);
    DrawPlane({0.0f, -0.01f, 0.0f}, {200.0f, 200.0f}, floorColor);

    for (size_t wi = 0; wi < world.wallObstacles.size(); ++wi)
    {
        const AABB &wall = world.wallObstacles[wi];
        bool isPillar = (wi < world.wallIsPillar.size() && world.wallIsPillar[wi] != 0);
        Vector3 size = {wall.max.x - wall.min.x, wall.max.y - wall.min.y, wall.max.z - wall.min.z};
        Vector3 center = {(wall.min.x + wall.max.x) * 0.5f,
                          (wall.min.y + wall.max.y) * 0.5f,
                          (wall.min.z + wall.max.z) * 0.5f};

        if (useShader)
        {
            if (world.theme.styleId == 1 && isPillar)
            {
                DrawCube({center.x, 2.3f, center.z}, 1.15f, 4.6f, 1.15f, Color{72, 50, 34, 255});
                DrawCube({center.x, 4.7f, center.z}, 2.9f, 1.1f, 2.9f, Color{34, 58, 38, 255});
                DrawCube({center.x, 5.5f, center.z}, 2.0f, 0.9f, 2.0f, Color{26, 46, 32, 255});
            }
            else
            {
                DrawCube(center, size.x, size.y, size.z, world.theme.wallColor);
            }
        }
        else
        {
            float fire = ComputeFirelightAt(world, center, timeSec);
            Color wallCol = ApplyAmbientLighting(world.theme.wallColor, lighting, fire);
            Color wireCol = ApplyAmbientLighting(world.theme.wallWireColor, lighting, fire * 0.5f);
            DrawBoxAABB(wall, wallCol, wireCol);
        }
    }

    for (const auto &door : world.doors)
    {
        if (!door.isOpen)
        {
            float fire = ComputeFirelightAt(world, door.position, timeSec);
            DrawBoxAABB(door.box, useShader ? DARKBROWN : ApplyAmbientLighting(DARKBROWN, lighting, fire),
                        useShader ? GOLD : ApplyAmbientLighting(GOLD, lighting, fire));
        }
    }

    for (const auto &sw : world.secretWalls)
        DrawSecretWall3D(sw, world.theme, lighting, useShader);
    for (const auto &brazier : world.braziers)
        DrawBrazierPedestal(brazier, lighting, useShader, world.theme.isOutdoor);
    for (const auto &chest : world.chests)
        DrawChest3D(chest, lighting, useShader);
    for (const auto &trap : world.spikeTraps)
        DrawSpikeTrap3D(trap, lighting, useShader, world.isModularDungeon ? 0 : styleIdx);
    for (const auto &tab : world.loreTablets)
        DrawLoreTablet3D(tab, lighting, useShader);
    if (world.hasKeeperNpc)
        DrawKeeperNpcBody(world.keeperPos, lighting, useShader);

    if (useShader && lightingSys != nullptr && lightingSys->ready)
        EndShaderMode();
}

void DrawWorldGroundDecals(const World &world, float timeSec, const LightingSystem *lightingSys, bool isNight)
{
    const bool useSoft = (lightingSys != nullptr && lightingSys->shadowTex.id != 0);
    auto drawShadow = [&](Vector3 pos, float radius, float alpha)
    {
        if (useSoft)
            DrawSoftShadowDecal3D(*lightingSys, pos, radius, alpha);
        else
            DrawCylinder({pos.x, pos.y + 0.005f, pos.z}, radius * 0.94f, radius, 0.002f, 14, Fade(BLACK, alpha * 0.7f));
    };

    // Soft radial contact shadows beneath Braziers, Chests, Pickups, Breakables, PushableBoxes & NPCs
    for (const auto &brazier : world.braziers)
        drawShadow(brazier.position, 0.76f, 0.45f);

    for (const auto &chest : world.chests)
    {
        if (chest.isNightOnly && !isNight)
        {
            // Subtle eerie mist ring during daytime teasing where a Phantom Nighttide Chest appears after dark!
            float pulse = 0.85f + 0.15f * sinf(timeSec * 2.4f);
            DrawCylinderWires({chest.position.x, chest.position.y + 0.04f, chest.position.z},
                              0.75f * pulse, 0.75f * pulse, 0.02f, 14, Fade(Color{135, 95, 225, 255}, 0.35f));
            continue;
        }
        drawShadow(chest.position, 0.68f, 0.48f);
        if (!chest.isOpen)
        {
            float pulse = 0.85f + 0.15f * sinf(timeSec * 3.8f);
            Color glow = chest.isNightOnly ? Color{110, 225, 255, 255} : (chest.isSecret ? Color{225, 115, 255, 255} : GOLD);
            DrawCylinder({chest.position.x, chest.position.y + 0.008f, chest.position.z}, 0.72f * pulse, 0.76f * pulse, 0.002f, 16,
                         Fade(glow, 0.18f * pulse));
        }
    }

    for (const auto &bp : world.breakables)
    {
        if (!bp.isBroken)
            drawShadow(bp.position, 0.54f, 0.42f);
    }

    for (const auto &pb : world.pushBoxes)
    {
        drawShadow(pb.position, 0.62f, 0.48f);
        float pulse = 0.85f + 0.15f * sinf(timeSec * 3.2f);
        DrawCylinder({pb.position.x, pb.position.y + 0.008f, pb.position.z}, 0.58f * pulse, 0.62f * pulse, 0.002f, 14,
                     Fade(Color{235, 185, 95, 255}, 0.16f * pulse));
    }

    for (const auto &pickup : world.pickups)
    {
        if (pickup.collected)
            continue;
        drawShadow(pickup.position, 0.28f, 0.44f);
    }

    if (world.hasStaffAltar)
        drawShadow(world.staffAltarPos, 0.88f, 0.48f);

    if (world.hasKeeperNpc)
    {
        float pulse = 0.88f + 0.12f * sinf(timeSec * 2.5f);
        drawShadow(world.keeperPos, 0.66f, 0.52f);
        DrawCylinder({world.keeperPos.x, world.keeperPos.y + 0.008f, world.keeperPos.z}, 0.85f * pulse, 0.90f * pulse, 0.002f, 18,
                     Fade(Color{150, 225, 255, 255}, 0.18f * pulse));
    }

    for (const auto &portal : world.portals)
    {
        float pulse = 0.88f + 0.12f * sinf(timeSec * 3.0f);
        Color glowCol = portal.isReturn ? Color{155, 85, 255, 255} : Color{55, 210, 255, 255};
        DrawCylinder({portal.position.x, portal.position.y + 0.008f, portal.position.z}, 1.02f * pulse, 1.08f * pulse, 0.002f, 20,
                     Fade(glowCol, 0.22f * pulse));
    }
}

void DrawWorldFlames(const World &world, const AtmosphereLighting &lighting, float timeSec, bool useShader, bool isNight)
{
    for (const auto &brazier : world.braziers)
        DrawBrazierFlame(brazier, lighting, timeSec, useShader, world.theme.isOutdoor);

    // Towering Violet-Crimson Tide Anchor Crystals + Sky Beacons visible across the 240m island!
    for (const auto &anchor : world.tideAnchors)
    {
        if (anchor.destroyed)
            continue;
        const Vector3 p = anchor.position;
        float bob = 0.14f * sinf(timeSec * 3.0f + p.x);
        float pulse = 0.88f + 0.16f * sinf(timeSec * 5.2f);
        float hpRatio = Clamp(anchor.hp / fmaxf(anchor.maxHp, 1.0f), 0.0f, 1.0f);
        Color coreCol = Color{215, 55, 245, 255};
        rlPushMatrix();
        rlTranslatef(p.x, p.y + 1.85f + bob, p.z);
        rlRotatef(timeSec * 48.0f, 0.0f, 1.0f, 0.0f);
        DrawCube({0.0f, 0.0f, 0.0f}, 0.46f * pulse, 1.45f, 0.46f * pulse, coreCol);
        DrawCubeWires({0.0f, 0.0f, 0.0f}, 0.56f * pulse, 1.56f, 0.56f * pulse, Fade(Color{255, 160, 255, 255}, 0.90f));
        rlPopMatrix();
        // Tall violet beacon pillar (soars high outdoors, meets vaulted ceiling cleanly indoors!)
        float beamH = world.theme.isOutdoor ? 26.0f : fmaxf(1.2f, WALL_HEIGHT - 2.35f);
        DrawCylinder({p.x, p.y + 2.2f, p.z}, 0.16f * pulse, 0.34f * pulse, beamH, 8, Fade(Color{165, 55, 255, 255}, 0.24f * hpRatio));
    }

    // Runic Fireball Target braziers (pulse crimson-orange when awaiting Ember Staff ignition, blazing gold when lit!)
    for (const auto &ft : world.fireballTargets)
    {
        const Vector3 p = ft.position;
        float pulse = 0.86f + 0.16f * sinf(timeSec * (ft.isLit ? 7.5f : 3.6f));
        if (ft.isLit)
        {
            DrawSphere({p.x, p.y + 1.98f, p.z}, 0.24f * pulse, ORANGE);
            DrawSphere({p.x, p.y + 2.02f, p.z}, 0.14f * pulse, YELLOW);
        }
        else
        {
            DrawSphere({p.x, p.y + 1.94f, p.z}, 0.19f * pulse, Color{235, 72, 42, 255});
            DrawSphereWires({p.x, p.y + 1.94f, p.z}, 0.28f * pulse, 8, 8, Fade(ORANGE, 0.55f));
        }
    }

    // Ash-Keeper NPC spirit lantern + soft eyes under hood
    if (world.hasKeeperNpc)
    {
        const Vector3 p = world.keeperPos;
        float bob = 0.05f * sinf(timeSec * 2.8f);
        float pulse = 0.84f + 0.16f * sinf(timeSec * 4.5f);
        DrawSphere({p.x + 0.46f, p.y + 1.98f + bob, p.z + 0.14f}, 0.14f * pulse, Color{150, 235, 255, 255});
        DrawSphere({p.x + 0.46f, p.y + 1.98f + bob, p.z + 0.14f}, 0.22f * pulse, Fade(Color{120, 210, 255, 255}, 0.35f));
        DrawCube({p.x, p.y + 1.46f, p.z}, 0.34f, 0.07f, 0.46f, Fade(Color{170, 240, 255, 255}, 0.85f));
    }

    // Hovering glowing Sacred Ember Staff awaiting discovery on the Crypt Altar + pulsing rim outline!
    if (world.hasStaffAltar && !world.staffAltarTaken)
    {
        const Vector3 p = world.staffAltarPos;
        float bob = 0.10f * sinf(timeSec * 2.6f);
        float pulse = 0.88f + 0.18f * sinf(timeSec * 5.2f);
        DrawCube({p.x, p.y + 1.48f + bob, p.z}, 0.07f, 1.05f, 0.07f, Color{90, 56, 36, 255});
        DrawCubeWires({p.x, p.y + 1.48f + bob, p.z}, 0.13f, 1.12f, 0.13f, Fade(GOLD, 0.85f * pulse));
        DrawSphere({p.x, p.y + 2.04f + bob, p.z}, 0.16f * pulse, ORANGE);
        DrawSphere({p.x, p.y + 2.04f + bob, p.z}, 0.09f * pulse, YELLOW);
        DrawCylinder({p.x, p.y + 0.96f, p.z}, 0.12f, 0.36f, 1.65f, 12, Fade(ORANGE, 0.16f));
    }

    // Subtle pulsing interactive outline around Pushable Puzzle Crates so players notice they can push & climb them!
    for (const auto &pb : world.pushBoxes)
    {
        float pulse = 0.65f + 0.35f * sinf(timeSec * 3.8f);
        DrawCubeWires({pb.position.x, pb.position.y + 0.40f, pb.position.z}, 0.86f, 0.84f, 0.86f,
                      Fade(Color{135, 225, 255, 255}, 0.65f * pulse));
    }

    // Glowing crimson hazard bands + ember spark on Explosive Oil Barrels so players spot explosive traps!
    for (const auto &bp : world.breakables)
    {
        if (bp.isBroken || !bp.isExplosive)
            continue;
        float pulse = 0.78f + 0.22f * sinf(timeSec * 6.4f + bp.position.x);
        DrawCylinderWires({bp.position.x, bp.position.y + 0.52f, bp.position.z}, 0.43f, 0.43f, 0.14f, 12,
                          Fade(Color{255, 62, 34, 255}, 0.85f * pulse));
        DrawSphere({bp.position.x, bp.position.y + 0.98f, bp.position.z}, 0.08f * pulse,
                   Fade(Color{255, 130, 38, 255}, 0.85f));
    }

    // Old Lighthouse Spire at (0, -73): blazing golden beacon once all 3 Tide Anchors are shattered, else eerie flickering violet!
    if (world.isOpenWorld)
    {
        float lhBaseY = GetOpenWorldHeight(0.0f, -73.0f);
        int remAnchors = CountRemainingTideAnchors(world);
        float flicker = 0.72f + 0.28f * sinf(timeSec * 4.2f);
        Color beaconCol = (remAnchors == 0) ? Color{255, 210, 95, 255} : Color{165, 95, 245, 255};
        DrawSphere({0.0f, lhBaseY + 23.6f, -73.0f}, (remAnchors == 0 ? 2.4f : 1.5f) * flicker, Fade(beaconCol, 0.85f));
        DrawCylinder({0.0f, lhBaseY + 24.0f, -73.0f}, 0.6f, 2.2f, 24.0f, 8, Fade(beaconCol, 0.18f));
    }
    else if (!world.isModularDungeon && world.theme.styleId == 3)
    {
        float flicker = 0.65f + 0.35f * sinf(timeSec * 4.2f);
        DrawSphere({0.0f, 18.8f, -34.0f}, 1.15f * flicker, Fade(Color{255, 190, 95, 255}, 0.72f));
        DrawSphere({0.0f, 18.8f, -34.0f}, 2.10f * flicker, Fade(Color{120, 215, 255, 255}, 0.22f));
    }

    // Ethereal floating mist motes orbiting & spiraling smoothly around each stationary Portal vortex
    for (const auto &portal : world.portals)
    {
        const Vector3 p = portal.position;
        const bool rotated90 = (fabsf(sinf(portal.yawDeg * DEG2RAD)) > 0.5f);
        const Vector3 right = rotated90 ? Vector3{0.0f, 0.0f, -1.0f} : Vector3{1.0f, 0.0f, 0.0f};
        const Vector3 fwd = rotated90 ? Vector3{1.0f, 0.0f, 0.0f} : Vector3{0.0f, 0.0f, 1.0f};

        Color wispCol = portal.isReturn ? Color{195, 130, 255, 255} : Color{110, 235, 255, 255};
        for (int i = 0; i < 12; ++i)
        {
            float fi = static_cast<float>(i);
            float ang = timeSec * (1.15f + 0.15f * (i % 3)) + fi * (PI * 2.0f / 12.0f);
            float rx = cosf(ang) * (0.72f + 0.18f * sinf(timeSec * 1.7f + fi));
            float ry = p.y + 1.35f + sinf(ang) * (0.98f + 0.14f * cosf(timeSec * 1.4f + fi));
            float rz = sinf(ang * 2.0f + timeSec) * 0.24f;
            float alpha = 0.35f + 0.35f * (0.5f + 0.5f * sinf(timeSec * 2.6f + fi * 1.3f));
            Vector3 mp = {p.x + right.x * rx + fwd.x * rz, ry, p.z + right.z * rx + fwd.z * rz};
            DrawCube(mp, 0.055f, 0.055f, 0.055f, Fade(wispCol, alpha));
        }
    }

    // Subtle rising golden shimmer motes above unopened Treasure Chests
    for (const auto &chest : world.chests)
    {
        if (chest.isOpen)
            continue;
        if (chest.isNightOnly && !isNight)
            continue;
        Color sparkCol = chest.isNightOnly ? Color{110, 230, 255, 255}
                                           : (chest.isSecret ? Color{235, 140, 255, 255} : GOLD);
        for (int i = 0; i < 3; ++i)
        {
            float cycle = fmodf(timeSec * 0.65f + static_cast<float>(i) * 0.33f, 1.0f);
            float ang = timeSec * 1.8f + static_cast<float>(i) * 2.1f;
            Vector3 mp = {chest.position.x + cosf(ang) * 0.32f, chest.position.y + 0.55f + cycle * 0.85f,
                          chest.position.z + sinf(ang) * 0.32f};
            DrawCube(mp, 0.04f, 0.04f, 0.04f, Fade(sparkCol, 1.0f - cycle));
        }
    }
}

void DrawWorldGlowHalos(const World &world, const Camera3D &camera, const LightingSystem &lightingSys, float timeSec)
{
    if (lightingSys.glowTex.id == 0)
        return;

    if (world.hasKeeperNpc)
    {
        float pulse = 0.90f + 0.10f * sinf(timeSec * 3.4f);
        Vector3 lp = {world.keeperPos.x + 0.46f, world.keeperPos.y + 1.98f, world.keeperPos.z + 0.14f};
        DrawSoftGlowHalo3D(lightingSys, camera, lp, 1.35f * pulse, Fade(Color{135, 225, 255, 255}, 0.40f));
    }

    if (world.hasStaffAltar && !world.staffAltarTaken)
    {
        float pulse = 0.88f + 0.14f * sinf(timeSec * 4.2f);
        Vector3 ap = {world.staffAltarPos.x, world.staffAltarPos.y + 1.95f, world.staffAltarPos.z};
        DrawSoftGlowHalo3D(lightingSys, camera, ap, 1.85f * pulse, Fade(Color{255, 175, 65, 255}, 0.46f));
    }

    for (const auto &ft : world.fireballTargets)
    {
        float pulse = 0.88f + 0.14f * sinf(timeSec * 4.8f);
        Vector3 fp = {ft.position.x, ft.position.y + 1.96f, ft.position.z};
        Color col = ft.isLit ? Color{255, 195, 75, 255} : Color{255, 85, 45, 255};
        DrawSoftGlowHalo3D(lightingSys, camera, fp, (ft.isLit ? 2.1f : 1.45f) * pulse,
                           Fade(col, ft.isLit ? 0.50f : 0.36f));
    }

    for (const auto &anchor : world.tideAnchors)
    {
        if (anchor.destroyed)
            continue;
        float pulse = 0.88f + 0.14f * sinf(timeSec * 4.4f);
        Vector3 ap = {anchor.position.x, anchor.position.y + 1.95f, anchor.position.z};
        DrawSoftGlowHalo3D(lightingSys, camera, ap, 3.2f * pulse, Fade(Color{205, 75, 255, 255}, 0.42f));
    }
}

void DrawSinglePortalBillboard(const Portal &portal, const Camera3D &camera, float timeSec,
                               const LightingSystem &lightingSys, const Texture2D *portalSheet)
{
    (void)portalSheet;

    const Vector3 p = portal.position;
    const bool rotated90 = (fabsf(sinf(portal.yawDeg * DEG2RAD)) > 0.5f);
    const Vector3 right = rotated90 ? Vector3{0.0f, 0.0f, -1.0f} : Vector3{1.0f, 0.0f, 0.0f};
    const Vector3 fwd = rotated90 ? Vector3{1.0f, 0.0f, 0.0f} : Vector3{0.0f, 0.0f, 1.0f};

    // Determine which side of the stationary portal the camera is on so depth layers render strictly back-to-front
    Vector3 toCam = {camera.position.x - p.x, 0.0f, camera.position.z - p.z};
    float sideSign = (toCam.x * fwd.x + toCam.z * fwd.z >= 0.0f) ? 1.0f : -1.0f;

    // Gentle uniform radial swell as the player approaches the stationary 3D vortex (never squashed!)
    float camDist = Vector3Distance(camera.position, p);
    float openAmt = Clamp(Lerp(1.0f, 0.86f, Clamp((camDist - 4.0f) / 14.0f, 0.0f, 1.0f)) +
                              0.03f * sinf(timeSec * 2.2f),
                          0.82f, 1.0f);

    const bool hasPortalShader = (lightingSys.portalReady && lightingSys.whiteTex.id != 0);

    auto drawWorldPortalQuad = [&](float halfW, float yBot, float yTop, float depthOff, Color tint)
    {
        Vector3 c = {p.x + fwd.x * depthOff, p.y, p.z + fwd.z * depthOff};
        Vector3 pBL = {c.x - right.x * halfW, c.y + yBot, c.z - right.z * halfW};
        Vector3 pBR = {c.x + right.x * halfW, c.y + yBot, c.z + right.z * halfW};
        Vector3 pTR = {c.x + right.x * halfW, c.y + yTop, c.z + right.z * halfW};
        Vector3 pTL = {c.x - right.x * halfW, c.y + yTop, c.z - right.z * halfW};

        rlSetTexture(lightingSys.whiteTex.id);
        rlBegin(RL_QUADS);
        rlColor4ub(tint.r, tint.g, tint.b, tint.a);
        rlTexCoord2f(0.0f, 1.0f);
        rlVertex3f(pBL.x, pBL.y, pBL.z);
        rlTexCoord2f(1.0f, 1.0f);
        rlVertex3f(pBR.x, pBR.y, pBR.z);
        rlTexCoord2f(1.0f, 0.0f);
        rlVertex3f(pTR.x, pTR.y, pTR.z);
        rlTexCoord2f(0.0f, 0.0f);
        rlVertex3f(pTL.x, pTL.y, pTL.z);
        rlEnd();
        rlSetTexture(0);
    };

    rlDisableBackfaceCulling();

    if (hasPortalShader)
    {
        // Grand full-archway stationary 3D ethereal vortex (2.4m wide x 3.45m tall, zero flicker!)
        // 1. Far misty halo layer
        BeginBlendMode(BLEND_ADDITIVE);
        SetPortalShaderUniforms(lightingSys, -timeSec * 0.72f + 2.4f, portal.isReturn, openAmt);
        BeginShaderMode(lightingSys.portalShader);
        drawWorldPortalQuad(1.24f, 0.06f, 3.48f, -0.16f * sideSign, Fade(WHITE, 0.38f));
        rlDrawRenderBatchActive();
        EndShaderMode();
        EndBlendMode();

        // 2. Center swirling translucent vortex core
        SetPortalShaderUniforms(lightingSys, timeSec, portal.isReturn, openAmt);
        BeginShaderMode(lightingSys.portalShader);
        drawWorldPortalQuad(1.14f, 0.12f, 3.40f, 0.0f, Fade(WHITE, 0.84f));
        rlDrawRenderBatchActive();
        EndShaderMode();

        // 3. Near misty shimmer veil
        BeginBlendMode(BLEND_ADDITIVE);
        SetPortalShaderUniforms(lightingSys, timeSec * 0.88f + 1.3f, portal.isReturn, openAmt);
        BeginShaderMode(lightingSys.portalShader);
        drawWorldPortalQuad(1.24f, 0.06f, 3.48f, 0.16f * sideSign, Fade(WHITE, 0.38f));
        rlDrawRenderBatchActive();
        EndShaderMode();
        EndBlendMode();
    }
    else
    {
        Color col = portal.isReturn ? Color{155, 95, 255, 255} : SKYBLUE;
        float pulse = 0.45f + 0.12f * sinf(timeSec * 3.0f);
        DrawCube({p.x, 1.35f, p.z}, rotated90 ? 0.18f : 1.75f, 2.25f, rotated90 ? 1.75f : 0.18f, Fade(col, pulse));
    }

    rlEnableBackfaceCulling();
}

void DrawWorldEmissive(const World &world, const AtmosphereLighting &lighting, const Camera3D &camera,
                       float timeSec, bool useShader, const Texture2D *portalSheet)
{
    DrawWorldFlames(world, lighting, timeSec, useShader);

    LightingSystem fallbackSys{};
    for (const auto &portal : world.portals)
        DrawSinglePortalBillboard(portal, camera, timeSec, fallbackSys, portalSheet);
}
