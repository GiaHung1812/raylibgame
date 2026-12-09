#include "lore.h"
#include <array>

namespace
{
constexpr std::array<const char *, 3> INTRO_LINES = {{
    "Three winters ago, the Great Lighthouse of Oakhaven went dark. Without its flame, the black sea crept inland - a drowning curse men called the Nighttide.",
    "The crypts woke. The mire swallowed the King's Road. Even the knights sworn to guard the beacon became hollow shells of rusted iron and ember-red eyes.",
    "You are the last Ash-Bearer. Gather Gold from the fallen, kindle the Shrines of Ember, and cross the drowned realm to face the Warden of the Tide."}};

constexpr std::array<ZoneStoryInfo, 4> ZONE_STORIES = {{
    {"I.", "THE SUNKEN CRYPT", "Where the first Ash-Bearers were sealed in damp stone."},
    {"II.", "MIRE WOODS", "Drowned pines beneath a weeping sky. Guard your flame from the rain."},
    {"III.", "ABANDONED MINE", "The miners dug too deep for ember-oil, and woke the shadows below."},
    {"IV.", "THE OLD LIGHTHOUSE", "Ser Aldric still keeps his silent vigil beside the dead beacon."}}};

constexpr std::array<LoreEntry, LORE_ENTRY_COUNT> LORE_ENTRIES = {{
    // Zone 0: Sunken Crypt
    {0, 0, "OATH OF THE ASH-BEARERS",
     "When the Lighthouse failed, we carried sparks into the dark. Kindle every Brazier you find - within its warm glow you may open the Shrine of Ember [C] and trade Gold for steel, flasks, and fortitude.",
     "Remember: should you fall, all Gold you carry stays where your blood spilled. Reclaim it, or lose it forever."},
    {1, 0, "HOLLOW IRON",
     "The Cursed Guards once wore the crest of Oakhaven. Their heavy blades will cleave a reckless traveler in three strokes. Do not trade blows blindly - watch their raised blade, time your Parry [RMB], and drive home a Riposte.",
     "A staggered knight yields double damage and spills a rich purse of Gold."},
    {2, 0, "WHISPERS BEHIND STONE",
     "Old masons hid tribute vaults and shortcuts behind thin mortar. Look closely for stone walls veined with faint golden cracks - two heavy strikes or a single Fireball will bring them crashing down.",
     "The bold are rewarded where the hurried walk past."},

    // Zone 1: Mire Woods
    {3, 1, "THE DROWNED ROAD",
     "Rain never truly leaves the Mire. When the storm rolls in, open Braziers hiss and die within moments. Spend your Gold while the fire lives, or seek shelter in stone halls beyond the trees.",
     "Carry spare Fuel, for night falls fast beneath the canopy."},
    {4, 1, "CHILDREN OF THE MIST",
     "Shadow Wraiths drink the darkness around them. Plain steel barely scratches their shrouded forms in unlit woods - draw them into Brazier firelight, or burn away their shroud with the Ember Staff [2].",
     "Fire reveals what shadow conceals."},
    {5, 1, "ALDRIC'S DISPATCH",
     "By order of Commander Aldric: seal the forest gate and hold the pass. If the Mire swallows the mine road, no oil will reach the Lighthouse before the solstice. Stand fast, brothers.",
     "- Wax seal broken, stained with black salt water."},

    // Zone 2: Abandoned Mine
    {6, 2, "THE DEEP SEAM",
     "For forty days we hammered beneath the cliff seeking ember-oil. On the forty-first, the rock gave way to a salt-wet vault older than Oakhaven itself. The lanterns turned blue, and the dead climbed out.",
     "- Foreman's Log, Shaft IV."},
    {7, 2, "IRON TEETH",
     "We laid iron spike grates across the narrow tunnels to slow the hollow guards. Listen for the rattle of chains beneath your boots - step clear when the grates glow red, or lure the dead across them.",
     "The mine cares not whose blood coats its iron."},
    {8, 2, "THE LAST SHIPMENT",
     "No carts left for the Lighthouse. The knights who stayed behind are turning hollow one by one. Commander Aldric barred the courtyard doors with the final ember. Whoever reads this: bring fire to the cliff.",
     "- Scratched into timber beside an empty oil cask."},

    // Zone 3: Old Lighthouse
    {9, 3, "THE NIGHT THE LENS CRACKED",
     "The tide rose higher than the seawall without a wind. A pillar of cold mist struck the lantern room, and the great mirror shattered like ice. In one heartbeat, the coast vanished into endless night.",
     "- Lighthouse Keeper's Almanac, Final Entry."},
    {10, 3, "VOW OF THE WARDEN",
     "I feel the black salt creeping into my lungs and armor. Soon I will forget my own name. Let no weak spark pass this courtyard - only one who can endure my blade is worthy to relight Oakhaven.",
     "- Carved in deep steel by Ser Aldric, Warden of the Tide."},
    {11, 3, "BEFORE THE BEACON",
     "Here stands the final Shrine before the courtyard. Spend every coin of Gold you have bled for - temper your blade, bind your Iron Ward, and fill your flasks. Beyond the pillars waits the Warden.",
     "May your flame outlast the Nighttide."}}};
} // namespace

