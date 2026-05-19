#include "Game.h"

#include <SFML/Window/Event.hpp>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <deque>
#include <optional>
#include <sstream>

namespace {
constexpr float kPi = 3.14159265358979323846f;

float clampf(float value, float low, float high)
{
    return std::max(low, std::min(high, value));
}

float length(const sf::Vector2f& v)
{
    return std::sqrt(v.x * v.x + v.y * v.y);
}

sf::Vector2f normalized(const sf::Vector2f& v)
{
    const float len = length(v);
    if (len <= 0.0001f) return {0.f, 0.f};
    return {v.x / len, v.y / len};
}

float wrapAngle(float angle)
{
    while (angle < -kPi) angle += 2.f * kPi;
    while (angle > kPi) angle -= 2.f * kPi;
    return angle;
}

float degToRad(float degrees)
{
    return degrees * (kPi / 180.f);
}

float lerp(float a, float b, float t)
{
    return a + (b - a) * t;
}

sf::Color blend(const sf::Color& a, const sf::Color& b, float t)
{
    t = clampf(t, 0.f, 1.f);
    return sf::Color(
        static_cast<std::uint8_t>(lerp(static_cast<float>(a.r), static_cast<float>(b.r), t)),
        static_cast<std::uint8_t>(lerp(static_cast<float>(a.g), static_cast<float>(b.g), t)),
        static_cast<std::uint8_t>(lerp(static_cast<float>(a.b), static_cast<float>(b.b), t)),
        static_cast<std::uint8_t>(lerp(static_cast<float>(a.a), static_cast<float>(b.a), t)));
}

float randFloat(std::mt19937& rng, float low, float high)
{
    std::uniform_real_distribution<float> dist(low, high);
    return dist(rng);
}

int randInt(std::mt19937& rng, int low, int high)
{
    std::uniform_int_distribution<int> dist(low, high);
    return dist(rng);
}

sf::Color weaponColor(WeaponClass weaponClass)
{
    switch (weaponClass) {
    case WeaponClass::Melee: return sf::Color(235, 214, 140);
    case WeaponClass::Assault: return sf::Color(140, 220, 250);
    case WeaponClass::Sniper: return sf::Color(190, 160, 255);
    case WeaponClass::Shotgun: return sf::Color(255, 170, 120);
    default: return sf::Color::White;
    }
}
} // namespace

sf::Vector2i Room::center() const { return {x + width / 2, y + height / 2}; }

bool Room::intersects(const Room& other, int padding) const
{
    return !(x + width + padding <= other.x || other.x + other.width + padding <= x ||
             y + height + padding <= other.y || other.y + other.height + padding <= y);
}

Game::Game()
    : window_(sf::VideoMode({static_cast<unsigned>(kWindowWidth), static_cast<unsigned>(kWindowHeight)}),
              "Dungeon Frontline", sf::Style::Titlebar | sf::Style::Close)
    , worldSprite_(worldTexture_.getTexture())
    , rng_(std::random_device{}())
{
    window_.setMouseCursorVisible(false);
    window_.setKeyRepeatEnabled(false);
    window_.setVerticalSyncEnabled(true);

    // Enemy sprites
    enemyMeleeTex_.loadFromFile("assets/melee/m1.png");
    enemyRangedTex_.loadFromFile("assets/longrange/lr1.png");
    enemyBossTex_.loadFromFile("assets/boss/boss1.png");
    enemySprite_.emplace(enemyMeleeTex_);

    // Death decal textures  – fallback gracefully if files missing
    decalMeleeTex_.loadFromFile("assets/decals/death_melee.png");
    decalRangedTex_.loadFromFile("assets/decals/death_ranged.png");
    decalBossTex_.loadFromFile("assets/decals/death_boss.png");

    // Gun / muzzle flash textures
    gunMeleeTex_.loadFromFile("assets/guns/gun_melee.png");
    gunAssaultTex_.loadFromFile("assets/guns/gun_assault.png");
    gunSniperTex_.loadFromFile("assets/guns/gun_sniper.png");
    gunShotgunTex_.loadFromFile("assets/guns/gun_shotgun.png");
    muzzleFlashTex_.loadFromFile("assets/guns/muzzle_flash.png");

    const bool ok = worldTexture_.resize({static_cast<unsigned>(kRenderWidth), static_cast<unsigned>(kRenderHeight)});
    (void)ok;

    worldSprite_.setTexture(worldTexture_.getTexture(), true);
    worldSprite_.setScale({static_cast<float>(kWindowWidth) / static_cast<float>(kRenderWidth),
                           static_cast<float>(kWindowHeight) / static_cast<float>(kRenderHeight)});

    map_.assign(kMapWidth * kMapHeight, 1);
    distanceField_.assign(kMapWidth * kMapHeight, 9999);
    depthBuffer_.assign(kRenderWidth, 0.f);

    initializeWeapons();
    initializeUpgrades();
    scene_ = SceneState::MainMenu;
    statusMessage_.clear();
    statusMessageTimer_ = 0.f;
}

void Game::run()
{
    sf::Clock clock;
    float accumulator = 0.f;
    constexpr float fixedDt = 1.f / 120.f;

    while (window_.isOpen()) {
        processEvents();

        const float dt = clock.restart().asSeconds();
        accumulator += std::min(dt, 0.1f);

        while (accumulator >= fixedDt) {
            update(fixedDt);
            accumulator -= fixedDt;
        }

        render();
    }
}

