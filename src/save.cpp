#include "save.h"
#include "game.h"
#include <fstream>
#include <sstream>
#include <string>

bool HasSaveFile(const char *path)
{
    std::ifstream in(path);
    return in.good();
}

bool SaveGameState(const Game &game, const char *path)
{
    std::ofstream out(path);
    if (!out.is_open())
        return false;

    out << "NIGHTTIDE_SAVE_V1\n";
    out << "CURRENT_ZONE " << game.currentZone << " " << (game.bossDefeated ? 1 : 0) << "\n";
    out << "CLOCK " << game.clock.timeOfDay << " " << game.clock.dayCount << " "
        << static_cast<int>(game.weather.type) << "\n";
    out << "PLAYER " << game.player.position.x << " " << game.player.position.y << " " << game.player.position.z
        << " " << game.player.health << " " << game.player.maxHealth
        << " " << game.player.mana << " " << game.player.maxMana
        << " " << game.player.meleeUpgradeLevel << " " << game.player.staffUpgradeLevel
        << " " << static_cast<int>(game.weapon.activeType) << "\n";

    out << "INVENTORY " << game.player.inventory.size();
    for (const auto &kv : game.player.inventory)
        out << " " << static_cast<int>(kv.first) << " " << kv.second;
    out << "\n";

    for (size_t zi = 0; zi < game.zones.size(); ++zi)
    {
        const ZoneState &z = game.zones[zi];
        if (!z.initialized)
            continue;

        out << "ZONE " << zi << " " << (z.cleared ? 1 : 0) << "\n";

        out << "DOORS " << z.world.doors.size();
        for (const auto &d : z.world.doors)
            out << " " << (d.isOpen ? 1 : 0);
        out << "\n";

        out << "BRAZIERS " << z.world.braziers.size();
        for (const auto &b : z.world.braziers)
            out << " " << (b.isLit ? 1 : 0) << " " << b.flameStrength;
        out << "\n";

        out << "ENEMIES " << z.world.enemies.size() << "\n";
        for (const auto &e : z.world.enemies)
        {
            if (e.state == EnemyState::Dead)
                continue;
            out << "E " << static_cast<int>(e.type) << " " << e.position.x << " " << e.position.y << " "
                << e.position.z << " " << e.health << " " << e.bossPhase << "\n";
        }
        out << "END_ENEMIES\n";

        out << "PICKUPS " << z.world.pickups.size() << "\n";
        for (const auto &p : z.world.pickups)
        {
            if (p.collected)
                continue;
            out << "P " << static_cast<int>(p.type) << " " << p.position.x << " " << p.position.y << " "
                << p.position.z << " " << p.amount << "\n";
        }
        out << "END_PICKUPS\n";

        out << "EXPLORED " << z.world.explored.size() << " ";
        for (uint8_t cell : z.world.explored)
            out << (cell ? '1' : '0');
        out << "\n";
    }

    return out.good();
}