const LoreEntry &GetLoreEntry(int id)
{
    if (id < 0 || id >= static_cast<int>(LORE_ENTRY_COUNT))
        return LORE_ENTRIES[0];
    return LORE_ENTRIES[static_cast<size_t>(id)];
}

const LoreEntry &GetZoneLoreEntry(int zoneIndex, int localIndex)
{
    int clampedZone = (zoneIndex < 0) ? 0 : ((zoneIndex > 3) ? 3 : zoneIndex);
    int clampedLocal = (localIndex < 0) ? 0 : ((localIndex > 2) ? 2 : localIndex);
    return LORE_ENTRIES[static_cast<size_t>(clampedZone * 3 + clampedLocal)];
}

const ZoneStoryInfo &GetZoneStoryInfo(int zoneIndex)
{
    if (zoneIndex < 0 || zoneIndex >= static_cast<int>(ZONE_STORIES.size()))
        return ZONE_STORIES[0];
    return ZONE_STORIES[static_cast<size_t>(zoneIndex)];
}

const char *GetIntroParagraph(int index)
{
    if (index < 0 || index >= static_cast<int>(INTRO_LINES.size()))
        return "";
    return INTRO_LINES[static_cast<size_t>(index)];
}

int GetIntroParagraphCount()
{
    return static_cast<int>(INTRO_LINES.size());
}