void Game::processEvents()
{
    while (auto ev = window_.pollEvent()) {
        if (ev->is<sf::Event::Closed>()) {
            window_.close();
            continue;
        }

        if (const auto* key = ev->getIf<sf::Event::KeyPressed>()) {
            if (key->code == sf::Keyboard::Key::Escape) {
                window_.close();
                continue;
            }

            if (scene_ == SceneState::MainMenu) {
                if (key->code == sf::Keyboard::Key::Up || key->code == sf::Keyboard::Key::W) {
                    menuSelection_ = (menuSelection_ + 4) % 5;
                }
                if (key->code == sf::Keyboard::Key::Down || key->code == sf::Keyboard::Key::S) {
                    menuSelection_ = (menuSelection_ + 1) % 5;
                }

                if (key->code == sf::Keyboard::Key::Num1) selectedClass_ = PlayerClass::Vanguard;
                if (key->code == sf::Keyboard::Key::Num2) selectedClass_ = PlayerClass::Ranger;
                if (key->code == sf::Keyboard::Key::Num3) selectedClass_ = PlayerClass::Sharpshooter;
                if (key->code == sf::Keyboard::Key::Num4) selectedClass_ = PlayerClass::Breacher;

                if (key->code == sf::Keyboard::Key::Enter || key->code == sf::Keyboard::Key::Space) {
                    if (menuSelection_ >= 0 && menuSelection_ <= 3) {
                        selectedClass_ = static_cast<PlayerClass>(menuSelection_);
                    } else {
                        startNewRun();
                        applyClass(selectedClass_);
                        scene_ = SceneState::Combat;
                    }
                }
                continue;
            }

            if (scene_ == SceneState::Combat) {
                if (key->code == sf::Keyboard::Key::M) {
                    showMiniMap_ = !showMiniMap_;
                }
                if (key->code == sf::Keyboard::Key::R) {
                    startReload(player_.activeWeapon);
                }

                if (key->code == sf::Keyboard::Key::Num1) { player_.activeWeapon = 0; weaponFlashTimer_ = 0.25f; }
                if (key->code == sf::Keyboard::Key::Num2) { player_.activeWeapon = 1; weaponFlashTimer_ = 0.25f; }
                if (key->code == sf::Keyboard::Key::Num3) { player_.activeWeapon = 2; weaponFlashTimer_ = 0.25f; }
                if (key->code == sf::Keyboard::Key::Num4) { player_.activeWeapon = 3; weaponFlashTimer_ = 0.25f; }
            }

            if (scene_ == SceneState::UpgradeDraft) {
                if (key->code == sf::Keyboard::Key::Num1 && offeredUpgrades_.size() >= 1) {
                    applyUpgrade(offeredUpgrades_[0]);
                    scene_ = SceneState::Combat;
                } else if (key->code == sf::Keyboard::Key::Num2 && offeredUpgrades_.size() >= 2) {
                    applyUpgrade(offeredUpgrades_[1]);
                    scene_ = SceneState::Combat;
                } else if (key->code == sf::Keyboard::Key::Num3 && offeredUpgrades_.size() >= 3) {
                    applyUpgrade(offeredUpgrades_[2]);
                    scene_ = SceneState::Combat;
                }
            }

            if ((scene_ == SceneState::Victory || scene_ == SceneState::Defeat) && key->code == sf::Keyboard::Key::Enter) {
                scene_ = SceneState::MainMenu;
            }
        }
    }

    const sf::Vector2i center {static_cast<int>(window_.getSize().x / 2), static_cast<int>(window_.getSize().y / 2)};
    const sf::Vector2i mouse = sf::Mouse::getPosition(window_);
    const sf::Vector2i delta = mouse - center;

    if (scene_ == SceneState::Combat) {
        player_.angle = wrapAngle(player_.angle + static_cast<float>(delta.x) * 0.0024f);
        player_.pitch -= static_cast<float>(delta.y) * 0.0020f;
        player_.pitch = clampf(player_.pitch, -0.9f, 0.9f);
    }

    sf::Mouse::setPosition(center, window_);
}


void Game::update(float dt)
{
    statusMessageTimer_ = std::max(0.f, statusMessageTimer_ - dt);
    weaponFlashTimer_ = std::max(0.f, weaponFlashTimer_ - dt);
    hitMarkerTimer_ = std::max(0.f, hitMarkerTimer_ - dt);
    damageFlashTimer_ = std::max(0.f, damageFlashTimer_ - dt);
    berserkTimer_ = std::max(0.f, berserkTimer_ - dt);
    waveBannerTimer_ = std::max(0.f, waveBannerTimer_ - dt);

    // Gun animation timers
    gunRecoilTimer_ = std::max(0.f, gunRecoilTimer_ - dt);
    muzzleFlashTimer_ = std::max(0.f, muzzleFlashTimer_ - dt);

    // Idle sway — gunSwayTime_ is a member so it accumulates correctly across frames
    gunSwayTime_ += dt;
    gunSwayX_ = std::sin(gunSwayTime_ * 0.7f) * 1.5f;
    gunSwayY_ = std::cos(gunSwayTime_ * 0.5f) * 1.0f;

    // Fade decals slowly
    for (auto& d : decals_) {
        d.alpha -= dt * 0.04f; // very slow fade — ~25 seconds to disappear
    }
    decals_.erase(std::remove_if(decals_.begin(), decals_.end(),
        [](const Decal& d) { return d.alpha <= 0.f; }), decals_.end());

    if (scene_ == SceneState::Combat) updateGameplay(dt);
}

void Game::updateGameplay(float dt)
{
    updatePlayer(dt);
    updateEnemies(dt);

    // Maintain nearby pressure around player — ensure at least 2-3 enemies close by
    if (waveActive_) {
        int nearbyEnemies = 0;
        for (const auto& e : enemies_) {
            if (!e.alive) continue;
            const float dx = e.position.x - player_.position.x;
            const float dy = e.position.y - player_.position.y;
            if (std::sqrt(dx * dx + dy * dy) <= 10.f) ++nearbyEnemies;
        }

        proximitySpawnTimer_ = std::max(0.f, proximitySpawnTimer_ - dt);

        // Spawn a small burst whenever below threshold and cooldown has elapsed
        if (nearbyEnemies < 3 && proximitySpawnTimer_ <= 0.f && !spawnPoints_.empty()) {
            proximitySpawnTimer_ = 1.2f; // wait before next burst

            const int toSpawn = 3 - nearbyEnemies; // fill up to 3 nearby
            for (int s = 0; s < toSpawn; ++s) {

                // --- Inline spawn-point selection (prefer 4-9 tiles from player) ---
                struct Cand { float d {}; sf::Vector2f p; };
                std::vector<Cand> ring, all;
                for (const auto& sp : spawnPoints_) {
                    const float dx = sp.x - player_.position.x;
                    const float dy = sp.y - player_.position.y;
                    const float d  = std::sqrt(dx * dx + dy * dy);
                    if (d >= 4.f && d <= 9.f) ring.push_back({d, sp});
                    all.push_back({d, sp});
                }

                sf::Vector2f chosenPos = player_.position + sf::Vector2f{3.f, 0.f};
                if (!ring.empty()) {
                    std::sort(ring.begin(), ring.end(), [](auto& a, auto& b){ return a.d < b.d; });
                    const int take = static_cast<int>(std::min<std::size_t>(8, ring.size()));
                    std::uniform_int_distribution<int> pick(0, take - 1);
                    chosenPos = ring[static_cast<std::size_t>(pick(rng_))].p;
                } else if (!all.empty()) {
                    std::sort(all.begin(), all.end(), [](auto& a, auto& b){ return a.d < b.d; });
                    const int take = static_cast<int>(std::min<std::size_t>(6, all.size()));
                    std::uniform_int_distribution<int> pick(0, take - 1);
                    chosenPos = all[static_cast<std::size_t>(pick(rng_))].p;
                }

                // Slight random jitter to prevent stacking
                chosenPos.x += randFloat(rng_, -0.8f, 0.8f);
                chosenPos.y += randFloat(rng_, -0.8f, 0.8f);

                EnemyState e;
                e.type = (randInt(rng_, 0, 4) == 0) ? EnemyType::Sprinter : EnemyType::Grunt;
                e.alive  = true;
                e.boss   = false;
                e.radius = 0.28f;
                e.scale  = (e.type == EnemyType::Sprinter) ? 0.9f : 1.f;
                e.health = e.maxHealth = 30.f + static_cast<float>(currentWave_) * 4.f;
                e.speed  = (e.type == EnemyType::Sprinter)
                               ? 1.9f + static_cast<float>(currentWave_) * 0.03f
                               : 1.4f + static_cast<float>(currentWave_) * 0.03f;
                e.contactDamage = 6.f + static_cast<float>(currentWave_) * 0.2f;
                e.xpReward = 2.f;
                e.ranged = false;
                e.contactCooldown = 0.f;
                e.position = chosenPos;
                enemies_.push_back(e);
            }
        }
    }

    distanceFieldTimer_ -= dt;
    if (distanceFieldTimer_ <= 0.f) {
        distanceFieldTimer_ = 0.2f;
        updateDistanceField();
    }

    if (waveActive_ && aliveEnemyCount() == 0) {
        waveActive_ = false;
        intermissionTimer_ = 1.0f;
        statusMessage_ = "WAVE CLEARED";
        statusMessageTimer_ = 1.0f;
        if (currentWave_ > 20) scene_ = SceneState::Victory;
    }

    if (!waveActive_) {
        intermissionTimer_ -= dt;
        if (intermissionTimer_ <= 0.f && scene_ == SceneState::Combat) {
            if (pendingLevelUps_ > 0) openUpgradeDraft();
            else if (currentWave_ <= 20) startWave();
        }
    }
}

