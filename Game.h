#pragma once

#include "BitmapText.h"

#include <SFML/Graphics.hpp>
#include <optional>

#include <array>
#include <random>
#include <string>
#include <vector>

enum class SceneState {
    MainMenu,
    Combat,
    UpgradeDraft,
    Victory,
    Defeat
};

enum class PlayerClass {
    Vanguard,   // melee + hp
    Ranger,     // assault + reload
    Sharpshooter,// sniper + crit
    Breacher    // shotgun + close damage
};


enum class WeaponClass {
    Melee = 0,
    Assault,
    Sniper,
    Shotgun,
    Count
};

enum class EnemyType {
    Grunt,
    Sprinter,
    Brute,
    Juggernaut
};

enum class UpgradeId {
    SerratedEdge,
    BerserkerDrive,
    ShockBaton,
    ExtendedMag,
    ArmorPiercer,
    RecoilDampener,
    ReconScope,
    HighCaliber,
    PhaseRound,
    TightChoke,
    BuckshotFrenzy,
    DragonBreath,
    FieldMedic,
    AdrenalineSurge,
    Scavenger,
    TrenchReaper,
    DeadeyeProtocol,
    BallisticStorm,
    JuggernautBreaker,
    CombinedArmsDoctrine,
    Count
};

// Decal types for death markers rendered on the floor
enum class DecalType {
    MeleeDeath,   // melee enemy killed
    RangedDeath,  // ranged enemy killed
    BossDeath     // juggernaut / boss killed
};

struct Decal {
    sf::Vector2f position;
    DecalType type;
    float alpha { 1.f };   // fades over time
};

struct Room {
    int x {};
    int y {};
    int width {};
    int height {};

    [[nodiscard]] sf::Vector2i center() const;
    [[nodiscard]] bool intersects(const Room& other, int padding) const;
};

struct WeaponStats {
    std::string name;
    WeaponClass weaponClass {WeaponClass::Melee};
    float damage {};
    float fireInterval {};
    float range {};
    int pellets {};
    float spreadDegrees {};
    int clipSize {};
    float reloadDuration {};
    int pierce {};
    float critChance {};
    float critMultiplier {};
};

struct WeaponState {
    WeaponStats base;
    WeaponStats stats;
    int ammoInClip {};
    float cooldown {};
    float reloadTimer {};
    bool reloading {};
    int shotCounter {};
};

struct UpgradeDefinition {
    UpgradeId id {UpgradeId::SerratedEdge};
    std::string name;
    std::string description;
    int maxStacks {1};
    bool synergy {};
    std::vector<UpgradeId> prerequisites;
};

struct PlayerState {
    sf::Vector2f position {};
    float angle {};
    float pitch {}; // negative = up, positive = down
    float health {};
    float maxHealth {};
    float xp {};
    float xpToNext {};
    int level {};
    int activeWeapon {1};
    float invulnerabilityTimer {};
    int kills {};
};

struct EnemyState {
    EnemyType type {EnemyType::Grunt};
    sf::Vector2f position {};
    float radius {};
    float scale {1.f};
    float health {};
    float maxHealth {};
    float speed {};
    float contactDamage {};
    float contactCooldown {};
    float hitFlash {};
    float bleedTimer {};
    float bleedTickTimer {};
    float burnTimer {};
    float burnTickTimer {};
    float stunTimer {};
    float markTimer {};
    float xpReward {};
    bool marked {};
    bool alive {true};
    bool boss {};

    // ranged combat
    bool ranged {};
    float shootTimer {};
    float shootInterval {1.2f};
    float shootDamage {6.f};
    float preferredRange {9.f};
};

class Game {
public:
    Game();
    void run();

private:
    static constexpr int kMapWidth = 52;
    static constexpr int kMapHeight = 52;
    static constexpr int kRenderWidth = 320;
    static constexpr int kRenderHeight = 200;
    static constexpr int kWindowWidth = 1280;
    static constexpr int kWindowHeight = 720;

    void processEvents();
    void update(float dt);
    void updateGameplay(float dt);
    void updatePlayer(float dt);
    void updateEnemies(float dt);
    void updateDistanceField();

    void render();
    void renderWorld();
    void renderHud();
    void renderMiniMap();
    void renderUpgradeDraft();
    void renderEndingOverlay(const std::string& title, const std::string& subtitle, const sf::Color& color);
    void renderWeaponOverlay();
    void renderGunSprite();   // NEW: animated gun/muzzle flash

    void startNewRun();
    void generateDungeon();
    void startWave();
    void spawnWaveEnemies();

    void initializeWeapons();
    void initializeUpgrades();
    void rebuildWeaponStats(bool refillAmmo = false);

