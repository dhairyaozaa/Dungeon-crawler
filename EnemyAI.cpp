#include "Game.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
using namespace sf;
using namespace std;

namespace {
constexpr float kPi = 3.14159265358979323846f;

float clampf(float v, float lo, float hi) { return max(lo, min(hi, v)); }

float length(const Vector2f& v) { return sqrt(v.x * v.x + v.y * v.y); }

Vector2f normalized(const Vector2f& v)
{
    const float len = length(v);
    if (len <= 0.0001f) return {0.f, 0.f};
    return {v.x / len, v.y / len};
}

Vector2f perpendicular(const Vector2f& v) { return {-v.y, v.x}; }

float randFloat(mt19937& rng, float low, float high)
{
    uniform_real_distribution<float> dist(low, high);
    return dist(rng);
}

int randInt(mt19937& rng, int low, int high)
{
    uniform_int_distribution<int> dist(low, high);
    return dist(rng);
}

Vector2f pickSpawnNearPlayer(mt19937& rng, const vector<Vector2f>& spawns,
                                 const Vector2f& playerPos)
{
    if (spawns.empty()) return {playerPos.x + 2.f, playerPos.y + 2.f};

    struct Candidate { float d {}; Vector2f p; };
    vector<Candidate> ring;
    ring.reserve(spawns.size());

    for (const auto p : spawns) {
        const float dx = p.x - playerPos.x;
        const float dy = p.y - playerPos.y;
        const float d = sqrt(dx * dx + dy * dy);
        if (d >= 4.f && d <= 9.f) ring.push_back({d, p});
    }

    if (!ring.empty()) {
        sort(ring.begin(), ring.end(), [](auto a, auto b) { return a.d < b.d; });
        const size_t take = min<size_t>(10, ring.size());
        uniform_int_distribution<int> dist(0, static_cast<int>(take - 1));
        return ring[static_cast<size_t>(dist(rng))].p;
    }

    vector<Candidate> all;
    all.reserve(spawns.size());
    for (const auto p : spawns) {
        const float dx = p.x - playerPos.x;
        const float dy = p.y - playerPos.y;
        const float d = sqrt(dx * dx + dy * dy);
        all.push_back({d, p});
    }

    sort(all.begin(), all.end(), [](auto a, auto b) { return a.d < b.d; });
    const size_t take = min<size_t>(6, all.size());
    uniform_int_distribution<int> dist(0, static_cast<int>(take - 1));
    return all[static_cast<size_t>(dist(rng))].p;
}
} // namespace