void Game::updatePlayer(float dt)
{
    player_.invulnerabilityTimer = std::max(0.f, player_.invulnerabilityTimer - dt);

    WeaponState& active = weapons_[static_cast<std::size_t>(player_.activeWeapon)];
    active.cooldown = std::max(0.f, active.cooldown - dt);

    if (active.reloading) {
        active.reloadTimer -= dt;
        if (active.reloadTimer <= 0.f) {
            active.reloading = false;
            active.ammoInClip = active.stats.clipSize;
            statusMessage_ = "RELOADED";
            statusMessageTimer_ = 0.6f;
        }
    }

    const float moveSpeed = 2.65f * moveSpeedMultiplier();
    sf::Vector2f desired {0.f, 0.f};

    if (sf::Keyboard::isKeyPressed(sf::Keyboard::Key::W)) { desired.x += std::cos(player_.angle); desired.y += std::sin(player_.angle); }
    if (sf::Keyboard::isKeyPressed(sf::Keyboard::Key::S)) { desired.x -= std::cos(player_.angle); desired.y -= std::sin(player_.angle); }
    if (sf::Keyboard::isKeyPressed(sf::Keyboard::Key::A)) { desired.x += std::cos(player_.angle - kPi / 2.f); desired.y += std::sin(player_.angle - kPi / 2.f); }
    if (sf::Keyboard::isKeyPressed(sf::Keyboard::Key::D)) { desired.x += std::cos(player_.angle + kPi / 2.f); desired.y += std::sin(player_.angle + kPi / 2.f); }

    if (length(desired) > 0.001f) {
        desired = normalized(desired);
        movementBob_ += dt * 9.f;
    }

    const sf::Vector2f velocity = desired * moveSpeed;
    const sf::Vector2f next = player_.position + velocity * dt;

    constexpr float radius = 0.24f;
    const sf::Vector2f tryX {next.x, player_.position.y};
    if (!circleIntersectsWall(tryX, radius)) player_.position.x = tryX.x;

    const sf::Vector2f tryY {player_.position.x, next.y};
    if (!circleIntersectsWall(tryY, radius)) player_.position.y = tryY.y;

    if (sf::Mouse::isButtonPressed(sf::Mouse::Button::Left) || sf::Keyboard::isKeyPressed(sf::Keyboard::Key::Space)) {
        tryFireActiveWeapon();
    }
}

void Game::updateDistanceField()
{
    std::fill(distanceField_.begin(), distanceField_.end(), 9999);

    std::deque<sf::Vector2i> q;
    const sf::Vector2i start {static_cast<int>(player_.position.x), static_cast<int>(player_.position.y)};
    if (start.x < 0 || start.y < 0 || start.x >= kMapWidth || start.y >= kMapHeight) return;
    if (isWall(start.x, start.y)) return;

    distanceField_[start.y * kMapWidth + start.x] = 0;
    q.push_back(start);

    while (!q.empty()) {
        const sf::Vector2i cur = q.front();
        q.pop_front();
        const int base = distanceField_[cur.y * kMapWidth + cur.x];

        for (const sf::Vector2i step : {sf::Vector2i{1,0}, sf::Vector2i{-1,0}, sf::Vector2i{0,1}, sf::Vector2i{0,-1}}) {
            const int nx = cur.x + step.x;
            const int ny = cur.y + step.y;
            if (nx < 0 || ny < 0 || nx >= kMapWidth || ny >= kMapHeight) continue;
            if (isWall(nx, ny)) continue;

            const int idx = ny * kMapWidth + nx;
            if (distanceField_[idx] <= base + 1) continue;
            distanceField_[idx] = base + 1;
            q.push_back({nx, ny});
        }
    }
}

void Game::startNewRun()
{
    currentWave_ = 1;
    pendingLevelUps_ = 0;
    intermissionTimer_ = 0.35f;
    waveActive_ = false;
    enemies_.clear();
    decals_.clear();
    upgradeStacks_.fill(0);
    berserkTimer_ = 0.f;
    gunRecoilTimer_ = 0.f;
    muzzleFlashTimer_ = 0.f;
    gunSwayTime_ = 0.f;
    proximitySpawnTimer_ = 0.f;

    generateDungeon();

    player_.position = spawnPoints_.empty() ? sf::Vector2f(2.5f, 2.5f) : spawnPoints_.front();
    player_.angle = 0.f;
    player_.pitch = 0.f;
    player_.health = 100.f;
    player_.maxHealth = 100.f;
    player_.xp = 0.f;
    player_.xpToNext = 20.f;
    player_.level = 1;
    player_.activeWeapon = 1;
    player_.invulnerabilityTimer = 0.f;
    player_.kills = 0;

    rebuildWeaponStats(true);
    updateDistanceField();

    scene_ = SceneState::Combat;
    statusMessage_ = "DEPLOYED";
    statusMessageTimer_ = 1.0f;
}

