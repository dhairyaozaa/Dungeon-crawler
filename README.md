# Dungeon Frontline
" .exe in cmake-build-x folders "
A fast-paced retro-inspired FPS dungeon crawler built in modern C++ with SFML.

Dungeon Frontline combines classic raycasting visuals with wave-based survival gameplay, procedural dungeon generation, upgrade drafting, and intense enemy AI — all rendered in a custom software-style renderer.

---

## Features

- Retro raycasted 3D renderer
- Procedural dungeon generation
- Multiple player classes
- 4 weapon archetypes
- Wave-based enemy survival
- Dynamic enemy AI
- Boss waves
- Upgrade + synergy system
- Pixel-art HUD and bitmap text renderer
- Death decals and muzzle flash effects
- Minimap system
- Pure C++17 + SFML

---

## Tech Stack

- **Language:** C++17
- **Graphics:** SFML 3.0.2
- **Build System:** CMake
- **Rendering:** Custom raycasting renderer
- **Architecture:** Component-style gameplay systems

---

## Gameplay

Choose between multiple combat classes:

- Vanguard
- Ranger
- Sharpshooter
- Breacher

Survive escalating enemy waves while upgrading your build through randomized upgrade drafts.

Enemy types include:

- Grunts
- Sprinters
- Brutes
- Juggernauts (Bosses)

Each wave increases difficulty, spawn intensity, and combat pressure.

---

## Systems Implemented

### Rendering Engine
- Raycasting walls
- Billboard enemy sprites
- Dynamic decals
- Distance-based shading
- Animated weapon overlays
- Depth buffering

### AI System
- Melee + ranged enemy logic
- Dynamic spawn selection
- Proximity pressure spawning
- Pathfinding using distance fields
- Collision avoidance

### Combat
- Hitscan weapons
- Critical hits
- Reload system
- Weapon spread
- Piercing shots
- Status effects

### Progression
- XP + leveling
- Upgrade drafting
- Weapon synergies
- Scaling enemy difficulty

---

## Build Instructions

### Requirements

- CMake 3.28+
- C++17 Compiler
- SFML 3.0.2

### Clone

```bash
git clone <your-repo-url>
cd dungeon-frontline
```

### Build

```bash
mkdir build
cd build
cmake ..
cmake --build .
```

### Run

```bash
./prj1
```

---

## Controls

| Key | Action |
|---|---|
| WASD | Movement |
| Mouse | Aim |
| Left Click | Fire |
| Space | Fire |
| R | Reload |
| M | Toggle Minimap |
| 1-4 | Switch Weapons |
| Enter | Confirm / Start |

---

## Project Structure

```txt
Game.cpp          -> Core gameplay loop
Renderer.cpp      -> Raycasting renderer
EnemyAI.cpp       -> Enemy behavior + spawning
HUD.cpp           -> HUD + minimap rendering
BitmapText.cpp    -> Pixel bitmap font renderer
main.cpp          -> Entry point
```

---

## Highlights

- Custom bitmap font renderer instead of using traditional font assets
- Procedural dungeon generation with combat-focused layouts
- Intense enemy pressure system that guarantees nearby combat engagement
- Fully self-contained retro FPS architecture

---

## Future Improvements

- Audio system
- Multiplayer support
- More weapons and enemy types
- Save/load system
- Particle effects
- Advanced pathfinding
- Settings menu

---

## License

MIT License

Built with modern C++ and a lot of caffeine.
