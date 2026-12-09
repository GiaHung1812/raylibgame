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
    world.wallGrid.clear();
    world.explored.clear();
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

    // 5. Place friendly Ash-Keeper NPC beside Zone 0's sanctuary Brazier
    if (zoneIndex == 0)
    {
        Vector3 anchor = playerSpawnPos;
        if (!world.braziers.empty())
        {
            float bestD = 1e9f;
            for (const auto &b : world.braziers)
            {
                float d = Vector3DistanceSqr(b.position, playerSpawnPos);
                if (d < bestD)
                {
                    bestD = d;
                    anchor = b.position;
                }
            }
        }

        static constexpr int OFFSETS[8][2] = {
            {1, 0}, {-1, 0}, {0, 1}, {0, -1}, {1, 1}, {-1, 1}, {1, -1}, {-1, -1}};
        int ax = 0, ay = 0;
        WorldToGrid(grid, anchor, ax, ay);
        for (const auto &o : OFFSETS)
        {
            int nx = ax + o[0];
            int ny = ay + o[1];
            if (!IsWalkable(grid, nx, ny))
                continue;
            Vector3 candidate = GridToWorld(grid, nx, ny);
            if (Vector3Distance(candidate, playerSpawnPos) > 1.2f)
            {
                world.hasKeeperNpc = true;
                world.keeperPos = candidate;
                break;
            }
        }
    }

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
    if (!brazier.isLit)
        return;

    const Vector3 p = brazier.position;
    const float baseY = isOutdoor ? (p.y + 0.30f) : (p.y + 1.08f);
    float flick = 0.85f + 0.15f * sinf(timeSec * 11.5f + brazier.flickerPhase) *
                              cosf(timeSec * 6.3f + brazier.flickerPhase * 0.5f);
    float swayX = sinf(timeSec * 8.0f + brazier.flickerPhase) * 0.03f;
    float swayZ = cosf(timeSec * 7.2f + brazier.flickerPhase) * 0.03f;

    // Fallback floor halo only when GLSL point-light shader is inactive
    if (!useShader)
    {
        float poolAlpha = lighting.isNight ? 0.24f : 0.14f;
        DrawCylinder({p.x, p.y + 0.01f, p.z}, brazier.lightRadius * 0.88f, brazier.lightRadius, 0.02f, 20,
                     Fade({255, 150, 45, 255}, poolAlpha * flick));
        DrawCylinder({p.x, p.y + 0.015f, p.z}, brazier.lightRadius * 0.35f, brazier.lightRadius * 0.45f, 0.02f, 16,
                     Fade({255, 205, 95, 255}, poolAlpha * 1.15f * flick));
    }

    // Bright unlit glowing coals + flickering multi-layer 3D flame + rising ember sparks
    float strength = Clamp(brazier.flameStrength, 0.15f, 1.0f);
    DrawCube({p.x, baseY, p.z}, 0.38f, 0.06f, 0.38f, Fade(Color{255, 95, 24, 255}, strength));

    float outerH = 0.58f * flick * strength;
    float innerH = 0.36f * flick * strength;
    float outerW = 0.32f * (0.55f + 0.45f * strength);
    float innerW = 0.18f * (0.55f + 0.45f * strength);
    DrawCube({p.x + swayX, baseY + 0.02f + outerH * 0.5f, p.z + swayZ}, outerW, outerH, outerW, Fade(ORANGE, 0.86f * strength));
    DrawCube({p.x - swayX * 0.5f, baseY + 0.04f + innerH * 0.5f, p.z - swayZ * 0.5f}, innerW, innerH, innerW, Fade(YELLOW, 0.95f * strength));

    for (int i = 0; i < 4; ++i)
    {
        float cycle = fmodf(timeSec * 0.85f + brazier.flickerPhase + static_cast<float>(i) * 0.25f, 1.0f);
        float angle = brazier.flickerPhase + static_cast<float>(i) * 1.7f + cycle * 3.0f;
        float radius = 0.14f + cycle * 0.22f;
        Vector3 emberPos = {p.x + cosf(angle) * radius, baseY + 0.26f + cycle * 1.25f, p.z + sinf(angle) * radius};
        DrawCube(emberPos, 0.045f, 0.045f, 0.045f, Fade(GOLD, 1.0f - cycle));
    }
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