// ─────────────────────────────────────────────────────────────────────────────
//  DUNGEON GENERATION — 2-3 rooms so enemies always spawn near player
// ─────────────────────────────────────────────────────────────────────────────
void Game::generateDungeon()
{
    rooms_.clear();
    spawnPoints_.clear();
    map_.assign(kMapWidth * kMapHeight, 1);

    // Target exactly 2 or 3 rooms
    const int roomTarget = randInt(rng_, 2, 3);
    int attempts = 0;

    while (static_cast<int>(rooms_.size()) < roomTarget && attempts++ < 2500) {
        // Large rooms so there's plenty of open space for combat
        const int w = randInt(rng_, 12, 18);
        const int h = randInt(rng_, 12, 18);
        const int x = randInt(rng_, 2, kMapWidth - w - 3);
        const int y = randInt(rng_, 2, kMapHeight - h - 3);
        Room room {x, y, w, h};

        bool collides = false;
        for (const auto& other : rooms_) {
            if (room.intersects(other, 3)) { collides = true; break; }
        }
        if (!collides) rooms_.push_back(room);
    }

    // Carve rooms
    for (std::size_t i = 0; i < rooms_.size(); ++i) {
        const int accent = 2 + static_cast<int>(i % 3);

        for (int yy = rooms_[i].y; yy < rooms_[i].y + rooms_[i].height; ++yy) {
            for (int xx = rooms_[i].x; xx < rooms_[i].x + rooms_[i].width; ++xx) {
                map_[yy * kMapWidth + xx] = 0;
            }
        }

        // Optional decorative pillar
        if (rooms_[i].width >= 8 && rooms_[i].height >= 8 && randFloat(rng_, 0.f, 1.f) < 0.55f) {
            const int px = rooms_[i].x + randInt(rng_, 2, rooms_[i].width - 3);
            for (int yy = rooms_[i].y + 1; yy < rooms_[i].y + rooms_[i].height - 1; ++yy) {
                map_[yy * kMapWidth + px] = accent;
            }
        }
    }

    // Carve corridors connecting rooms
    for (std::size_t i = 1; i < rooms_.size(); ++i) {
        sf::Vector2i a = rooms_[i - 1].center();
        sf::Vector2i b = rooms_[i].center();
        if (randInt(rng_, 0, 1) == 0) std::swap(a.x, b.x);

        int x = a.x;
        int y = a.y;

        // Wide corridor (3 tiles) so player can navigate easily
        while (x != b.x) {
            for (int oy = -1; oy <= 1; ++oy) {
                if (y + oy >= 0 && y + oy < kMapHeight)
                    map_[(y + oy) * kMapWidth + x] = 0;
            }
            x += (b.x > x) ? 1 : -1;
        }
        while (y != b.y) {
            for (int ox = -1; ox <= 1; ++ox) {
                if (x + ox >= 0 && x + ox < kMapWidth)
                    map_[y * kMapWidth + (x + ox)] = 0;
            }
            y += (b.y > y) ? 1 : -1;
        }
    }

    // Dense spawn grid across rooms
    for (const auto& room : rooms_) {
        for (int yy = room.y + 2; yy < room.y + room.height - 2; yy += 2) {
            for (int xx = room.x + 2; xx < room.x + room.width - 2; xx += 2) {
                spawnPoints_.push_back({
                    static_cast<float>(xx) + 0.5f,
                    static_cast<float>(yy) + 0.5f
                });
            }
        }
    }
}

void Game::startWave()
{
    waveActive_ = true;
    waveBannerTimer_ = 1.2f;
    enemies_.clear();
    spawnWaveEnemies();
}

void Game::initializeWeapons()
{
    auto init = [&](WeaponClass wc, const std::string& name) {
        WeaponState s;
        s.base.name = name;
        s.base.weaponClass = wc;
        s.stats = s.base;
        return s;
    };

    weapons_[0] = init(WeaponClass::Melee, "TRENCH BLADE");
    weapons_[0].base.damage = 24.f;
    weapons_[0].base.fireInterval = 0.58f;
    weapons_[0].base.range = 1.45f;
    weapons_[0].base.pellets = 1;
    weapons_[0].base.spreadDegrees = 6.f;
    weapons_[0].base.clipSize = 1;
    weapons_[0].base.reloadDuration = 0.f;
    weapons_[0].base.pierce = 1;
    weapons_[0].base.critChance = 0.10f;
    weapons_[0].base.critMultiplier = 2.0f;

    weapons_[1] = init(WeaponClass::Assault, "WARLINE AR");
    weapons_[1].base.damage = 10.f;
    weapons_[1].base.fireInterval = 0.10f;
    weapons_[1].base.range = 15.f;
    weapons_[1].base.pellets = 1;
    weapons_[1].base.spreadDegrees = 3.2f;
    weapons_[1].base.clipSize = 28;
    weapons_[1].base.reloadDuration = 1.25f;
    weapons_[1].base.pierce = 1;
    weapons_[1].base.critChance = 0.08f;
    weapons_[1].base.critMultiplier = 1.8f;

    weapons_[2] = init(WeaponClass::Sniper, "RECON SR");
    weapons_[2].base.damage = 68.f;
    weapons_[2].base.fireInterval = 0.95f;
    weapons_[2].base.range = 30.f;
    weapons_[2].base.pellets = 1;
    weapons_[2].base.spreadDegrees = 0.8f;
    weapons_[2].base.clipSize = 5;
    weapons_[2].base.reloadDuration = 1.6f;
    weapons_[2].base.pierce = 2;
    weapons_[2].base.critChance = 0.16f;
    weapons_[2].base.critMultiplier = 2.4f;

    weapons_[3] = init(WeaponClass::Shotgun, "DUNGEON SG");
    weapons_[3].base.damage = 8.f;
    weapons_[3].base.fireInterval = 0.78f;
    weapons_[3].base.range = 9.5f;
    weapons_[3].base.pellets = 10;
    weapons_[3].base.spreadDegrees = 8.f;
    weapons_[3].base.clipSize = 6;
    weapons_[3].base.reloadDuration = 1.35f;
    weapons_[3].base.pierce = 1;
    weapons_[3].base.critChance = 0.07f;
    weapons_[3].base.critMultiplier = 2.0f;
}

