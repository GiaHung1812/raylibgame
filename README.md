# REQUIEM: Crown of the Drowned Armada

> *"No crown endures beneath the tide. Requiescat in pace."*

A first-person 3D **Dark Pirate × Royal Gothic** dungeon-crawling Action RPG inspired by the **Ezio Trilogy** (*Assassin's Creed II · Brotherhood · Revelations*), *Black Flag*, and *Bloodborne / Dark Souls* — built in **C++17** and **Raylib 5.5**, featuring full-block 3D gothic dungeon architecture, custom GLSL shaders, 4-direction 5×6 sprite enemies, visceral parry/riposte combat, and **88 automated unit tests**.

---

## Key Features

### 4 Handcrafted Full-Block 3D Dungeons
Built on a strict `2.0m × 4.5m × 2.0m` full-block grid with seamless 512×512 gothic stone masonry, uniform flagstone floors, swinging 3D hinged doors, and 100% BFS-verified progression:
- **Act I — The Sunken Bastion**: Flooded naval prison with a spacious `24m × 22m` Spawn Sanctuary housing the *Sacred Ember Staff* altar, locked armory, and Conclave Guardian **Captain Blackwake** guarding Tide Anchor I.
- **Act II — Drowned Aristocrat Vaults**: Symmetrical gothic nave, iron spike traps, Skull Wizards, locked north crypt, and **Inquisitor Salazar** guarding Tide Anchor II.
- **Act III — The Royal Ossuary**: Cursed imperial vaults, Shadow Wraiths, twin pillared rotundas, and **Madame Bellamy** guarding Tide Anchor III.
- **Act IV — Molten Flagship Foundry**: Volcanic cannon-foundry spanning molten lava channels leading to the inner sanctum's **Grand Nighttide Anchor**.

### Swashbuckler × Souls-Like Combat & Progression
- **2 Story-Driven Weapons**:
  - `[1]` **Corsair's Longsword** — 3-hit melee combo (`Slash → Backhand → Guard-Breaking Thrust`), charged **Heavy Cleave** (`Hold LMB`), and timed **Parry / Spell Reflect** (`RMB`).
  - `[2]` **Sacred Ember Staff** — Arcane Fireball bolts (`LMB`) and **Ember Nova** shockwave (`RMB`).
- **Gold vs Crimson Telegraphs**: Gold strikes can be parried (`RMB`) for a `2×` Riposte counter; Crimson heavy strikes are unblockable and must be evaded with **Quickstep Dodge** (`Q` / `L-Alt`).
- **6 Enemy Archetypes + 3 Named Conclave Guardians**: Pirate Skeleton, Bilge Goblin, Shadow Wraith, Royal Cursed Guard, Skull Wizard, and Armada Executioner — rendered with 4-direction 5×6 sprite sheets, species-specific hit bursts, and clean hit-recoil animations.
- **5 Ancient Relics & 12 Codex Pages (`[Tab]`)**: Hunt Relics from Guardians and secret chests (equip up to 2 simultaneously) and assemble the Brotherhood's 12 Lore Codex entries.
- **Corsair's Forge (`[C]`) & Bloodstain Economy**: Spend plundered Doubloons beside any lit candelabra to upgrade blade, staff, armor, and flasks. On death, dropped Gold stays at your Bloodstain for one recovery attempt.
- **Persistent Save V7 & NG+ Voyages**: Save anytime from the Pause Menu or checkpoints (`REQUIEM_SAVE_V7`, backward-compatible with earlier saves) and carry upgrades/Relics into deadlier NG+ runs.

### Visuals, Audio & UI
- **Custom GLSL Shaders**: Real-time dynamic point lighting, contact shadows, lava glow, stationary 3D portals, and 3 live shader presets (`[F8]`): *Hybrid Glow + PS1 Dither*, *Modern Glow*, and *Heavy PS1 Retro*.
- **Full Cartographer's Map (`[M]`)** & Fog-of-War Minimap tracking explored rooms, locked doors, chests, portals, Tide Anchors, and Guardians.
- **Unified Gothic Main Menu & `[ESC]` Pause Menu**: Mouse + keyboard navigation with draggable sensitivity/volume sliders, visual style toggle, fullscreen toggle, dungeon blueprint previews, and a minimal `Loading...` transition screen.
- **3D Spatialized Audio**: Context-matched dungeon SFX (`slice`, `clink`, `pirateDeath`, `explosion`, `locked_door`, `page_turn`) with procedural DSP fallbacks and zone-reactive ambient soundscapes.

---

## Controls

| Key / Input | Action |
| :--- | :--- |
| `W / A / S / D` | Move & push puzzle crates |
| `Shift` / `Space` | Sprint / Jump |
| `Q` or `Left Alt` | Quickstep Dodge (i-frames vs Crimson unblockables) |
| `LMB` / `Hold LMB` | 3-Hit Combo / Charged Heavy Cleave (Sword) · Fireball (Staff) |
| `RMB` | Block, Parry & Spell-Reflect (Sword) · Ember Nova (Staff) |
| `1` / `2` | Switch Corsair's Longsword / Sacred Ember Staff |
| `E` | Open Doors & Chests / Inspect Codex / Enter Portal / Claim Staff |
| `H` / `J` | Drink Crimson Rum (+HP) / Mana Vial (+MP) |
| `B` / `C` | Rest & Set Checkpoint / Open Corsair's Forge (near candelabra) |
| `M` | Toggle Full Cartographer's Map |
| `Tab` | Open Corsair's Ledger (Relics & Discovered Codex Pages) |
| `F8` | Cycle Visual Shader Style (Hybrid / Modern / PS1 Retro) |
| `ESC` | Open / Close Pause Menu |

---

## Ezio Creed Expansion Roadmap (v7.1 → v7.2)

- [ ] **Eagle Vision (`[V]`) & Stealth Backstab (`[Ctrl]`):** Assassin vision shader highlighting enemies (crimson), secret chests/Tide Anchors (gold), and locked gates/keys (cyan), paired with crouched `3.0×` Hidden Blade backstab assassinations.
- [ ] **Requiem Killstreak Chain & Smoke Bomb (`[G]`):** Riposte finishers trigger *"REQUIESCAT IN PACE"* and open a `2.2s` chained execution window, plus tactical Smoke Bombs blinding enemies for `3.5s`.
- [ ] **Master Assassin Seal & Conclave Confessions:** Collecting all 12/12 Codex Pages unlocks permanent Riposte/Backstab bonuses, plus short *White Room* last words when vanquishing each Conclave Guardian.

---

## Build & Run (Windows / w64devkit + Raylib)

### Prerequisites
- **Raylib 5.5** with **w64devkit** (`mingw32-make`, `g++` C++17) installed at `C:/raylib/`.

### Compile & Run Unit Tests
```powershell
# Build main.exe and run the 88 core unit tests (-Wall -Wextra, 0 warnings)
C:/raylib/w64devkit/bin/mingw32-make.exe all test

# Launch REQUIEM
.\main.exe
```

---

## Project Structure

```text
MyGame/
├── src/                  # C++17 game engine & gameplay modules
│   ├── main.cpp          # Entry point, window lifecycle, main loop
│   ├── game.h/.cpp       # Core state machine, combat loop, progression
│   ├── world.h/.cpp      # Full-block 3D dungeon builder, doors, traps, rendering
│   ├── enemy.h/.cpp      # AI, BFS pathfinding, 4-dir billboard rendering, Guardians
│   ├── weapon.h/.cpp     # First-person sword & staff animation and hit timing
│   ├── player.h/.cpp     # Movement, stamina, Quickstep, Relics, inventory
│   ├── projectile.h/.cpp # Fireballs, Dark Orbs, Spell-Parry reflection
│   ├── lighting.h/.cpp   # GLSL shader pipeline & dynamic point lights
│   ├── postfx.h/.cpp     # Bloom & PS1 dithering post-processing
│   ├── atmosphere.h/.cpp # Day/Nighttide clock, weather, atmospheric motes
│   ├── audio.h/.cpp      # Spatialized 3D SFX, ambient tracks, procedural DSP
│   ├── crafting.h/.cpp   # Corsair's Forge upgrade tiers
│   ├── lore.h/.cpp       # Narrative intro, 12 Codex entries, Act objectives
│   ├── save.h/.cpp       # Persistent REQUIEM_SAVE_V7 serializer
│   └── ui.h/.cpp         # HUD, Minimap, [M] Map, Main Menu, Pause Menu, Loading
├── tests/
│   └── test_core.cpp     # 88 automated unit tests (collisions, BFS, player, crafting, lore)
├── assets/
│   ├── maps/             # 4 handcrafted full-block dungeon blueprints (marooned_d1..d4.png)
│   ├── models/           # 3D .glb dungeon floor tiles, doors, and props
│   ├── shaders/          # Custom GLSL vertex/fragment shaders
│   ├── sprites/          # 4-direction 5x6 enemy sprite sheets & portal sheet
│   ├── textures/         # Seamless 512x512 masonry, ceiling, door & decal textures
│   ├── audio/ & sfx/     # Ambient tracks & context-matched combat/dungeon SFX
│   └── fonts/            # Gothic UI font (theme.ttf)
├── CREDITS.md            # Asset attributions & licenses
└── Makefile              # Build & unit test targets
```

---

## Credits & License
See [CREDITS.md](file:///d:/Raylib%20Game%20C%2B%2B/MyGame/CREDITS.md) for third-party asset attributions (MIT License assets integrated from *Marooned*, *Kingthings Petrock* font, and Raylib 5.5).