float GetWorldGroundHeight(const World &world, float x, float z)
{
    if (!world.theme.isOutdoor)
        return 0.0f;
    return GetTerrainHeightForStyle(world.theme.styleId, x, z);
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

    // Auto-normalized real 3D .glb dark-fantasy prop models (1.0 unit = 1 meter!)
    TryLoadNormalizedModel("assets/models/chest.glb", 0.64f, lightingSys, assets.chestModel);
    TryLoadNormalizedModel("assets/models/campFire.glb", 0.44f, lightingSys, assets.brazierModel);
    TryLoadNormalizedModel("assets/models/candelabraLit.glb", 1.16f, lightingSys, assets.candelabraModel);
    TryLoadNormalizedModel("assets/models/box.glb", 0.78f, lightingSys, assets.crateModel);
    TryLoadNormalizedModel("assets/models/barrel.glb", 0.88f, lightingSys, assets.barrelModel);
    TryLoadNormalizedModel("assets/models/brokeBarrel.glb", 0.40f, lightingSys, assets.brokeBarrelModel);
    TryLoadNormalizedModel("assets/models/bonePile.glb", 0.42f, lightingSys, assets.bonePileModel);
    TryLoadNormalizedModel("assets/models/doorModel.glb", 3.10f, lightingSys, assets.doorModel);
    TryLoadNormalizedModel("assets/models/tree.glb", 5.8f, lightingSys, assets.treeModel);
    TryLoadNormalizedModel("assets/models/keeper.glb", 1.85f, lightingSys, assets.keeperModel);

    for (int s = 0; s < 4; ++s)
    {
        assets.wallTextures[static_cast<size_t>(s)] = GenStoneWallTexture(s);
        assets.floorTextures[static_cast<size_t>(s)] = GenFloorTexture(s);
    }
    assets.ceilingTextures[0] = GenCeilingTexture(0);
    assets.ceilingTextures[1] = GenCeilingTexture(2);
    assets.barkTexture = GenBarkTexture();
    assets.doorTexture = GenLockedDoorTexture();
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

    auto unloadNorm = [](NormalizedModel &nm)
    {
        if (nm.loaded)
            UnloadModel(nm.model);
        nm = {};
    };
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
                Enemy enemy;
                InitEnemy(enemy, tilePos, EnemyType::Boss);
                world.enemies.push_back(enemy);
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

void RespawnZoneEnemies(World &world, int ngPlusLevel)
{
    // Preserve Boss HP/defeat state; respawn all standard & Elite zone guardians on player death
    std::vector<Enemy> preservedBosses;
    for (const auto &e : world.enemies)
    {
        if (e.type == EnemyType::Boss && e.state != EnemyState::Dead)
            preservedBosses.push_back(e);
    }

    world.enemies.clear();
    for (const auto &rec : world.enemySpawns)
    {
        if (rec.type == EnemyType::Boss)
        {
            if (!preservedBosses.empty())
            {
                Enemy resetBoss;
                InitEnemy(resetBoss, rec.position, EnemyType::Boss);
                if (ngPlusLevel > 0)
                    ApplyEnemyNgPlusScaling(resetBoss, ngPlusLevel);
                world.enemies.push_back(resetBoss);
            }
            continue;
        }
        Enemy e;
        InitEnemy(e, rec.position, rec.type);
        if (rec.isElite)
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
    if (GetItemCount(player, ItemType::Key) <= 0)
        return false;

    int idx = FindNearestClosedDoorIndex(world, player.position, maxDist);
    if (idx < 0)
        return false;

    Door &door = world.doors[static_cast<size_t>(idx)];
    player.inventory[ItemType::Key] -= 1;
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

const Chest *FindNearestClosedChest(const World &world, Vector3 pos, float maxDist)
{
    const Chest *nearest = nullptr;
    float bestDistSq = maxDist * maxDist;

    for (const auto &chest : world.chests)
    {
        if (chest.isOpen)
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

bool TryOpenNearestChest(World &world, Player &player, Vector3 &outChestPos, int &outGoldAmount, float maxDist)
{
    int bestIdx = -1;
    float bestDistSq = maxDist * maxDist;

    for (size_t i = 0; i < world.chests.size(); ++i)
    {
        const Chest &chest = world.chests[i];
        if (chest.isOpen)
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
    outGoldAmount = chest.isSecret ? 125 : 70;

    // Rich Gold treasury + scarce survival supplies (story-focused: Gold, Flasks & Fuel)
    player.inventory[ItemType::Gold] += outGoldAmount;
    SpawnPickup(world.pickups, ItemType::HealthPotion,
                {chest.position.x - 0.35f, chest.position.y, chest.position.z + 0.22f}, 1);
    SpawnPickup(world.pickups, chest.isSecret ? ItemType::ManaPotion : ItemType::Fuel,
                {chest.position.x + 0.35f, chest.position.y, chest.position.z + 0.22f}, 1);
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
    else if (roll < 75)
    {
        SpawnPickup(world.pickups, ItemType::HealthPotion, pos, 1);
    }
    else if (roll < 90)
    {
        SpawnPickup(world.pickups, ItemType::Fuel, pos, 1);
    }
    else
    {
        SpawnPickup(world.pickups, ItemType::ManaPotion, pos, 1);
    }
}

bool DamageBreakableRay(World &world, Ray ray, float maxDist, Vector3 &outBrokenPos, int ngPlusLevel)
{
    int bestIdx = -1;
    float bestDist = maxDist + 0.1f;

    for (size_t i = 0; i < world.breakables.size(); ++i)
    {
        const BreakableProp &bp = world.breakables[i];
        if (bp.isBroken)
            continue;
        BoundingBox box = {
            {bp.position.x - 0.44f, bp.position.y, bp.position.z - 0.44f},
            {bp.position.x + 0.44f, bp.position.y + 0.92f, bp.position.z + 0.44f}};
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
    SpawnBreakableLoot(world, bp.position, ngPlusLevel);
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

    // 1. Pushable Crates: walking against a bronze-bound puzzle crate smoothly slides it along floor
    for (auto &pb : world.pushBoxes)
    {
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
                  bool useShader, const LightingSystem *lightingSys, const WorldAssets *assets)
{
    const bool useTexturedModels = (useShader && lightingSys != nullptr && lightingSys->ready &&
                                    assets != nullptr && assets->ready);
    const int styleIdx = std::max(0, std::min(3, world.theme.styleId));

    if (useTexturedModels)
    {
        // --- PASS 1: World-space box-projected textured architecture ---
        Model cube = assets->cubeModel;
        Model plane = assets->planeModel;

        // Ground: 3-Layer Height-Blended 3D Terrain outdoors (surfaceDetail = 3.0), flagstones indoors (2.0)!
        if (world.theme.isOutdoor)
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

        // Enclosed dungeon ceilings for indoor realms (Sunken Crypt & Abandoned Mine)
        if (!world.theme.isOutdoor)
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

        // Walls, pillars & outdoor natural barriers (ZERO brick walls in Mire Woods, open ocean battlements at Lighthouse!)
        Texture2D wallTex = assets->wallTextures[static_cast<size_t>(styleIdx)];
        cube.materials[0].maps[MATERIAL_MAP_DIFFUSE].texture = wallTex;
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
                // Mire Woods: EVERY obstacle tile is natural dense woodland (gnarled ancient tree trunk — NEVER a brick wall!)
                unsigned int h = PixelHash(static_cast<int>(roundf(center.x)), static_cast<int>(roundf(center.z)), 401);
                float ox = (static_cast<float>(h % 7) - 3.0f) * 0.08f;
                float oz = (static_cast<float>((h >> 4) % 7) - 3.0f) * 0.08f;
                float gy = GetTerrainHeightForStyle(1, center.x + ox, center.z + oz);
                float trunkW = isPillar ? 0.88f : (0.76f + static_cast<float>((h >> 8) % 5) * 0.07f);
                float trunkH = isPillar ? 5.2f : (4.3f + static_cast<float>((h >> 12) % 6) * 0.38f);
                if (assets->treeModel.loaded)
                {
                    SetLightingSurfaceDetail(*lightingSys, 0.0f);
                    DrawNormalizedModel(assets->treeModel, {center.x + ox, gy - 0.1f, center.z + oz},
                                        static_cast<float>((h % 12) * 30), 1.0f, WHITE);
                    SetLightingSurfaceDetail(*lightingSys, 2.0f);
                }
                else
                {
                    cube.materials[0].maps[MATERIAL_MAP_DIFFUSE].texture = assets->barkTexture;
                    DrawModelEx(cube, {center.x + ox, gy + trunkH * 0.5f - 0.6f, center.z + oz},
                                {0.0f, 1.0f, 0.0f}, static_cast<float>((h % 6) * 15),
                                {trunkW, trunkH + 1.2f, trunkW}, Color{98, 72, 50, 255});
                    cube.materials[0].maps[MATERIAL_MAP_DIFFUSE].texture = wallTex;
                }
            }
            else if (styleIdx == 3)
            {
                // Old Lighthouse: Weathered coastal cliff walls & broken chest-high battlements so ocean & Sea Stacks stay visible!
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

        // Stone lintel caps above Doors ONLY indoors (never float masonry blocks in open-air forest/coast!)
        if (!world.theme.isOutdoor)
        {
            for (const auto &door : world.doors)
            {
                Vector3 lintelPos = {door.position.x, door.position.y + 3.85f, door.position.z};
                DrawModelEx(cube, lintelPos, {0.0f, 1.0f, 0.0f}, 0.0f, {BLOCK_SIZE, 1.30f, BLOCK_SIZE}, world.theme.wallColor);
            }
        }

        // Animated Locked Doors (indoors slide smoothly up into masonry; outdoors retract smoothly downward into threshold!)
        SetLightingSurfaceDetail(*lightingSys, 0.0f);
        cube.materials[0].maps[MATERIAL_MAP_DIFFUSE].texture = assets->doorTexture;
        for (const auto &door : world.doors)
        {
            if (door.isOpen && door.openAnim >= 0.99f)
                continue;
            float slideSign = world.theme.isOutdoor ? -1.0f : 1.0f;
            float doorH = world.theme.isOutdoor ? 2.55f : 3.25f;
            float slideY = slideSign * door.openAnim * door.openAnim * (doorH + 0.1f);
            if (assets->doorModel.loaded)
            {
                Vector3 dp = {door.position.x, door.position.y + slideY, door.position.z};
                DrawNormalizedModel(assets->doorModel, dp, door.yawDeg, 1.0f, WHITE);
            }
            else
            {
                bool rot90 = (fabsf(sinf(door.yawDeg * DEG2RAD)) > 0.5f);
                Vector3 size = world.theme.isOutdoor
                                   ? (rot90 ? Vector3{0.32f, doorH, BLOCK_SIZE * 0.96f}
                                            : Vector3{BLOCK_SIZE * 0.96f, doorH, 0.32f})
                                   : Vector3{door.box.max.x - door.box.min.x, doorH, door.box.max.z - door.box.min.z};
                Vector3 center = {door.position.x, door.position.y + doorH * 0.5f + slideY, door.position.z};
                DrawModelEx(cube, center, {0.0f, 1.0f, 0.0f}, 0.0f, size, WHITE);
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

        for (size_t wi = 0; wi < world.wallObstacles.size(); ++wi)
        {
            bool isPillar = (wi < world.wallIsPillar.size() && world.wallIsPillar[wi] != 0);
            const AABB &wall = world.wallObstacles[wi];
            Vector3 size = {wall.max.x - wall.min.x, wall.max.y - wall.min.y, wall.max.z - wall.min.z};
            Vector3 center = {(wall.min.x + wall.max.x) * 0.5f,
                              (wall.min.y + wall.max.y) * 0.5f,
                              (wall.min.z + wall.max.z) * 0.5f};

            if (styleIdx == 1)
            {
                // Dense forest canopies + mossy boulders / thorny undergrowth around EVERY woodland tree!
                if (!assets->treeModel.loaded)
                {
                    unsigned int h = PixelHash(static_cast<int>(roundf(center.x)), static_cast<int>(roundf(center.z)), 401);
                    float ox = (static_cast<float>(h % 7) - 3.0f) * 0.08f;
                    float oz = (static_cast<float>((h >> 4) % 7) - 3.0f) * 0.08f;
                    float gy = GetTerrainHeightForStyle(1, center.x + ox, center.z + oz);
                    float trunkH = isPillar ? 5.2f : (4.3f + static_cast<float>((h >> 12) % 6) * 0.38f);
                    float canopyR = isPillar ? 1.75f : (1.55f + static_cast<float>((h >> 6) % 4) * 0.14f);

                    Color pineDark = {24, 48, 30, 255};
                    Color pineMid = {34, 64, 38, 255};
                    Color bushCol = {38, 66, 36, 255};
                    Color mossRock = {74, 82, 76, 255};

                    // Tiered conical pine canopy
                    DrawCylinder({center.x + ox, gy + trunkH * 0.58f, center.z + oz},
                                 canopyR * 0.32f, canopyR, 1.55f, 7, pineDark);
                    DrawCylinder({center.x + ox, gy + trunkH * 0.58f + 1.15f, center.z + oz},
                                 canopyR * 0.15f, canopyR * 0.78f, 1.45f, 7, pineMid);
                    DrawCylinder({center.x + ox, gy + trunkH * 0.58f + 2.25f, center.z + oz},
                                 0.02f, canopyR * 0.48f, 1.15f, 6, pineDark);

                    // Natural forest undergrowth / mossy boulder blocking ground gaps between border trees
                    if (!isPillar)
                    {
                        if ((h & 3) == 0)
                        {
                            DrawCube({center.x - ox, gy + 0.52f, center.z - oz}, 1.52f, 1.04f, 1.44f, mossRock);
                            DrawCube({center.x + 0.25f, gy + 0.92f, center.z - 0.18f}, 0.95f, 0.55f, 0.88f, mossRock);
                        }
                        else
                        {
                            DrawSphere({center.x - ox * 1.1f, gy + 0.58f, center.z + oz * 0.8f}, 0.92f, bushCol);
                            DrawSphere({center.x + 0.38f, gy + 0.44f, center.z - 0.36f}, 0.68f, pineDark);
                        }
                    }
                }
                continue;
            }

            if (!isPillar)
            {
                // Coastal Lighthouse broken stone merlons along top of low sea walls
                if (styleIdx == 3)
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

        if (styleIdx == 3)
        {
            Vector3 spire = {0.0f, 0.0f, -34.0f};
            DrawCube({spire.x, 8.0f, spire.z}, 5.6f, 16.0f, 5.6f, Color{92, 96, 108, 255});
            DrawCube({spire.x, 16.8f, spire.z}, 6.6f, 1.4f, 6.6f, Color{68, 72, 82, 255});
            DrawCube({spire.x, 18.8f, spire.z}, 4.0f, 2.8f, 4.0f, Color{42, 46, 56, 255});
            DrawCube({spire.x, 20.9f, spire.z}, 4.8f, 1.4f, 4.8f, Color{58, 62, 74, 255});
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
                DrawChest3D(chest, lighting, true);
        }
        for (const auto &trap : world.spikeTraps)
            DrawSpikeTrap3D(trap, lighting, true, styleIdx);
        for (const auto &sw : world.floorSwitches)
            DrawFloorSwitch3D(sw, lighting, true);
        for (const auto &ft : world.fireballTargets)
            DrawFireballTarget3D(ft, lighting, true);
        for (const auto &bp : world.breakables)
        {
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
                // Celebratory bounce while opening (0..1) + warm dim tint after looted
                float bounce = 1.0f + sinf(chest.openAnim * PI) * 0.14f;
                Color tint = chest.isOpen ? Color{135, 128, 122, 255}
                                          : (chest.isSecret ? Color{255, 225, 255, 255} : WHITE);
                DrawNormalizedModel(assets->chestModel, chest.position, 0.0f, bounce, tint);
            }
        }
        if (assets->keeperModel.loaded && world.hasKeeperNpc)
            DrawNormalizedModel(assets->keeperModel, world.keeperPos, 0.0f, 1.0f, WHITE);

        for (const auto &bp : world.breakables)
        {
            if (!bp.isBroken)
            {
                if (bp.isBarrel && assets->barrelModel.loaded)
                    DrawNormalizedModel(assets->barrelModel, bp.position, 0.0f, 1.0f, WHITE);
                else if (!bp.isBarrel && assets->crateModel.loaded)
                    DrawNormalizedModel(assets->crateModel, bp.position, 0.0f, 1.0f, WHITE);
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
        DrawSpikeTrap3D(trap, lighting, useShader, styleIdx);
    for (const auto &tab : world.loreTablets)
        DrawLoreTablet3D(tab, lighting, useShader);
    if (world.hasKeeperNpc)
        DrawKeeperNpcBody(world.keeperPos, lighting, useShader);

    if (useShader && lightingSys != nullptr && lightingSys->ready)
        EndShaderMode();
}

void DrawWorldGroundDecals(const World &world, float timeSec, const LightingSystem *lightingSys)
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
        drawShadow(chest.position, 0.68f, 0.48f);
        if (!chest.isOpen)
        {
            float pulse = 0.85f + 0.15f * sinf(timeSec * 3.8f);
            Color glow = chest.isSecret ? Color{225, 115, 255, 255} : GOLD;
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

void DrawWorldFlames(const World &world, const AtmosphereLighting &lighting, float timeSec, bool useShader)
{
    for (const auto &brazier : world.braziers)
        DrawBrazierFlame(brazier, lighting, timeSec, useShader, world.theme.isOutdoor);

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

    // Hovering glowing Sacred Ember Staff awaiting discovery on the Crypt Altar!
    if (world.hasStaffAltar && !world.staffAltarTaken)
    {
        const Vector3 p = world.staffAltarPos;
        float bob = 0.10f * sinf(timeSec * 2.6f);
        float pulse = 0.88f + 0.18f * sinf(timeSec * 5.2f);
        DrawCube({p.x, p.y + 1.48f + bob, p.z}, 0.07f, 1.05f, 0.07f, Color{90, 56, 36, 255});
        DrawSphere({p.x, p.y + 2.04f + bob, p.z}, 0.16f * pulse, ORANGE);
        DrawSphere({p.x, p.y + 2.04f + bob, p.z}, 0.09f * pulse, YELLOW);
        DrawCylinder({p.x, p.y + 0.96f, p.z}, 0.12f, 0.36f, 1.65f, 12, Fade(ORANGE, 0.16f));
    }

    // Old Lighthouse Spire: faint dying ember flicker atop the lantern room
    if (world.theme.styleId == 3)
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
        Color sparkCol = chest.isSecret ? Color{235, 140, 255, 255} : GOLD;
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

    const float flameY = world.theme.isOutdoor ? 0.55f : 1.32f;
    for (const auto &b : world.braziers)
    {
        if (!b.isLit)
            continue;
        float flick = 0.88f + 0.12f * sinf(timeSec * 10.2f + b.flickerPhase);
        float str = Clamp(b.flameStrength, 0.2f, 1.0f);
        Vector3 gp = {b.position.x, b.position.y + flameY, b.position.z};
        DrawSoftGlowHalo3D(lightingSys, camera, gp, 1.95f * flick * str, Fade(Color{255, 155, 65, 255}, 0.42f * str));
    }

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
        // Pure stationary 3D ethereal vortex (3 depth-sorted parallax layers -> dreamy volume, zero flicker!)
        // 1. Far misty halo layer
        BeginBlendMode(BLEND_ADDITIVE);
        SetPortalShaderUniforms(lightingSys, -timeSec * 0.72f + 2.4f, portal.isReturn, openAmt);
        BeginShaderMode(lightingSys.portalShader);
        drawWorldPortalQuad(1.12f, 0.16f, 2.58f, -0.15f * sideSign, Fade(WHITE, 0.34f));
        rlDrawRenderBatchActive();
        EndShaderMode();
        EndBlendMode();

        // 2. Center swirling translucent vortex core
        SetPortalShaderUniforms(lightingSys, timeSec, portal.isReturn, openAmt);
        BeginShaderMode(lightingSys.portalShader);
        drawWorldPortalQuad(1.02f, 0.22f, 2.52f, 0.0f, Fade(WHITE, 0.78f));
        rlDrawRenderBatchActive();
        EndShaderMode();

        // 3. Near misty shimmer veil
        BeginBlendMode(BLEND_ADDITIVE);
        SetPortalShaderUniforms(lightingSys, timeSec * 0.88f + 1.3f, portal.isReturn, openAmt);
        BeginShaderMode(lightingSys.portalShader);
        drawWorldPortalQuad(1.12f, 0.16f, 2.58f, 0.15f * sideSign, Fade(WHITE, 0.34f));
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