void Game::initializeUpgrades()
{
    upgrades_.resize(static_cast<std::size_t>(UpgradeId::Count));

    auto def = [&](UpgradeId id, const std::string& name, const std::string& desc, int stacks,
                   std::vector<UpgradeId> prereq = {}, bool synergy = false) {
        UpgradeDefinition u;
        u.id = id;
        u.name = name;
        u.description = desc;
        u.maxStacks = stacks;
        u.prerequisites = std::move(prereq);
        u.synergy = synergy;
        upgrades_[static_cast<std::size_t>(id)] = std::move(u);
    };

    def(UpgradeId::SerratedEdge, "SERRATED EDGE", "Melee hits apply BLEED for 3s.", 3);
    def(UpgradeId::BerserkerDrive, "BERSERKER DRIVE", "Melee kills grant 2s BERSERK.", 2, {UpgradeId::SerratedEdge});
    def(UpgradeId::ShockBaton, "SHOCK BATON", "Melee hits STUN non-boss enemies.", 2, {UpgradeId::SerratedEdge});

    def(UpgradeId::ExtendedMag, "EXTENDED MAG", "Assault rifle clip size +25%.", 3);
    def(UpgradeId::ArmorPiercer, "ARMOR PIERCER", "Assault rifle shots pierce and deal +12% to heavies.", 2, {UpgradeId::ExtendedMag});
    def(UpgradeId::RecoilDampener, "RECOIL DAMPENER", "Assault rifle spread -20% and fire rate +8%.", 2, {UpgradeId::ExtendedMag});

    def(UpgradeId::ReconScope, "RECON SCOPE", "Sniper crit chance +8% and range +20%.", 3);
    def(UpgradeId::HighCaliber, "HIGH CALIBER", "Sniper damage +18% and pierce +1.", 2, {UpgradeId::ReconScope});
    def(UpgradeId::PhaseRound, "PHASE ROUND", "Sniper shots MARK enemies for 4s.", 2, {UpgradeId::ReconScope});

    def(UpgradeId::TightChoke, "TIGHT CHOKE", "Shotgun spread -18% and range +12%.", 3);
    def(UpgradeId::BuckshotFrenzy, "BUCKSHOT FRENZY", "Shotgun kills restore 1 shell.", 2, {UpgradeId::TightChoke});
    def(UpgradeId::DragonBreath, "DRAGON BREATH", "Shotgun pellets apply BURN for 2.5s.", 2, {UpgradeId::TightChoke});

    def(UpgradeId::FieldMedic, "FIELD MEDIC", "Max health +12 and heal 10% max health.", 4);
    def(UpgradeId::AdrenalineSurge, "ADRENALINE SURGE", "Move speed +6%.", 4);
    def(UpgradeId::Scavenger, "SCAVENGER", "Reload speed +12%.", 3);

    def(UpgradeId::TrenchReaper, "SYNERGY: TRENCH REAPER", "Melee BLEED boosts gun damage on bleeding targets +18%.", 1, {UpgradeId::SerratedEdge, UpgradeId::ExtendedMag}, true);
    def(UpgradeId::DeadeyeProtocol, "SYNERGY: DEADEYE PROTOCOL", "Marked targets take +25% crit damage.", 1, {UpgradeId::PhaseRound, UpgradeId::ReconScope}, true);
    def(UpgradeId::BallisticStorm, "SYNERGY: BALLISTIC STORM", "After reloading, assault rifle gains burst fire rate.", 1, {UpgradeId::RecoilDampener, UpgradeId::Scavenger}, true);
    def(UpgradeId::JuggernautBreaker, "SYNERGY: JUGGERNAUT BREAKER", "Shotgun/sniper deal +30% to Juggernaut and stun it.", 1, {UpgradeId::HighCaliber, UpgradeId::DragonBreath}, true);
    def(UpgradeId::CombinedArmsDoctrine, "SYNERGY: COMBINED ARMS DOCTRINE", "Multi-weapon path grants baseline damage bonus.", 1, {UpgradeId::BerserkerDrive, UpgradeId::BuckshotFrenzy, UpgradeId::ArmorPiercer}, true);
}

void Game::rebuildWeaponStats(bool refillAmmo)
{
    for (auto& w : weapons_) {
        w.stats = w.base;
        w.stats.fireInterval /= fireRateMultiplier(w.stats.weaponClass);
        w.stats.reloadDuration *= reloadMultiplier();
        w.stats.damage *= damageMultiplier(w.stats.weaponClass);

        if (w.stats.weaponClass == WeaponClass::Assault) {
            w.stats.clipSize += static_cast<int>(static_cast<float>(w.base.clipSize) * 0.25f * static_cast<float>(upgradeStacks(UpgradeId::ExtendedMag)));
            w.stats.spreadDegrees *= 1.f - 0.20f * static_cast<float>(upgradeStacks(UpgradeId::RecoilDampener));
            w.stats.fireInterval *= 1.f - 0.08f * static_cast<float>(upgradeStacks(UpgradeId::RecoilDampener));
            w.stats.pierce += upgradeStacks(UpgradeId::ArmorPiercer);
        }
        if (w.stats.weaponClass == WeaponClass::Sniper) {
            w.stats.critChance += 0.08f * static_cast<float>(upgradeStacks(UpgradeId::ReconScope));
            w.stats.range *= 1.f + 0.20f * static_cast<float>(upgradeStacks(UpgradeId::ReconScope));
            w.stats.damage *= 1.f + 0.18f * static_cast<float>(upgradeStacks(UpgradeId::HighCaliber));
            w.stats.pierce += upgradeStacks(UpgradeId::HighCaliber);
        }
        if (w.stats.weaponClass == WeaponClass::Shotgun) {
            w.stats.spreadDegrees *= 1.f - 0.18f * static_cast<float>(upgradeStacks(UpgradeId::TightChoke));
            w.stats.range *= 1.f + 0.12f * static_cast<float>(upgradeStacks(UpgradeId::TightChoke));
        }
        if (w.stats.weaponClass == WeaponClass::Melee) {
            w.stats.damage *= 1.f + 0.04f * static_cast<float>(player_.level - 1);
        }

        w.stats.critChance = clampf(w.stats.critChance, 0.f, 0.65f);
        w.stats.spreadDegrees = std::max(0.f, w.stats.spreadDegrees);
        w.stats.fireInterval = std::max(0.04f, w.stats.fireInterval);

        if (refillAmmo) {
            w.ammoInClip = w.stats.clipSize;
            w.cooldown = 0.f;
            w.reloading = false;
            w.reloadTimer = 0.f;
        } else {
            w.ammoInClip = std::min(w.ammoInClip, w.stats.clipSize);
        }
    }
}

void Game::tryFireActiveWeapon()
{
    WeaponState& weapon = weapons_[static_cast<std::size_t>(player_.activeWeapon)];
    if (weapon.reloading || weapon.cooldown > 0.f) return;

    if (weapon.stats.weaponClass != WeaponClass::Melee && weapon.ammoInClip <= 0) {
        startReload(player_.activeWeapon);
        return;
    }

    if (weapon.stats.weaponClass != WeaponClass::Melee) weapon.ammoInClip -= 1;
    weapon.cooldown = weapon.stats.fireInterval;
    weapon.shotCounter += 1;

    // Trigger gun animation
    gunRecoilTimer_ = weapon.stats.fireInterval * 0.6f; // recoil lasts 60% of fire interval
    muzzleFlashTimer_ = 0.06f;                           // flash for 60ms

    switch (weapon.stats.weaponClass) {
    case WeaponClass::Melee:   fireMelee();   break;
    case WeaponClass::Assault: fireAssault(); break;
    case WeaponClass::Sniper:  fireSniper();  break;
    case WeaponClass::Shotgun: fireShotgun(); break;
    default: break;
    }
}

void Game::fireMelee()
{
    const auto& w = weapons_[0];
    fireHitscanPellet(WeaponClass::Melee, w.stats.damage, w.stats.range, w.stats.spreadDegrees, w.stats.pierce, weaponColor(WeaponClass::Melee));
}

void Game::fireAssault()
{
    const auto& w = weapons_[1];
    fireHitscanPellet(WeaponClass::Assault, w.stats.damage, w.stats.range, w.stats.spreadDegrees, w.stats.pierce, weaponColor(WeaponClass::Assault));
}