void Game::spawnWaveEnemies()
{
    const int wave = currentWave_;
    const bool bossWave = (wave == 20);

    auto spawn = [&](EnemyType type, bool boss) {
        EnemyState e;
        e.type = type;
        e.alive = true;
        e.boss = boss;

        float hp = 20.f + static_cast<float>(wave) * 5.f;
        float speed = 1.2f + static_cast<float>(wave) * 0.01f;
        float meleeDamage = 6.f + static_cast<float>(wave) * 0.25f;
        float radius = 0.28f;
        float scale = 1.f;

        if (type == EnemyType::Sprinter) { hp *= 0.7f; speed *= 1.75f; meleeDamage *= 0.75f; scale = 0.9f; }
        else if (type == EnemyType::Brute) { hp *= 1.9f; speed *= 0.85f; meleeDamage *= 1.25f; radius = 0.33f; scale = 1.15f; }
        else if (type == EnemyType::Juggernaut) { hp = 1100.f; speed = 0.75f; meleeDamage = 20.f; radius = 0.42f; scale = 1.6f; }

        if (boss) hp *= 1.2f;

        e.health = hp;
        e.maxHealth = hp;
        e.speed = speed;
        e.contactDamage = meleeDamage;
        e.radius = radius;
        e.scale = scale;
        e.contactCooldown = 0.f;
        e.xpReward = 4.f + static_cast<float>(wave) * 0.45f;
        if (type == EnemyType::Brute) e.xpReward *= 2.2f;
        if (type == EnemyType::Juggernaut) e.xpReward = 120.f;

        // Role: ranged vs melee
        if (type == EnemyType::Juggernaut || type == EnemyType::Brute) {
            e.ranged = false;
        } else {
            float shooterChance = 0.35f + 0.01f * static_cast<float>(wave);
            shooterChance = clampf(shooterChance, 0.35f, 0.60f);
            e.ranged = randFloat(rng_, 0.f, 1.f) < shooterChance;
        }

        if (e.ranged) {
            e.contactDamage *= 0.4f;
            e.shootInterval = (type == EnemyType::Sprinter) ? 1.05f : 1.25f;
            e.shootDamage = 4.5f + 0.20f * static_cast<float>(wave);
            e.preferredRange = (type == EnemyType::Sprinter) ? 8.f : 10.f;
            e.shootTimer = randFloat(rng_, 0.f, e.shootInterval);
        } else {
            e.shootTimer = 0.f;
        }

        // Spawn near player / adjacent room ring
        e.position = pickSpawnNearPlayer(rng_, spawnPoints_, player_.position);

        // Prevent enemy stacking
        const float spreadX = randFloat(rng_, -1.2f, 1.2f);
        const float spreadY = randFloat(rng_, -1.2f, 1.2f);

        const Vector2f candidate {
            e.position.x + spreadX,
            e.position.y + spreadY
        };

        if (!circleIntersectsWall(candidate, e.radius)) {
            e.position = candidate;
        }

        enemies_.push_back(e);
    };

    if (bossWave) {
        spawn(EnemyType::Juggernaut, true);
        for (int i = 0; i < 10; ++i) spawn(EnemyType::Grunt, false);
        statusMessage_ = "BOSS WAVE - JUGGERNAUT APPROACHING";
        statusMessageTimer_ = 1.4f;
    } else {
        // INTENSE SPAWN SETTINGS
        const int base = 10 + wave * 3;                  // main horde
        const int sprinters = std::max(0, wave * 2 - 6);  // ramps fast after wave 3
        const int brutes = (wave >= 5) ? (wave / 2) : 0;  // earlier + more brutes

        for (int i = 0; i < base; ++i) spawn(EnemyType::Grunt, false);
        for (int i = 0; i < sprinters; ++i) spawn(EnemyType::Sprinter, false);
        for (int i = 0; i < brutes; ++i) spawn(EnemyType::Brute, false);

        // Reinforcement burst to keep pressure constant
        const int reinforcements = 2 + wave; // intensity knob
        for (int i = 0; i < reinforcements; ++i) {
            spawn((randInt(rng_, 0, 3) == 0) ? EnemyType::Sprinter : EnemyType::Grunt, false);
        }

        statusMessage_ = "WAVE " + std::to_string(wave);
        statusMessageTimer_ = 0.9f;
    }

    currentWave_ += 1;
}

