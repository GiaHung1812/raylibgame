#pragma once

#include <cstddef>

struct LoreEntry
{
    int id = 0;
    int zoneIndex = 0;
    const char *title = "";
    const char *body = "";
    const char *footnote = "";
};

struct ZoneStoryInfo
{
    const char *romanNumeral = "";
    const char *title = "";
    const char *subtitle = "";
};

struct KeeperDialogue
{
    const char *speaker = "";
    const char *stageLabel = "";
    const char *line1 = "";
    const char *line2 = "";
    const char *hint = "";
};

constexpr size_t LORE_ENTRY_COUNT = 12;

const LoreEntry &GetLoreEntry(int id);
const LoreEntry &GetZoneLoreEntry(int zoneIndex, int localIndex);
const ZoneStoryInfo &GetZoneStoryInfo(int zoneIndex);
const char *GetIntroParagraph(int index);
int GetIntroParagraphCount();
KeeperDialogue GetKeeperDialogue(int highestZoneReached, bool bossDefeated, int ngPlusLevel);
const char *GetCurrentObjectiveText(int currentZone, int highestZoneReached, bool bossDefeated, int ngPlusLevel);
char ComputePilgrimRank(int deaths, int loreFound, int secretsFound, int ngPlusLevel);