void Game::fireSniper()
{
    const auto& w = weapons_[2];
    fireHitscanPellet(WeaponClass::Sniper, w.stats.damage, w.stats.range, w.stats.spreadDegrees, w.stats.pierce, weaponColor(WeaponClass::Sniper), 0.05f);
}

void Game::fireShotgun()
{
    const auto& w = weapons_[3];
    const int pellets = std::max(1, w.stats.pellets);
    for (int i = 0; i < pellets; ++i) {
        fireHitscanPellet(WeaponClass::Shotgun, w.stats.damage, w.stats.range, w.stats.spreadDegrees, w.stats.pierce, weaponColor(WeaponClass::Shotgun));
    }
}

void Game::fireHitscanPellet(WeaponClass source, float baseDamage, float range, float spreadDegrees, int pierce,
                             sf::Color color, float bonusCritChance)
{
    (void)color;

    const float spread = degToRad(spreadDegrees);
    const float offset = randFloat(rng_, -spread, spread);
    const float rayAngle = player_.angle + offset;
    const sf::Vector2f dir {std::cos(rayAngle), std::sin(rayAngle)};

    struct Hit { float distance {}; std::size_t enemyIndex {}; };
    std::vector<Hit> hits;
    hits.reserve(enemies_.size());

    for (std::size_t i = 0; i < enemies_.size(); ++i) {
        const auto& enemy = enemies_[i];
        if (!enemy.alive) continue;

        const sf::Vector2f toEnemy = enemy.position - player_.position;
        const float proj = toEnemy.x * dir.x + toEnemy.y * dir.y;
        if (proj <= 0.f || proj > range) continue;

        const sf::Vector2f closest = player_.position + dir * proj;
        const float distToRay = length(enemy.position - closest);

        // More forgiving hit registration
        float effectiveRadius = enemy.radius;

        if (source == WeaponClass::Assault)
            effectiveRadius += 0.12f;
        else if (source == WeaponClass::Shotgun)
            effectiveRadius += 0.18f;
        else if (source == WeaponClass::Sniper)
            effectiveRadius += 0.10f;
        else
            effectiveRadius += 0.08f;

        if (distToRay > effectiveRadius) continue;

        // LOS check against the actual enemy centre, not the ray's closest point.
        // Checking 'closest' (a point on the ray) can land inside a wall and
        // cause shots that should clearly connect to be silently discarded.
        if (!hasLineOfSight(player_.position, enemy.position)) continue;

        hits.push_back({proj, i});
    }

    if (hits.empty()) return;

    std::sort(hits.begin(), hits.end(), [](const Hit& a, const Hit& b) { return a.distance < b.distance; });
    int remainingPierce = std::max(1, pierce);

    for (const auto& hit : hits) {
        if (remainingPierce <= 0) break;

        float damage = baseDamage;
        const EnemyType type = enemies_[hit.enemyIndex].type;

        if (source == WeaponClass::Assault && hasUpgrade(UpgradeId::ArmorPiercer) &&
            (type == EnemyType::Brute || type == EnemyType::Juggernaut)) {
            damage *= 1.f + 0.12f * static_cast<float>(upgradeStacks(UpgradeId::ArmorPiercer));
        }

        if (hasUpgrade(UpgradeId::TrenchReaper) && enemies_[hit.enemyIndex].bleedTimer > 0.f) {
            damage *= 1.18f;
        }

        if (hasUpgrade(UpgradeId::JuggernautBreaker) && type == EnemyType::Juggernaut &&
            (source == WeaponClass::Shotgun || source == WeaponClass::Sniper)) {
            damage *= 1.30f;
            if (enemies_[hit.enemyIndex].contactCooldown <= 0.f) {
                enemies_[hit.enemyIndex].stunTimer = std::max(enemies_[hit.enemyIndex].stunTimer, 0.35f);
                enemies_[hit.enemyIndex].contactCooldown = 2.0f;
            }
        }

        const auto& stats = weapons_[static_cast<std::size_t>(source)].stats;
        const float critChance = clampf(stats.critChance + bonusCritChance, 0.f, 0.75f);
        const bool critical = randFloat(rng_, 0.f, 1.f) < critChance;

        if (critical) {
            damage *= stats.critMultiplier;
            if (hasUpgrade(UpgradeId::DeadeyeProtocol) && enemies_[hit.enemyIndex].marked) {
                damage *= 1.25f;
            }
        }

        damageEnemy(hit.enemyIndex, damage, source, critical, hit.distance);
        hitMarkerTimer_ = 0.08f;
        remainingPierce -= 1;
    }
}

void Game::startReload(int weaponIndex)
{
    if (weaponIndex < 0 || weaponIndex >= static_cast<int>(WeaponClass::Count)) return;
    WeaponState& w = weapons_[static_cast<std::size_t>(weaponIndex)];
    if (w.stats.weaponClass == WeaponClass::Melee) return;
    if (w.reloading || w.ammoInClip >= w.stats.clipSize) return;

    w.reloading = true;
    w.reloadTimer = w.stats.reloadDuration;
    statusMessage_ = "RELOADING";
    statusMessageTimer_ = 0.4f;
}

void Game::damageEnemy(std::size_t enemyIndex, float damage, WeaponClass source, bool critical, float distanceToTarget)
{
    (void)critical;

    if (enemyIndex >= enemies_.size()) return;
    EnemyState& e = enemies_[enemyIndex];
    if (!e.alive) return;

    if (e.marked) damage *= 1.20f;

    e.health -= damage;
    e.hitFlash = 0.12f;

    if (source == WeaponClass::Melee && hasUpgrade(UpgradeId::SerratedEdge)) {
        e.bleedTimer = std::max(e.bleedTimer, 3.f);
        e.bleedTickTimer = std::min(e.bleedTickTimer, 0.2f);
    }

    if (source == WeaponClass::Melee && hasUpgrade(UpgradeId::ShockBaton)) {
        if (!e.boss && e.type != EnemyType::Juggernaut) {
            e.stunTimer = std::max(e.stunTimer, 0.35f + 0.12f * static_cast<float>(upgradeStacks(UpgradeId::ShockBaton)));
        } else {
            e.speed *= 0.94f;
        }
    }

    if (source == WeaponClass::Sniper && hasUpgrade(UpgradeId::PhaseRound)) {
        e.marked = true;
        e.markTimer = std::max(e.markTimer, 4.f);
    }

    if (source == WeaponClass::Shotgun && hasUpgrade(UpgradeId::DragonBreath)) {
        e.burnTimer = std::max(e.burnTimer, 2.5f);
        e.burnTickTimer = std::min(e.burnTickTimer, 0.2f);
    }

    if (e.health <= 0.f) {
        killEnemy(enemyIndex, source, distanceToTarget);
    }
}