void Game::updateEnemies(float dt)
{
    auto pushOutOfWalls = [&](EnemyState& e) {
        if (!circleIntersectsWall(e.position, e.radius)) return;

        const Vector2f toPlayer = player_.position - e.position;
        Vector2f base = normalized(toPlayer);
        if (length(base) < 0.001f) base = {1.f, 0.f};

        for (int iter = 0; iter < 10; ++iter) {
            const float ang = (static_cast<float>(iter) / 10.f) * 2.f * kPi;
            const Vector2f dir = normalized(Vector2f{cos(ang), sin(ang)} + base * 0.25f);
            const Vector2f candidate = e.position + dir * 0.08f;
            if (!circleIntersectsWall(candidate, e.radius)) {
                e.position = candidate;
                return;
            }
        }
    };

    for (size_t i = 0; i < enemies_.size(); ++i) {
        EnemyState& enemy = enemies_[i];
        if (!enemy.alive) continue;

        enemy.hitFlash = max(0.f, enemy.hitFlash - dt);
        enemy.contactCooldown = max(0.f, enemy.contactCooldown - dt);
        enemy.stunTimer = max(0.f, enemy.stunTimer - dt);
        enemy.markTimer = max(0.f, enemy.markTimer - dt);
        enemy.shootTimer = max(0.f, enemy.shootTimer - dt);

        if (enemy.markTimer <= 0.f) enemy.marked = false;

        if (enemy.bleedTimer > 0.f) {
            enemy.bleedTimer -= dt;
            enemy.bleedTickTimer -= dt;
            if (enemy.bleedTickTimer <= 0.f) {
                enemy.bleedTickTimer = 0.35f;
                damageEnemy(i, 1.75f, WeaponClass::Melee, false, length(enemy.position - player_.position));
            }
        }

        if (enemy.burnTimer > 0.f) {
            enemy.burnTimer -= dt;
            enemy.burnTickTimer -= dt;
            if (enemy.burnTickTimer <= 0.f) {
                enemy.burnTickTimer = 0.25f;
                damageEnemy(i, 2.0f, WeaponClass::Shotgun, false, length(enemy.position - player_.position));
            }
        }

        pushOutOfWalls(enemy);

        if (enemy.stunTimer > 0.f) continue;

        const Vector2f toPlayer = player_.position - enemy.position;
        const float dist = length(toPlayer);
        const Vector2f toward = (dist > 0.001f) ? (toPlayer / dist) : Vector2f{0.f, 0.f};

        auto moveSlide = [&](Vector2f desiredDir) {
            const Vector2f velocity = desiredDir * enemy.speed;
            const Vector2f next = enemy.position + velocity * dt;

            const Vector2f tryX {next.x, enemy.position.y};
            if (!circleIntersectsWall(tryX, enemy.radius)) enemy.position.x = tryX.x;

            const Vector2f tryY {enemy.position.x, next.y};
            if (!circleIntersectsWall(tryY, enemy.radius)) enemy.position.y = tryY.y;

            if (circleIntersectsWall(enemy.position, enemy.radius) && dist > 0.001f) {
                const Vector2f n = normalized(perpendicular(toward));
                const float sign = (randInt(rng_, 0, 1) == 0) ? 1.f : -1.f;
                const Vector2f nudged = enemy.position + n * (0.06f * sign);
                if (!circleIntersectsWall(nudged, enemy.radius)) enemy.position = nudged;
            }
        };

        // RANGED
        if (enemy.ranged) {
            const bool los = hasLineOfSight(enemy.position, player_.position);

            if (los) {
                Vector2f desired {0.f, 0.f};
                const float pr = enemy.preferredRange;

                if (dist > pr * 1.15f) desired = toward;
                else if (dist < pr * 0.85f) desired = -toward;
                else {
                    const Vector2f strafe = normalized(perpendicular(toward));
                    desired = strafe * ((randInt(rng_, 0, 1) == 0) ? 1.f : -1.f) * 0.35f;
                }

                moveSlide(desired);

                if (enemy.shootTimer <= 0.f && dist <= 18.f) {
                    enemy.shootTimer = enemy.shootInterval;
                    damagePlayer(enemy.shootDamage);
                }
            } else {
                // pathing toward player (distance field) with fallback
                Vector2f desired {0.f, 0.f};
                if (dist > 0.001f) {
                    const Vector2i cell {static_cast<int>(enemy.position.x), static_cast<int>(enemy.position.y)};
                    int bestDist = distanceField_[cell.y * kMapWidth + cell.x];
                    Vector2f candidate {0.f, 0.f};

                    if (bestDist >= 9999) {
                        candidate = toward;
                    } else {
                        for (const Vector2i step : {Vector2i{1,0}, {-1,0}, {0,1}, {0,-1}}) {
                            const int nx = cell.x + step.x;
                            const int ny = cell.y + step.y;
                            if (nx < 0 || ny < 0 || nx >= kMapWidth || ny >= kMapHeight) continue;
                            if (isWall(nx, ny)) continue;

                            const int d = distanceField_[ny * kMapWidth + nx];
                            if (d < bestDist) {
                                bestDist = d;
                                candidate = normalized({static_cast<float>(step.x), static_cast<float>(step.y)});
                            }
                        }
                        if (length(candidate) < 0.001f) candidate = toward;
                    }
                    desired = candidate;
                }
                moveSlide(desired);
            }

            continue;
        }

        // MELEE
        Vector2f desired {0.f, 0.f};
        if (dist > 0.001f) {
            if (hasLineOfSight(enemy.position, player_.position)) {
                desired = toward;
            } else {
                const Vector2i cell {static_cast<int>(enemy.position.x), static_cast<int>(enemy.position.y)};
                int bestDist = distanceField_[cell.y * kMapWidth + cell.x];
                Vector2f candidate {0.f, 0.f};

                if (bestDist >= 9999) {
                    candidate = toward;
                } else {
                    for (const Vector2i step : {Vector2i{1,0}, {-1,0}, {0,1}, {0,-1}}) {
                        const int nx = cell.x + step.x;
                        const int ny = cell.y + step.y;
                        if (nx < 0 || ny < 0 || nx >= kMapWidth || ny >= kMapHeight) continue;
                        if (isWall(nx, ny)) continue;

                        const int d = distanceField_[ny * kMapWidth + nx];
                        if (d < bestDist) {
                            bestDist = d;
                            candidate = normalized({static_cast<float>(step.x), static_cast<float>(step.y)});
                        }
                    }
                    if (length(candidate) < 0.001f) candidate = toward;
                }
                desired = candidate;
            }
        }

        moveSlide(desired);

        if (dist <= enemy.radius + 0.28f && enemy.contactCooldown <= 0.f) {
            enemy.contactCooldown = 0.75f;
            damagePlayer(enemy.contactDamage);
        }
    }
}