    void tryFireActiveWeapon();
    void fireMelee();
    void fireAssault();
    void fireSniper();
    void fireShotgun();
    void fireHitscanPellet(WeaponClass source, float baseDamage, float range, float spreadDegrees, int pierce,
                           sf::Color color, float bonusCritChance = 0.f);
    void startReload(int weaponIndex);

    void damageEnemy(std::size_t enemyIndex, float damage, WeaponClass source, bool critical, float distanceToTarget);
    void killEnemy(std::size_t enemyIndex, WeaponClass source, float distanceToTarget);
    void damagePlayer(float damage);
    void gainXp(float amount);
    void openUpgradeDraft();
    void applyUpgrade(UpgradeId id);

    [[nodiscard]] bool isUpgradeEligible(const UpgradeDefinition& definition) const;
    [[nodiscard]] bool hasUpgrade(UpgradeId id) const;
    [[nodiscard]] int upgradeStacks(UpgradeId id) const;
    [[nodiscard]] int classUpgradeCount(WeaponClass weaponClass) const;
    [[nodiscard]] int aliveEnemyCount() const;
    [[nodiscard]] int mapCell(int x, int y) const;
    [[nodiscard]] bool isWall(int x, int y) const;
    [[nodiscard]] bool isWallAt(const sf::Vector2f& position) const;
    [[nodiscard]] bool hasLineOfSight(const sf::Vector2f& from, const sf::Vector2f& to) const;
    [[nodiscard]] bool circleIntersectsWall(const sf::Vector2f& center, float radius) const;
    [[nodiscard]] float damageMultiplier(WeaponClass weaponClass) const;
    [[nodiscard]] float fireRateMultiplier(WeaponClass weaponClass) const;
    [[nodiscard]] float moveSpeedMultiplier() const;
    [[nodiscard]] float reloadMultiplier() const;
    [[nodiscard]] std::string weaponLabel(int weaponIndex) const;
    [[nodiscard]] std::vector<std::string> activeSynergyNames() const;

    sf::RenderWindow window_;
    sf::RenderTexture worldTexture_;
    sf::Sprite worldSprite_;
    BitmapText bitmapText_;

    // Enemy sprites
    sf::Texture enemyMeleeTex_;
    sf::Texture enemyRangedTex_;
    std::optional<sf::Sprite> enemySprite_;

    // Boss texture (Juggernaut)
    sf::Texture enemyBossTex_;

    // Death decal textures
    sf::Texture decalMeleeTex_;
    sf::Texture decalRangedTex_;
    sf::Texture decalBossTex_;

    // Gun / muzzle flash textures (one per weapon class)
    sf::Texture gunMeleeTex_;
    sf::Texture gunAssaultTex_;
    sf::Texture gunSniperTex_;
    sf::Texture gunShotgunTex_;
    sf::Texture muzzleFlashTex_;

    std::mt19937 rng_;

    SceneState scene_ {SceneState::Combat};

    std::vector<int> map_;
    std::vector<Room> rooms_;
    std::vector<sf::Vector2f> spawnPoints_;
    std::vector<int> distanceField_;
    std::vector<float> depthBuffer_;

    PlayerState player_;
    std::array<WeaponState, static_cast<std::size_t>(WeaponClass::Count)> weapons_ {};
    std::vector<EnemyState> enemies_;
    std::vector<UpgradeDefinition> upgrades_;
    std::array<int, static_cast<std::size_t>(UpgradeId::Count)> upgradeStacks_ {};
    std::vector<UpgradeId> offeredUpgrades_;

    // Death decals (persist in world)
    std::vector<Decal> decals_;

    void renderMainMenu();
    void applyClass(PlayerClass chosen);
    PlayerClass selectedClass_ {PlayerClass::Vanguard};
    int menuSelection_ {0}; // 0..3 class, 4 start


    int currentWave_ {1};
    int pendingLevelUps_ {};
    float intermissionTimer_ {};
    float distanceFieldTimer_ {};
    float waveBannerTimer_ {};
    float statusMessageTimer_ {};
    float weaponFlashTimer_ {};
    float hitMarkerTimer_ {};
    float damageFlashTimer_ {};
    float berserkTimer_ {};
    float movementBob_ {};

    // Gun sprite animation state
    float gunRecoilTimer_ {0.f};      // how long the recoil kick has been playing
    float muzzleFlashTimer_ {0.f};    // muzzle flash visible for a short burst
    float gunSwayX_ {0.f};           // accumulated idle sway
    float gunSwayY_ {0.f};
    float gunSwayTime_ {0.f};        // monotonically growing sway phase accumulator

    // Proximity spawn pressure
    float proximitySpawnTimer_ {0.f}; // cooldown between auto-spawns near player

    bool waveActive_ {};
    bool showMiniMap_ {true};

    std::string statusMessage_;
};
