#include "save.h"
#include "game.h"
#include <raymath.h>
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

    out << "REQUIEM_SAVE_V7\n";
    out << "CURRENT_ZONE " << game.currentZone << " " << (game.bossDefeated ? 1 : 0) << "\n";
    out << "TIDE_ANCHORS_GLOBAL " << (game.tideAnchorsBroken[0] ? 1 : 0) << " "
        << (game.tideAnchorsBroken[1] ? 1 : 0) << " " << (game.tideAnchorsBroken[2] ? 1 : 0) << "\n";
    out << "CLOCK " << game.clock.timeOfDay << " " << game.clock.dayCount << " "
        << static_cast<int>(game.weather.type) << "\n";
    out << "PLAYER " << game.player.position.x << " " << game.player.position.y << " " << game.player.position.z
        << " " << game.player.health << " " << game.player.maxHealth
        << " " << game.player.mana << " " << game.player.maxMana
        << " " << game.player.meleeUpgradeLevel << " " << game.player.staffUpgradeLevel
        << " " << static_cast<int>(game.weapon.activeType)
        << " " << game.player.vitalityUpgradeLevel << " " << game.player.armorUpgradeLevel
        << " " << (game.player.hasEmberStaff ? 1 : 0) << "\n";

    out << "INVENTORY " << game.player.inventory.size();
    for (const auto &kv : game.player.inventory)
        out << " " << static_cast<int>(kv.first) << " " << kv.second;
    out << "\n";
    out << "RELICS " << static_cast<int>(game.player.relicsOwned) << " "
        << game.player.equippedRelics[0] << " " << game.player.equippedRelics[1] << "\n";

    out << "BLOODSTAIN " << (game.droppedGold.active ? 1 : 0) << " " << game.droppedGold.zoneIndex << " "
        << game.droppedGold.position.x << " " << game.droppedGold.position.z << " " << game.droppedGold.amount << "\n";

    out << "RUN_STATS " << game.totalKills << " " << game.deathCount << " " << game.secretsFound << "\n";
    out << "NG_PLUS " << game.ngPlusLevel << " " << game.highestZoneReached << "\n";
    out << "SETTINGS " << game.mouseSensitivity << " " << game.audio.masterVolume << " " << game.visualMode << "\n";
    out << "LORE_CODEX";
    for (size_t i = 0; i < LORE_ENTRY_COUNT; ++i)
        out << " " << (game.loreDiscovered[i] ? 1 : 0);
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

        out << "CHESTS " << z.world.chests.size();
        for (const auto &c : z.world.chests)
            out << " " << c.position.x << " " << c.position.y << " " << c.position.z
                << " " << (c.isOpen ? 1 : 0) << " " << (c.isSecret ? 1 : 0) << " " << (c.isNightOnly ? 1 : 0);
        out << "\n";

        out << "TIDE_ANCHORS " << z.world.tideAnchors.size();
        for (const auto &ta : z.world.tideAnchors)
            out << " " << (ta.destroyed ? 1 : 0) << " " << ta.hp;
        out << "\n";

        out << "REST_BRAZIER " << (z.world.hasRestBrazier ? 1 : 0) << " "
            << z.world.lastRestBrazierPos.x << " " << z.world.lastRestBrazierPos.y << " " << z.world.lastRestBrazierPos.z << "\n";

        out << "SECRETS " << z.world.secretWalls.size();
        for (const auto &sw : z.world.secretWalls)
            out << " " << (sw.isBroken ? 1 : 0) << " " << sw.hp;
        out << "\n";

        out << "LORE " << z.world.loreTablets.size();
        for (const auto &tab : z.world.loreTablets)
            out << " " << (tab.isRead ? 1 : 0);
        out << "\n";

        out << "ENEMIES " << z.world.enemies.size() << "\n";
        for (const auto &e : z.world.enemies)
        {
            if (e.state == EnemyState::Dead)
                continue;
            out << "E " << static_cast<int>(e.type) << " " << e.position.x << " " << e.position.y << " "
                << e.position.z << " " << e.health << " " << e.bossPhase << " " << (e.isElite ? 1 : 0)
                << " " << (e.isMiniBoss ? e.miniBossId : 0) << "\n";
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
    if (!std::getline(in, header) ||
        (header != "REQUIEM_SAVE_V7" && header != "NIGHTTIDE_SAVE_V6" && header != "NIGHTTIDE_SAVE_V7"))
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
                int eliteFlag = 0;
                int miniBossId = 0;
                if (ss >> typeInt >> pos.x >> pos.y >> pos.z >> hp >> phase)
                {
                    ss >> eliteFlag >> miniBossId;
                    if (typeInt >= 0 && typeInt < static_cast<int>(EnemyType::Count) &&
                        typeInt != static_cast<int>(EnemyType::Boss))
                    {
                        Enemy enemy;
                        InitEnemy(enemy, pos, static_cast<EnemyType>(typeInt));
                        if (miniBossId > 0)
                            PromoteEnemyToMiniBoss(enemy, miniBossId - 1);
                        else if (eliteFlag != 0)
                            PromoteEnemyToElite(enemy);
                        if (game.ngPlusLevel > 0)
                            ApplyEnemyNgPlusScaling(enemy, game.ngPlusLevel);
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
        else if (tag == "TIDE_ANCHORS_GLOBAL")
        {
            int a0 = 0, a1 = 0, a2 = 0;
            if (ss >> a0 >> a1 >> a2)
            {
                game.tideAnchorsBroken[0] = (a0 != 0);
                game.tideAnchorsBroken[1] = (a1 != 0);
                game.tideAnchorsBroken[2] = (a2 != 0);
            }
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
            int hasStaffFlag = 0;
            ss >> savedPos.x >> savedPos.y >> savedPos.z >> game.player.health >> game.player.maxHealth >>
                game.player.mana >> game.player.maxMana >> game.player.meleeUpgradeLevel >>
                game.player.staffUpgradeLevel >> savedWeapon;
            ss >> game.player.vitalityUpgradeLevel >> game.player.armorUpgradeLevel >> hasStaffFlag;
            game.player.hasEmberStaff = (hasStaffFlag != 0);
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
        else if (tag == "RELICS")
        {
            int owned = 0, eq0 = -1, eq1 = -1;
            if (ss >> owned >> eq0 >> eq1)
            {
                game.player.relicsOwned = static_cast<uint8_t>(owned & 0xFF);
                game.player.equippedRelics = {eq0, eq1};
            }
        }
        else if (tag == "BLOODSTAIN")
        {
            int act = 0;
            ss >> act >> game.droppedGold.zoneIndex >> game.droppedGold.position.x >> game.droppedGold.position.z >>
                game.droppedGold.amount;
            game.droppedGold.position.y = 0.0f;
            game.droppedGold.active = (act != 0 && game.droppedGold.amount > 0);
        }
        else if (tag == "RUN_STATS")
        {
            ss >> game.totalKills >> game.deathCount >> game.secretsFound;
        }
        else if (tag == "NG_PLUS")
        {
            ss >> game.ngPlusLevel >> game.highestZoneReached;
        }
        else if (tag == "SETTINGS")
        {
            float sens = 0.0025f;
            float vol = 0.85f;
            int visMode = game.visualMode;
            if (ss >> sens >> vol)
            {
                ss >> visMode;
                game.mouseSensitivity = Clamp(sens, 0.0008f, 0.0080f);
                SetAudioMasterVolume(game.audio, vol);
                game.visualMode = (visMode < 0 || visMode > 2) ? 0 : visMode;
            }
        }
        else if (tag == "LORE_CODEX")
        {
            for (size_t i = 0; i < LORE_ENTRY_COUNT; ++i)
            {
                int flag = 0;
                if (ss >> flag)
                    game.loreDiscovered[i] = (flag != 0);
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
        else if (tag == "CHESTS" && activeLoadZone >= 0)
        {
            World &w = game.zones[static_cast<size_t>(activeLoadZone)].world;
            w.chests.clear();
            size_t count = 0;
            ss >> count;
            for (size_t i = 0; i < count; ++i)
            {
                float cx = 0.0f, cy = 0.0f, cz = 0.0f;
                int openInt = 0, secretInt = 0, nightInt = 0;
                if (ss >> cx >> cy >> cz >> openInt >> secretInt >> nightInt)
                {
                    Chest c{};
                    c.position = {cx, cy, cz};
                    c.isOpen = (openInt != 0);
                    c.isSecret = (secretInt != 0);
                    c.isNightOnly = (nightInt != 0);
                    w.chests.push_back(c);
                }
            }
        }
        else if (tag == "TIDE_ANCHORS" && activeLoadZone >= 0)
        {
            World &w = game.zones[static_cast<size_t>(activeLoadZone)].world;
            size_t count = 0;
            ss >> count;
            for (size_t i = 0; i < count; ++i)
            {
                int destInt = 0;
                float hpVal = 120.0f;
                if (ss >> destInt >> hpVal)
                {
                    if (i < w.tideAnchors.size())
                    {
                        w.tideAnchors[i].destroyed = (destInt != 0);
                        w.tideAnchors[i].hp = hpVal;
                    }
                }
            }
        }
        else if (tag == "REST_BRAZIER" && activeLoadZone >= 0)
        {
            World &w = game.zones[static_cast<size_t>(activeLoadZone)].world;
            int hasRest = 0;
            Vector3 rp{};
            if (ss >> hasRest >> rp.x >> rp.y >> rp.z)
            {
                w.hasRestBrazier = (hasRest != 0);
                w.lastRestBrazierPos = rp;
            }
        }
        else if (tag == "SECRETS" && activeLoadZone >= 0)
        {
            World &w = game.zones[static_cast<size_t>(activeLoadZone)].world;
            size_t count = 0;
            ss >> count;
            for (size_t i = 0; i < count; ++i)
            {
                int brokenInt = 0, hpVal = 2;
                ss >> brokenInt >> hpVal;
                if (i < w.secretWalls.size())
                {
                    w.secretWalls[i].isBroken = (brokenInt != 0);
                    w.secretWalls[i].hp = hpVal;
                }
            }
            SyncWorldDoorsToGrid(w);
        }
        else if (tag == "LORE" && activeLoadZone >= 0)
        {
            World &w = game.zones[static_cast<size_t>(activeLoadZone)].world;
            size_t count = 0;
            ss >> count;
            for (size_t i = 0; i < count; ++i)
            {
                int readInt = 0;
                ss >> readInt;
                if (i < w.loreTablets.size())
                {
                    w.loreTablets[i].isRead = (readInt != 0);
                    if (w.loreTablets[i].isRead && w.loreTablets[i].loreId >= 0 &&
                        w.loreTablets[i].loreId < static_cast<int>(LORE_ENTRY_COUNT))
                    {
                        game.loreDiscovered[static_cast<size_t>(w.loreTablets[i].loreId)] = true;
                    }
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
    {
        WeaponType wt = static_cast<WeaponType>(savedWeapon);
        if (wt == WeaponType::EmberStaff && !game.player.hasEmberStaff)
            wt = WeaponType::Sword;
        game.weapon.activeType = wt;
    }
    if (game.player.hasEmberStaff && !game.zones.empty() && game.zones[0].initialized)
        game.zones[0].world.staffAltarTaken = true;

    InitGameCamera(game.camera, GetPlayerEyePosition(game.player));
    game.camera.mouseSensitivity = game.mouseSensitivity;
    const World &loadedWorld = GetActiveZone(game).world;
    game.currentRegionName = loadedWorld.isOpenWorld ? GetOpenWorldRegionName(game.player.position) : loadedWorld.theme.name;
    const ZoneTheme &theme = loadedWorld.theme;
    game.lighting = ComputeAtmosphereLighting(game.clock, game.weather, theme.skyColor, theme.isOutdoor);
    return true;
}