bool LoadGameState(Game &game, const char *path)
{
    std::ifstream in(path);
    if (!in.is_open())
        return false;

    std::string header;
    if (!std::getline(in, header) || header != "NIGHTTIDE_SAVE_V1")
        return false;

    ResetGame(game);

    int savedZone = 0;
    int bossFlag = 0;
    Vector3 savedPos = game.player.position;
    int savedWeapon = 0;

    std::string line;
    int activeLoadZone = -1;
    bool readingEnemies = false;
    bool readingPickups = false;

    while (std::getline(in, line))
    {
        if (line.empty())
            continue;
        std::istringstream ss(line);
        std::string tag;
        ss >> tag;

        if (readingEnemies)
        {
            if (tag == "END_ENEMIES")
            {
                readingEnemies = false;
            }
            else if (tag == "E" && activeLoadZone >= 0)
            {
                int typeInt = 0;
                Vector3 pos{};
                float hp = 100.0f;
                int phase = 1;
                if (ss >> typeInt >> pos.x >> pos.y >> pos.z >> hp >> phase)
                {
                    if (typeInt >= 0 && typeInt < static_cast<int>(EnemyType::Count))
                    {
                        Enemy enemy;
                        InitEnemy(enemy, pos, static_cast<EnemyType>(typeInt));
                        enemy.health = hp;
                        enemy.bossPhase = phase;
                        game.zones[static_cast<size_t>(activeLoadZone)].world.enemies.push_back(enemy);
                    }
                }
            }
            continue;
        }

        if (readingPickups)
        {
            if (tag == "END_PICKUPS")
            {
                readingPickups = false;
            }
            else if (tag == "P" && activeLoadZone >= 0)
            {
                int typeInt = 0;
                Vector3 pos{};
                int amt = 1;
                if (ss >> typeInt >> pos.x >> pos.y >> pos.z >> amt)
                {
                    SpawnPickup(game.zones[static_cast<size_t>(activeLoadZone)].world.pickups,
                                static_cast<ItemType>(typeInt), pos, amt);
                }
            }
            continue;
        }

        if (tag == "CURRENT_ZONE")
        {
            ss >> savedZone >> bossFlag;
        }
        else if (tag == "CLOCK")
        {
            int wType = 0;
            ss >> game.clock.timeOfDay >> game.clock.dayCount >> wType;
            game.weather.type = (wType == 1) ? WeatherType::Rain : WeatherType::Clear;
            game.weather.intensity = (game.weather.type == WeatherType::Rain) ? 1.0f : 0.0f;
        }
        else if (tag == "PLAYER")
        {
            ss >> savedPos.x >> savedPos.y >> savedPos.z >> game.player.health >> game.player.maxHealth >>
                game.player.mana >> game.player.maxMana >> game.player.meleeUpgradeLevel >>
                game.player.staffUpgradeLevel >> savedWeapon;
        }
        else if (tag == "INVENTORY")
        {
            game.player.inventory.clear();
            size_t count = 0;
            ss >> count;
            for (size_t i = 0; i < count; ++i)
            {
                int key = 0;
                int val = 0;
                if (ss >> key >> val)
                    game.player.inventory[static_cast<ItemType>(key)] = val;
            }
        }
        else if (tag == "ZONE")
        {
            int zi = 0;
            int clearedInt = 0;
            ss >> zi >> clearedInt;
            if (zi >= 0 && zi < static_cast<int>(game.zones.size()))
            {
                EnsureZoneInitialized(game, zi);
                activeLoadZone = zi;
                game.zones[static_cast<size_t>(zi)].cleared = (clearedInt != 0);
            }
            else
            {
                activeLoadZone = -1;
            }
        }
        else if (tag == "DOORS" && activeLoadZone >= 0)
        {
            World &w = game.zones[static_cast<size_t>(activeLoadZone)].world;
            size_t count = 0;
            ss >> count;
            for (size_t i = 0; i < count; ++i)
            {
                int isOpen = 0;
                ss >> isOpen;
                if (i < w.doors.size())
                    w.doors[i].isOpen = (isOpen != 0);
            }
            SyncWorldDoorsToGrid(w);
        }
        else if (tag == "BRAZIERS" && activeLoadZone >= 0)
        {
            World &w = game.zones[static_cast<size_t>(activeLoadZone)].world;
            size_t count = 0;
            ss >> count;
            for (size_t i = 0; i < count; ++i)
            {
                int isLit = 0;
                float strength = 1.0f;
                ss >> isLit >> strength;
                if (i < w.braziers.size())
                {
                    w.braziers[i].isLit = (isLit != 0);
                    w.braziers[i].flameStrength = strength;
                }
            }
        }
        else if (tag == "ENEMIES" && activeLoadZone >= 0)
        {
            game.zones[static_cast<size_t>(activeLoadZone)].world.enemies.clear();
            readingEnemies = true;
        }
        else if (tag == "PICKUPS" && activeLoadZone >= 0)
        {
            game.zones[static_cast<size_t>(activeLoadZone)].world.pickups.clear();
            readingPickups = true;
        }
        else if (tag == "EXPLORED" && activeLoadZone >= 0)
        {
            World &w = game.zones[static_cast<size_t>(activeLoadZone)].world;
            size_t count = 0;
            std::string bits;
            ss >> count >> bits;
            for (size_t i = 0; i < bits.size() && i < w.explored.size(); ++i)
                w.explored[i] = (bits[i] == '1') ? 1 : 0;
        }
    }

    if (savedZone < 0 || savedZone >= static_cast<int>(game.zones.size()))
        savedZone = 0;
    EnsureZoneInitialized(game, savedZone);
    game.currentZone = savedZone;
    game.bossDefeated = (bossFlag != 0);
    game.player.position = savedPos;
    game.player.velocity = {0.0f, 0.0f, 0.0f};
    if (savedWeapon >= 0 && savedWeapon < static_cast<int>(WeaponType::Count))
        game.weapon.activeType = static_cast<WeaponType>(savedWeapon);

    InitGameCamera(game.camera, GetPlayerEyePosition(game.player));
    const ZoneTheme &theme = GetActiveZone(game).world.theme;
    game.lighting = ComputeAtmosphereLighting(game.clock, game.weather, theme.skyColor, theme.isOutdoor);
    return true;
}