void Game::killEnemy(std::size_t enemyIndex, WeaponClass source, float distanceToTarget)
{
    EnemyState& e = enemies_[enemyIndex];
    if (!e.alive) return;
    e.alive = false;

    player_.kills += 1;
    gainXp(e.xpReward);

    // ── Spawn a death decal at the enemy's position ──────────────────────────
    {
        Decal d;
        d.position = e.position;
        d.alpha = 1.f;

        if (e.boss || e.type == EnemyType::Juggernaut) {
            d.type = DecalType::BossDeath;
        } else if (e.ranged) {
            d.type = DecalType::RangedDeath;
        } else {
            d.type = DecalType::MeleeDeath;
        }

        decals_.push_back(d);
    }

    if (source == WeaponClass::Melee && hasUpgrade(UpgradeId::BerserkerDrive)) {
        berserkTimer_ = std::max(berserkTimer_, 2.f + 0.6f * static_cast<float>(upgradeStacks(UpgradeId::BerserkerDrive)));
    }

    if (source == WeaponClass::Shotgun && hasUpgrade(UpgradeId::BuckshotFrenzy)) {
        weapons_[3].ammoInClip = std::min(weapons_[3].ammoInClip + 1, weapons_[3].stats.clipSize);
    }

    if (distanceToTarget < 1.8f && source == WeaponClass::Melee) {
        player_.health = std::min(player_.maxHealth, player_.health + 2.5f);
    }
}

void Game::damagePlayer(float damage)
{
    if (player_.invulnerabilityTimer > 0.f) return;

    player_.health -= damage;
    player_.invulnerabilityTimer = 0.25f;
    damageFlashTimer_ = 0.25f;
    statusMessage_ = "HIT!";
    statusMessageTimer_ = 0.35f;

    if (player_.health <= 0.f) {
        player_.health = 0.f;
        scene_ = SceneState::Defeat;
        waveActive_ = false;
    }
}

void Game::gainXp(float amount)
{
    player_.xp += amount;
    while (player_.xp >= player_.xpToNext) {
        player_.xp -= player_.xpToNext;
        player_.level += 1;
        pendingLevelUps_ += 1;
        player_.xpToNext *= 1.18f;
        player_.xpToNext += 6.f;
    }
}

void Game::openUpgradeDraft()
{
    if (pendingLevelUps_ <= 0) return;
    pendingLevelUps_ -= 1;
    offeredUpgrades_.clear();

    std::vector<UpgradeId> pool;
    pool.reserve(upgrades_.size());
    for (std::size_t i = 0; i < upgrades_.size(); ++i) {
        const auto& u = upgrades_[i];
        if (isUpgradeEligible(u)) pool.push_back(u.id);
    }

    std::shuffle(pool.begin(), pool.end(), rng_);
    const std::size_t offerCount = std::min<std::size_t>(3, pool.size());
    for (std::size_t i = 0; i < offerCount; ++i) offeredUpgrades_.push_back(pool[i]);

    if (!offeredUpgrades_.empty()) scene_ = SceneState::UpgradeDraft;
}

void Game::applyUpgrade(UpgradeId id)
{
    const auto& u = upgrades_[static_cast<std::size_t>(id)];
    if (!isUpgradeEligible(u)) return;

    upgradeStacks_[static_cast<std::size_t>(id)] += 1;

    if (id == UpgradeId::FieldMedic) {
        player_.maxHealth += 12.f;
        player_.health = std::min(player_.maxHealth, player_.health + player_.maxHealth * 0.10f);
    }

    const bool refill = hasUpgrade(UpgradeId::Scavenger) && randFloat(rng_, 0.f, 1.f) < 0.35f;
    rebuildWeaponStats(refill);

    statusMessage_ = "UPGRADE ACQUIRED";
    statusMessageTimer_ = 0.9f;
}

bool Game::isUpgradeEligible(const UpgradeDefinition& definition) const
{
    if (upgradeStacks(definition.id) >= definition.maxStacks) return false;
    for (auto prereq : definition.prerequisites) if (!hasUpgrade(prereq)) return false;
    return true;
}

bool Game::hasUpgrade(UpgradeId id) const { return upgradeStacks_[static_cast<std::size_t>(id)] > 0; }

int Game::upgradeStacks(UpgradeId id) const { return upgradeStacks_[static_cast<std::size_t>(id)]; }

int Game::classUpgradeCount(WeaponClass weaponClass) const
{
    int count = 0;
    for (const auto& def : upgrades_) {
        if (def.id >= UpgradeId::SerratedEdge && def.id <= UpgradeId::ShockBaton && weaponClass == WeaponClass::Melee) count += upgradeStacks(def.id);
        if (def.id >= UpgradeId::ExtendedMag && def.id <= UpgradeId::RecoilDampener && weaponClass == WeaponClass::Assault) count += upgradeStacks(def.id);
        if (def.id >= UpgradeId::ReconScope && def.id <= UpgradeId::PhaseRound && weaponClass == WeaponClass::Sniper) count += upgradeStacks(def.id);
        if (def.id >= UpgradeId::TightChoke && def.id <= UpgradeId::DragonBreath && weaponClass == WeaponClass::Shotgun) count += upgradeStacks(def.id);
    }
    return count;
}

int Game::aliveEnemyCount() const
{
    return static_cast<int>(std::count_if(enemies_.begin(), enemies_.end(), [](const auto& e) { return e.alive; }));
}

int Game::mapCell(int x, int y) const
{
    if (x < 0 || y < 0 || x >= kMapWidth || y >= kMapHeight) return 1;
    return map_[y * kMapWidth + x];
}

bool Game::isWall(int x, int y) const { return mapCell(x, y) != 0; }

bool Game::isWallAt(const sf::Vector2f& position) const
{
    return isWall(static_cast<int>(position.x), static_cast<int>(position.y));
}

bool Game::hasLineOfSight(const sf::Vector2f& from, const sf::Vector2f& to) const
{
    const sf::Vector2f delta = to - from;
    const float dist = length(delta);
    if (dist <= 0.001f) return true;

    const sf::Vector2f step = delta / dist;
    const int iterations = static_cast<int>(dist * 10.f);
    sf::Vector2f pos = from;

    for (int i = 0; i < iterations; ++i) {
        pos += step * 0.1f;
        if (isWallAt(pos)) return false;
    }
    return true;
}

bool Game::circleIntersectsWall(const sf::Vector2f& center, float radius) const
{
    const int minX = static_cast<int>(std::floor(center.x - radius));
    const int maxX = static_cast<int>(std::floor(center.x + radius));
    const int minY = static_cast<int>(std::floor(center.y - radius));
    const int maxY = static_cast<int>(std::floor(center.y + radius));

    for (int y = minY; y <= maxY; ++y) {
        for (int x = minX; x <= maxX; ++x) {
            if (!isWall(x, y)) continue;

            const float nearestX = clampf(center.x, static_cast<float>(x), static_cast<float>(x + 1));
            const float nearestY = clampf(center.y, static_cast<float>(y), static_cast<float>(y + 1));
            const float dx = center.x - nearestX;
            const float dy = center.y - nearestY;
            if (dx * dx + dy * dy < radius * radius) return true;
        }
    }
    return false;
}