KeeperDialogue GetKeeperDialogue(int highestZoneReached, bool bossDefeated, int ngPlusLevel)
{
    if (bossDefeated)
    {
        return {
            "MARROW, THE LAST ASH-KEEPER",
            "AFTER THE BEACON",
            "The sea-wind smells of salt instead of rot... You actually broke Ser Aldric's vigil and returned fire to Oakhaven's spire.",
            "Yet the black tide only sleeps beneath the cliff. Should you dare begin a deeper NG+ vigil, bring every ounce of tempered steel you have forged.",
            "Tip: Check [Tab] Codex for unread Lore Tablets or press [ESC] to save your legacy."};
    }
    if (ngPlusLevel > 0)
    {
        return {
            "MARROW, THE LAST ASH-KEEPER",
            "THE RECURRING NIGHTTIDE (NG+)",
            "Again the lighthouse lens fractures, and again you wake beside my lantern. The fallen rise fiercer in each cycle, yet they carry heavier purses of Gold.",
            "Trust your Quickstep [Q] and Parry [RMB] - raw armor alone will not save even a veteran Ash-Bearer here.",
            "Tip: Press [Q] or [L-Alt] to Quickstep through lethal strikes, and shatter Cursed Guard shields with your 3rd-hit Thrust or Ember Staff [2]."};
    }
    if (highestZoneReached >= 3)
    {
        return {
            "MARROW, THE LAST ASH-KEEPER",
            "AT THE LIGHTHOUSE GATES",
            "So you have reached the cliff at last. Ser Aldric was the finest knight Oakhaven ever knew - honor him by giving him a clean death.",
            "Spend every coin of Gold at the Shrine [C] before entering his courtyard. His second phase summons Shadow Wraiths out of the storm.",
            "Tip: Keep a Brazier lit or wield the Ember Staff [2] to melt his summoned Wraiths fast."};
    }
    if (highestZoneReached >= 2)
    {
        return {
            "MARROW, THE LAST ASH-KEEPER",
            "THE DEEP SHAFTS",
            "The Abandoned Mine still reeks of ember-oil and iron rust. Watch the floor grates down there - the miners' spike traps kill both pilgrim and dead alike.",
            "Break walls veined with golden cracks; the old foremen hid vaults of Gold behind thin masonry.",
            "Tip: Cursed Guards raise their shields mid-duel. Shatter their guard with a Thrust [3rd hit] or Fireball [2]."};
    }
    if (highestZoneReached >= 1)
    {
        return {
            "MARROW, THE LAST ASH-KEEPER",
            "BEYOND THE MIRE",
            "You crossed into the Mire Woods and lived to tell of it. Never trust an open fire when the sky weeps - rain drowns outdoor Braziers in seconds.",
            "Shadow Wraiths blink through the mist when left in the dark, but firelight pins them down and strips away their shroud.",
            "Tip: Lure Shadow Wraiths near a lit Brazier or burn them with the Ember Staff [2]."};
    }
    return {
        "MARROW, THE LAST ASH-KEEPER",
        "THE FIRST EMBER",
        "Ah... another Ash-Bearer wakes in the Sunken Crypt. Warm your hands by a lit Brazier, press [C] to open the Shrine of Ember, and trade Gold for stronger steel.",
        "Move with care. If you fall, all Gold you carry remains at your bloodstain - reclaim it before dying again, or the Nighttide claims it forever.",
        "Tip: [Q] Quickstep dodges attacks, [RMB] Parries swings, [Tab] opens your Journey Codex."};
}

const char *GetCurrentObjectiveText(int currentZone, int highestZoneReached, bool bossDefeated, int ngPlusLevel)
{
    (void)highestZoneReached;
    if (bossDefeated)
        return (ngPlusLevel > 0)
                   ? "Oakhaven endures another cycle. Explore freely or begin the next NG+ Vigil."
                   : "The Great Lighthouse burns anew. Explore remaining secrets or enter NG+ from Victory.";
    switch (currentZone)
    {
    case 0:
        return "Find the Brass Key in the Sunken Crypt, kindle a Brazier, and cross the Portal to Mire Woods.";
    case 1:
        return "Brave the rain-drenched Mire Woods, unlock the forest gate, and reach the Abandoned Mine.";
    case 2:
        return "Survive the Abandoned Mine's spike grates & Cursed Guards to ascend toward the Old Lighthouse.";
    case 3:
    default:
        return "Prepare at the final Shrine of Ember, enter the courtyard, and defeat Ser Aldric, Warden of the Tide.";
    }
}

char ComputePilgrimRank(int deaths, int loreFound, int secretsFound, int ngPlusLevel)
{
    int score = 0;
    if (deaths == 0)
        score += 45;
    else if (deaths <= 2)
        score += 32;
    else if (deaths <= 5)
        score += 18;
    else
        score += 6;

    score += (loreFound >= 10) ? 25 : (loreFound * 2);
    score += (secretsFound >= 3) ? 20 : (secretsFound * 6);
    score += (ngPlusLevel > 0) ? 15 : 0;

    if (score >= 80)
        return 'S';
    if (score >= 60)
        return 'A';
    if (score >= 40)
        return 'B';
    return 'C';
}
