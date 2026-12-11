# NIGHTTIDE: Crown of the Drowned Armada

A first-person 3D **Dark Pirate × Royal Gothic** dungeon-crawling Action RPG built in **C++17** and **Raylib**, featuring full-block 3D dungeon architecture, custom GLSL lighting and post-processing shaders, 4-direction sprite enemies, Souls-like melee/parry combat, and 88 automated core unit tests.

---

## Key Features

### 4 Handcrafted Full-Block 3D Dungeons
- **Act I — The Sunken Bastion**: Flooded naval prison cells, wide Sanctuary Spawn Hall with the *Sacred Ember Staff* altar, locked armory, and *Captain Blackwake* guarding Tide Anchor I.
- **Act II — Drowned Aristocrat Vaults**: Symmetrical gothic nave, iron spike traps, Skull Wizards, locked north crypt, and *Inquisitor Salazar* guarding Tide Anchor II.
- **Act III — The Royal Ossuary**: Cursed imperial vaults, Shadow Wraiths, twin pillared rotundas, and *Madame Bellamy* guarding Tide Anchor III.
- **Act IV — Molten Flagship Foundry**: Volcanic cannon-foundry spanning molten lava channels leading to the inner sanctum's **Grand Nighttide Anchor**.

### Visceral Souls-Like Combat & Progression
- **2 Story-Driven Weapons**:
  - `[1]` **Corsair's Longsword** — 3-hit melee combo (`Slash → Backhand → Guard-Breaking Thrust`), charged **Heavy Cleave** (`Hold LMB`), and timed **Parry / Spell Reflect** (`RMB`).
  - `[2]` **Sacred Ember Staff** — Fireball bolts (`LMB`) and **Ember Nova** shockwave (`RMB`).
- **Gold vs Crimson Telegraphs**: Gold flashes can be parried (`RMB`) for a `2×` Riposte window; Crimson heavy strikes are unblockable and must be evaded with **Quickstep Dodge** (`Q` / `L-Alt`).
- **6 Enemy Archetypes + 3 Named Mini-Boss Guardians**: Pirate Skeleton, Bilge Goblin, Shadow Wraith, Royal Cursed Guard, Skull Wizard, and Armada Executioner — rendered with 4-direction 5×6 sprite sheets and species-specific hit particles.
- **5 Ancient Relics (`[Tab]`)**: Claim Relics from Guardians and secret chests, and equip up to 2 simultaneously to customize your playstyle.
- **Corsair's Forge (`[C]`) & Bloodstain Economy**: Spend plundered Gold beside any lit royal candelabra to upgrade blade, staff, armor, and flasks. On death, dropped Gold remains at your Bloodstain for one recovery attempt.
- **Persistent Save System & NG+ Voyages**: Save anytime from the Pause Menu or checkpoints and carry upgrades/Relics into deadlier NG+ loops.

### Visuals, Audio & UI
- **Custom GLSL Shaders**: Real-time point lighting, dynamic shadows, lava glow, animated stationary portals, and 3 live visual presets (`[F8]`): *Hybrid Glow + PS1 Dither*, *Modern Glow*, and *Heavy PS1 Retro*.
- **Full Cartographer's Map (`[M]`)** & Fog-of-War Minimap tracking explored rooms, locked doors, chests, portals, Tide Anchors, and Guardians.
- **Interactive Gothic Menus**: Mouse + keyboard Main Menu and matching `[ESC]` Pause Menu with draggable sensitivity/volume sliders, visual style toggle, fullscreen toggle, and minimal `Loading...` transitions.
- **3D Spatialized Audio**: Authentic dungeon SFX with procedural DSP fallbacks and zone-reactive ambient soundscapes.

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
| `E` | Open Doors & Chests / Inspect Lore / Enter Portal / Claim Staff |
| `H` / `J` | Drink Crimson Rum (+HP) / Mana Vial (+MP) |
| `B` / `C` | Rest & Set Checkpoint / Open Corsair's Forge (near candelabra) |
| `M` | Toggle Full Cartographer's Map |
| `Tab` | Open Corsair's Ledger (Relics & Discovered Lore) |
| `F8` | Cycle Visual Shader Style (Hybrid / Modern / PS1 Retro) |
| `ESC` | Open / Close Pause Menu |

---

## Build & Run (Windows / w64devkit + Raylib)

### Prerequisites
- **Raylib 5.5** with **w64devkit** (`mingw32-make`, `g++` C++17) installed at `C:/raylib/`.

### Compile & Run Unit Tests
```powershell
# Build main.exe and run the 88 core unit tests (-Wall -Wextra, 0 warnings)
C:/raylib/w64devkit/bin/mingw32-make.exe all test

# Launch the game
.\main.exe
```

---

## Project Structure

```text
MyGame/
├── src/                # C++17 game engine & gameplay modules
│   ├── main.cpp        # Entry point, window lifecycle, main loop
│   ├── game.h/.cpp     # Core state machine, combat loop, progression
│   ├── world.h/.cpp    # Full-block 3D dungeon builder, doors, traps, rendering
│   ├── enemy.h/.cpp    # AI, BFS pathfinding, 4-dir billboard rendering, Guardians
│   ├── weapon.h/.cpp   # First-person sword & staff animation and hit timing
│   ├── player.h/.cpp   # Movement, stamina, Quickstep, Relics, inventory
│   ├── projectile.h/.cpp # Fireballs, Dark Orbs, Spell-Parry reflection
│   ├── lighting.h/.cpp # GLSL shader pipeline & dynamic point lights
│   ├── postfx.h/.cpp   # Bloom & PS1 dithering post-processing
│   ├── atmosphere.h/.cpp # Day/Nighttide clock, weather, atmospheric motes
│   ├── audio.h/.cpp    # Spatialized 3D SFX, ambient tracks, procedural DSP
│   ├── crafting.h/.cpp # Corsair's Forge upgrade tiers
│   ├── lore.h/.cpp     # Narrative intro, 12 Lore tablets, Act objectives
│   ├── save.h/.cpp     # Persistent V7 savegame serializer
│   └── ui.h/.cpp       # HUD, Minimap, [M] Map, Main Menu, Pause Menu, Loading
├── tests/
│   └── test_core.cpp   # 88 automated unit tests (collisions, BFS, player, crafting, lore)
├── assets/
│   ├── maps/           # 4 handcrafted dungeon blueprints (marooned_d1..d4.png)
│   ├── models/         # 3D .glb dungeon floor tiles, doors, and props
│   ├── shaders/        # Custom GLSL vertex/fragment shaders
│   ├── sprites/        # 4-direction 5x6 enemy sprite sheets & portal sheet
│   ├── textures/       # Seamless 512x512 masonry, ceiling, door & decal textures
│   ├── audio/ & sfx/   # Ambient tracks & combat/environment sound effects
│   └── fonts/          # Gothic UI font (theme.ttf)
├── CREDITS.md          # Asset attributions & licenses
└── Makefile            # Build & unit test targets
```

---

## Credits & License
See [CREDITS.md](CREDITS.md) for third-party asset attributions (MIT License assets integrated from *Marooned*, *Kingthings Petrock* font, and Raylib 5.5).
