#include "lore.h"
#include <array>

namespace
{
constexpr std::array<const char *, 3> INTRO_LINES = {{
    "Three winters ago, the Drowned Royal Armada betrayed Oakhaven Harbor. Under a black eclipse, Lord-Admiral Ser Aldric extinguished the Crown Beacon and bound the fortress beneath an abyssal curse — the Nighttide.",
    "Cast into the Sunken Bastion for treason, you wake beside a flickering royal candelabra with cold steel in hand. Pirate dead roam the flooded cells, Royal Guards stalk the halls, and cursed aristocrats hoard their blood-stained Doubloons.",
    "You are the Crownless Corsair. Plunder Gold from the fallen, defeat the Armada Guardians across the Royal Fortress dungeons, and ascend to the Molten Foundry to shatter the Grand Nighttide Anchor."}};

constexpr std::array<ZoneStoryInfo, 4> ZONE_STORIES = {{
    {"I.", "THE SUNKEN BASTION", "Flooded naval cells beneath the royal harbor, where betrayed corsairs were left to drown."},
    {"II.", "DROWNED ARISTOCRAT VAULTS", "Sunken noble catacombs and smuggler passages ruled by cursed inquisitors and royal steel."},
    {"III.", "THE ROYAL OSSUARY", "Imperial gold treasuries lined with ancient bone, shadow wraiths, and gilded traps."},
    {"IV.", "MOLTEN FLAGSHIP FOUNDRY", "The volcanic royal cannon-forge housing the Grand Nighttide Anchor."}}};

constexpr std::array<LoreEntry, LORE_ENTRY_COUNT> LORE_ENTRIES = {{
    // Zone 0: The Sunken Bastion
    {0, 0, "THE CORSAIR'S CODE",
     "Stand by any glowing royal candelabra to rest [B] or open the Corsair's Forge [C], trading plundered Gold for sharper blades, arcane power, and iron fortitude.",
     "Remember: should you fall, every Gold coin stays at your Bloodstain. Reclaim your purse before dying again, or the Nighttide claims it forever."},
    {1, 0, "MORION & ROYAL STEEL",
     "The Royal Cursed Guards still march in formation behind iron bucklers. Light slashes glance off their raised shields — shatter their guard with a 3rd-hit Thrust, a charged Cinder Cleave [Hold LMB], or a timed Parry [RMB] into Riposte.",
     "Watch for the Crimson flash of Crypt Brutes: Unblockable smashes must be evaded with Quickstep [Q]."},
    {2, 0, "ROYAL POWDER KEGS",
     "The harbor garrison stacked red-banded gunpowder barrels along these vaults. One sword strike or Fireball triggers a chain blast that incinerates entire boarding parties.",
     "Keep your distance when lighting the fuse — gunpowder respects neither pirate nor crown."},

    // Zone 1: Drowned Aristocrat Vaults
    {3, 1, "LEDGER OF THE DROWNED COURT",
     "When the crown treasury ran dry, the nobles struck a pact with the black sea. In exchange for eternal gold, they flooded the harbor vaults and sealed their own guests behind iron doors.",
     "- Royal Purser's Ledger, stained with seawater and crimson wax."},
    {4, 1, "THE INQUISITOR'S HEX",
     "Skull Wizards of the Drowned Armada weave cursed Dark Orbs from afar. Do not merely flee their bolts — raise your blade at the exact instant of impact [RMB] to Spell-Parry and hurl the blast straight back into their ribs.",
     "Inquisitor Salazar guards Tide Anchor II behind a volley of cursed fire."},
    {5, 1, "ADMIRAL'S WARRANT OF EXECUTION",
     "By decree of Lord-Admiral Ser Aldric: seize the Corsair Captain, lock the Ember Staff inside the lower bastion, and bind the three Tide Anchors so no rebel blade may breach the Molten Foundry.",
     "- Royal Seal of the Armada, cracked cleanly in half."},

    // Zone 2: The Royal Ossuary
    {6, 2, "VAULT OF STOLEN CROWNS",
     "Every doubloon torn from rival fleets was piled inside the Royal Ossuary. Hidden within secret walls and Phantom Night Chests lie five Ancient Relics — equip up to two in your Ledger [Tab] to reshape your fighting style.",
     "Fortune favors the boldest corsair under the Nighttide moon."},
    {7, 2, "MADAME BELLAMY'S LANTERN",
     "Shadow Wraiths drink the gloom of the Ossuary vaults, shrugging off cold steel and blinking behind careless blades. Drag them into candlelight or sear them with Ember Staff [2] and Cinder Cleave to strip away their veil.",
     "Fire unmasks every phantom of the drowned fleet."},
    {8, 2, "IRON TEETH OF THE TREASURY",
     "Royal wardens rigged iron spike grates across the vault corridors to impale thieves. Listen for the chain rattle — step clear when the grates gleam red, or shove your pursuers straight onto the spikes with Ember Nova [RMB].",
     "The treasury floor drinks noble and pirate blood alike."},

    // Zone 3: Molten Flagship Foundry
    {9, 3, "THE NIGHT THE FLEET BURNED",
     "To forge cursed cannons for his immortal armada, Lord-Admiral Aldric cracked open the volcanic seam beneath the fortress. Molten rivers swallowed the drydocks, turning the lower sanctum into a furnace of iron and ash.",
     "- Master Shipwright's Final Log, Molten Foundry."},
    {10, 3, "OATH OF THE DROWNED ADMIRAL",
     "The crown abandoned us to rot, so I crowned myself in black salt and fire. Let the Crownless Corsair climb from the bilge if they dare — only steel tempered in blood may take this flagship.",
     "- Etched in sea-steel by Lord-Admiral Ser Aldric."},
    {11, 3, "HEART OF THE NIGHTTIDE",
     "Spend every last Doubloon at the Forge [C], equip your sharpest Relics [Tab], and check your Cartographer's Map [M]. Fight through the Molten Foundry's garrison and shatter the Grand Nighttide Anchor.",
     "May your blade outlast the Nighttide."}}};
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
            "QUARTERMASTER MARROW",
            "CROWN OF THE DROWNED FLEET",
            "By the old flags... you shattered the Grand Nighttide Anchor and broke the Armada's curse. For the first time in three winters, the harbor air smells of clean salt.",
            "Yet cursed gold never stays quiet for long. If you've the nerve for a deadlier NG+ voyage, keep your forged blade and Relics close, Captain.",
            "Tip: Check [Tab] Corsair Ledger for Relics & Lore, or press [ESC] to save your voyage."};
    }
    if (ngPlusLevel > 0)
    {
        return {
            "QUARTERMASTER MARROW",
            "THE CURSED VOYAGE REPEATS (NG+)",
            "Back in the Sunken Bastion again, Captain? The Armada's dead hit harder in every tide-cycle, though their pockets jingle with far richer royal Doubloons.",
            "Lean on Quickstep [Q], Spell Parry [RMB], and your equipped Relics [Tab] — brute force alone won't carry you to the Foundry this time.",
            "Tip: Hold [LMB] to unleash Cinder Cleave through Royal Guard shields, and use [M] to chart the vaults."};
    }
    if (highestZoneReached >= 3)
    {
        return {
            "QUARTERMASTER MARROW",
            "GATES OF THE MOLTEN FOUNDRY",
            "So you've reached the Flagship Foundry at last. The Armada's elite garrison guards the Grand Nighttide Anchor inside the volcanic sanctum.",
            "Cut through the Royal Guards and Executioners, then shatter the Grand Anchor to lift the curse from Oakhaven Harbor.",
            "Tip: Spend all Gold at the Forge [C] and use Ember Nova [RMB on Staff] to blast foes into the lava!"};
    }
    if (highestZoneReached >= 2)
    {
        return {
            "QUARTERMASTER MARROW",
            "THE ROYAL OSSUARY",
            "The Royal Ossuary is thick with aristocrat gold, iron spike grates, and Madame Bellamy's phantom crew. Keep your wits sharp in those shadowed halls.",
            "Watch for red-banded powder kegs near enemy packs — one slash or Fireball will clear half a vault in a heartbeat.",
            "Tip: Press [M] anytime to check your Cartographer's Map for Tide Anchors, Locked Doors, and Guardians."};
    }
    if (highestZoneReached >= 1)
    {
        return {
            "QUARTERMASTER MARROW",
            "THE ARISTOCRAT VAULTS",
            "Made it past Captain Blackwake and into the Drowned Aristocrat Vaults, eh? Mind the Skull Wizards down there — Inquisitor Salazar's crew loves pelting corsairs from range.",
            "Time a Parry [RMB] right as a Dark Orb hits your blade and you'll send it screaming straight back at the bastard who cast it.",
            "Tip: Open [Tab] to equip the Relics you've claimed from Mini-Bosses and Secret Chests!"};
    }
    return {
        "QUARTERMASTER MARROW",
        "MUTINY IN THE BASTION",
        "Easy now, Captain... they threw you in the Sunken Bastion to rot, yet the ember kept you breathing. Stand by any candelabra to rest [B] or spend plundered Gold at the Forge [C].",
        "Claim the Sacred Ember Staff deeper in these cells, break Captain Blackwake's grip on Tide Anchor I, and never let the Nighttide swallow your dropped Gold.",
        "Tip: [Hold LMB] Cinder Cleave  |  [RMB] Parry & Spell Reflect  |  [Q] Quickstep  |  [M] Full Map"};
}

const char *GetCurrentObjectiveText(int currentZone, int highestZoneReached, bool bossDefeated, int ngPlusLevel)
{
    (void)highestZoneReached;
    if (bossDefeated)
        return (ngPlusLevel > 0)
                   ? "The Drowned Armada bows to the Crownless Corsair. Explore freely or begin the next NG+ Voyage."
                   : "The Grand Nighttide Anchor is shattered. Plunder remaining secrets & Relics, or launch NG+ from Victory.";
    switch (currentZone)
    {
    case 0:
        return "Claim the Ember Staff, defeat Captain Blackwake to shatter Tide Anchor I, and breach the Sunken Bastion.";
    case 1:
        return "Cross the Drowned Aristocrat Vaults, defeat Inquisitor Salazar, and shatter Tide Anchor II.";
    case 2:
        return "Plunder the Royal Ossuary, defeat Madame Bellamy to shatter Tide Anchor III, and unlock the Foundry.";
    case 3:
    default:
        return "Forge your steel at the final candelabra, breach the Molten Foundry, and shatter the Grand Nighttide Anchor.";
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