float Game::damageMultiplier(WeaponClass weaponClass) const
{
    (void)weaponClass;
    float mult = 1.f;
    if (hasUpgrade(UpgradeId::AdrenalineSurge)) mult *= 1.f + 0.02f * static_cast<float>(upgradeStacks(UpgradeId::AdrenalineSurge));
    if (berserkTimer_ > 0.f) mult *= 1.10f;
    if (hasUpgrade(UpgradeId::CombinedArmsDoctrine)) mult *= 1.07f;
    return mult;
}

float Game::fireRateMultiplier(WeaponClass weaponClass) const
{
    float mult = 1.f;
    if (berserkTimer_ > 0.f) mult *= 1.25f;
    if (weaponClass == WeaponClass::Assault && hasUpgrade(UpgradeId::RecoilDampener)) mult *= 1.f + 0.05f * static_cast<float>(upgradeStacks(UpgradeId::RecoilDampener));
    return mult;
}

float Game::moveSpeedMultiplier() const
{
    float mult = 1.f;
    mult *= 1.f + 0.06f * static_cast<float>(upgradeStacks(UpgradeId::AdrenalineSurge));
    if (berserkTimer_ > 0.f) mult *= 1.35f;
    return mult;
}

float Game::reloadMultiplier() const
{
    float mult = 1.f;
    mult *= 1.f - 0.12f * static_cast<float>(upgradeStacks(UpgradeId::Scavenger));
    return std::max(0.5f, mult);
}

std::string Game::weaponLabel(int weaponIndex) const
{
    const auto& w = weapons_[static_cast<std::size_t>(weaponIndex)];
    switch (w.stats.weaponClass) {
    case WeaponClass::Melee:   return "MELEE";
    case WeaponClass::Assault: return "ASSAULT";
    case WeaponClass::Sniper:  return "SNIPER";
    case WeaponClass::Shotgun: return "SHOTGUN";
    default: return w.stats.name;
    }
}

std::vector<std::string> Game::activeSynergyNames() const
{
    std::vector<std::string> out;
    for (const auto id : {UpgradeId::TrenchReaper, UpgradeId::DeadeyeProtocol, UpgradeId::BallisticStorm,
                          UpgradeId::JuggernautBreaker, UpgradeId::CombinedArmsDoctrine}) {
        if (hasUpgrade(id)) out.push_back(upgrades_[static_cast<std::size_t>(id)].name);
    }
    return out;
}

void Game::applyClass(PlayerClass chosen)
{
    player_.maxHealth = 100.f;
    player_.health = player_.maxHealth;

    switch (chosen) {
        // ── VANGUARD ─────────────────────────────────────────────────────────
        // "Iron Cleaver" — slow heavy swings, huge single-hit damage, wide arc,
        //  very high crit multiplier, generates lifesteal on close kills.
        case PlayerClass::Vanguard: {
            player_.maxHealth = 140.f;
            player_.health = player_.maxHealth;
            player_.activeWeapon = 0;

            auto& m = weapons_[0].base;
            m.name           = "IRON CLEAVER";
            m.damage         = 38.f;     // up from 24 — every swing must count
            m.fireInterval   = 0.78f;    // slower than TRENCH BLADE
            m.range          = 1.65f;    // slightly longer reach
            m.spreadDegrees  = 12.f;     // wide arc, catches multiple enemies
            m.clipSize       = 1;
            m.reloadDuration = 0.f;
            m.pierce         = 2;        // cleave through two enemies
            m.critChance     = 0.12f;
            m.critMultiplier = 2.8f;     // enormous crit payoff
        } break;

        // ── RANGER ───────────────────────────────────────────────────────────
        // "Viper SMG" — blazing fire rate, tight spray, smaller clip forces
        //  frequent tactical reloads; pairs with Scavenger bonus reload speed.
        case PlayerClass::Ranger: {
            player_.activeWeapon = 1;
            upgradeStacks_[static_cast<std::size_t>(UpgradeId::Scavenger)] = 1;

            auto& a = weapons_[1].base;
            a.name           = "VIPER SMG";
            a.damage         = 7.f;      // lower per-bullet than AR
            a.fireInterval   = 0.065f;   // much faster — ~15 rps
            a.range          = 12.f;     // shorter than AR
            a.spreadDegrees  = 2.5f;     // tight but not laser
            a.clipSize       = 22;       // empties fast, punishes poor reload timing
            a.reloadDuration = 0.95f;    // snappy reload — Scavenger makes it brutal
            a.pierce         = 1;
            a.critChance     = 0.10f;
            a.critMultiplier = 1.7f;
        } break;

        // ── SHARPSHOOTER ─────────────────────────────────────────────────────
        // "Longwatch MR" — bolt-action marksman rifle; fires slower than SR,
        //  hits harder per shot, with deeper pierce and sky-high crit ceiling.
        case PlayerClass::Sharpshooter: {
            player_.activeWeapon = 2;
            upgradeStacks_[static_cast<std::size_t>(UpgradeId::ReconScope)] = 1;

            auto& s = weapons_[2].base;
            s.name           = "LONGWATCH MR";
            s.damage         = 90.f;     // one-shots most grunts early
            s.fireInterval   = 1.30f;    // bolt-action cadence
            s.range          = 35.f;     // maximum map vision
            s.spreadDegrees  = 0.3f;     // near-perfect accuracy
            s.clipSize       = 4;        // 4-round internal magazine
            s.reloadDuration = 1.80f;
            s.pierce         = 3;        // line up column kills
            s.critChance     = 0.22f;    // highest base crit in game
            s.critMultiplier = 2.6f;
        } break;

        // ── BREACHER ─────────────────────────────────────────────────────────
        // "Hellmouth DB" — double-barrel: two shells, erupts at close range,
        //  then demands a deliberate reload. Pellets hit like a truck.
        case PlayerClass::Breacher: {
            player_.activeWeapon = 3;
            upgradeStacks_[static_cast<std::size_t>(UpgradeId::TightChoke)] = 1;

            auto& g = weapons_[3].base;
            g.name           = "HELLMOUTH DB";
            g.damage         = 14.f;     // 14 × 10 pellets = 140 max close-range
            g.fireInterval   = 0.55f;    // fast pump between the two barrels
            g.range          = 7.5f;     // brutally short — get in their face
            g.pellets        = 10;       // dense spread punishes grouped enemies
            g.spreadDegrees  = 14.f;     // wide cone
            g.clipSize       = 2;        // two shots then a hard reload — risk/reward
            g.reloadDuration = 1.55f;
            g.pierce         = 1;
            g.critChance     = 0.09f;
            g.critMultiplier = 2.1f;
        } break;
    }

    rebuildWeaponStats(true);
}
