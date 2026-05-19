#include "Game.h"

#include <algorithm>
#include <cstdint>
#include <sstream>

namespace {
float clampf(float v, float lo, float hi) { return std::max(lo, std::min(hi, v)); }

float lerp(float a, float b, float t) { return a + (b - a) * t; }

sf::Color blend(const sf::Color& a, const sf::Color& b, float t)
{
    t = clampf(t, 0.f, 1.f);
    return sf::Color(
        static_cast<std::uint8_t>(lerp(static_cast<float>(a.r), static_cast<float>(b.r), t)),
        static_cast<std::uint8_t>(lerp(static_cast<float>(a.g), static_cast<float>(b.g), t)),
        static_cast<std::uint8_t>(lerp(static_cast<float>(a.b), static_cast<float>(b.b), t)),
        static_cast<std::uint8_t>(lerp(static_cast<float>(a.a), static_cast<float>(b.a), t)));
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

void Game::renderHud()
{
    // Crosshair
    sf::RectangleShape cross;
    cross.setFillColor(hitMarkerTimer_ > 0.f ? sf::Color(255, 230, 120) : sf::Color(240, 240, 240, 180));
    cross.setSize({7.f, 1.f});
    cross.setPosition({static_cast<float>(kRenderWidth) / 2.f - 3.f, static_cast<float>(kRenderHeight) / 2.f});
    worldTexture_.draw(cross);

    cross.setSize({1.f, 7.f});
    cross.setPosition({static_cast<float>(kRenderWidth) / 2.f, static_cast<float>(kRenderHeight) / 2.f - 3.f});
    worldTexture_.draw(cross);

    // Damage overlay
    if (damageFlashTimer_ > 0.f) {
        sf::RectangleShape overlay;
        overlay.setPosition({0.f, 0.f});
        overlay.setSize({static_cast<float>(kRenderWidth), static_cast<float>(kRenderHeight)});
        overlay.setFillColor(sf::Color(
            255, 60, 60, static_cast<std::uint8_t>(90.f * clampf(damageFlashTimer_ / 0.25f, 0.f, 1.f))));
        worldTexture_.draw(overlay);
    }

    // Health bar
    const float healthT = (player_.maxHealth <= 0.f) ? 0.f : clampf(player_.health / player_.maxHealth, 0.f, 1.f);
    sf::RectangleShape bar;
    bar.setPosition({6.f, static_cast<float>(kRenderHeight) - 10.f});
    bar.setSize({120.f, 5.f});
    bar.setFillColor(sf::Color(30, 30, 36, 210));
    worldTexture_.draw(bar);

    bar.setSize({120.f * healthT, 5.f});
    bar.setFillColor(blend(sf::Color(230, 80, 80), sf::Color(90, 230, 140), healthT));
    worldTexture_.draw(bar);

    // Weapon + ammo
    const auto& weapon = weapons_[static_cast<std::size_t>(player_.activeWeapon)];
    const std::string weaponLine =
        weaponLabel(player_.activeWeapon) + "  " + std::to_string(weapon.ammoInClip) + "/" + std::to_string(weapon.stats.clipSize);
    bitmapText_.draw(worldTexture_, weaponLine, {6.f, static_cast<float>(kRenderHeight) - 22.f}, 1.f,
                     weaponColor(weapon.stats.weaponClass));

    // XP / wave / level
    std::ostringstream top;
    top << "WAVE " << std::min(currentWave_, 20) << "/20  LVL " << player_.level;
    bitmapText_.draw(worldTexture_, top.str(), {6.f, 6.f}, 1.f, sf::Color(240, 240, 240));

    const float xpT = (player_.xpToNext <= 0.f) ? 0.f : clampf(player_.xp / player_.xpToNext, 0.f, 1.f);
    bar.setPosition({6.f, 18.f});
    bar.setSize({120.f, 4.f});
    bar.setFillColor(sf::Color(30, 30, 36, 210));
    worldTexture_.draw(bar);

    bar.setSize({120.f * xpT, 4.f});
    bar.setFillColor(sf::Color(140, 210, 250, 230));
    worldTexture_.draw(bar);

    if (waveBannerTimer_ > 0.f) {
        const sf::Color c = sf::Color(
            255, 230, 140, static_cast<std::uint8_t>(220.f * clampf(waveBannerTimer_ / 1.2f, 0.f, 1.f)));
        bitmapText_.draw(worldTexture_, "INCOMING WAVE " + std::to_string(std::min(currentWave_, 20)), {86.f, 36.f}, 1.2f, c);
    }

    if (statusMessageTimer_ > 0.f && !statusMessage_.empty()) {
        const sf::Color c = sf::Color(
            255, 255, 255, static_cast<std::uint8_t>(230.f * clampf(statusMessageTimer_ / 1.f, 0.f, 1.f)));
        bitmapText_.draw(worldTexture_, statusMessage_, {6.f, static_cast<float>(kRenderHeight) - 34.f}, 1.f, c);
    }

    // Synergy list
    const auto synergies = activeSynergyNames();
    float y = 6.f;
    for (const auto& name : synergies) {
        bitmapText_.draw(worldTexture_, name,
                         {static_cast<float>(kRenderWidth) - 6.f - bitmapText_.measure(name, 1.f).x, y},
                         1.f, sf::Color(255, 190, 120));
        y += 9.f;
        if (y > 50.f) break;
    }
}

void Game::renderMiniMap()
{
    constexpr float scale = 2.f;
    sf::RectangleShape cell;
    cell.setSize({scale, scale});

    const int viewRadius = 9;
    const sf::Vector2i center {static_cast<int>(player_.position.x), static_cast<int>(player_.position.y)};

    for (int dy = -viewRadius; dy <= viewRadius; ++dy) {
        for (int dx = -viewRadius; dx <= viewRadius; ++dx) {
            const int x = center.x + dx;
            const int y = center.y + dy;
            if (x < 0 || y < 0 || x >= kMapWidth || y >= kMapHeight) continue;

            cell.setPosition({6.f + static_cast<float>(dx + viewRadius) * scale,
                              30.f + static_cast<float>(dy + viewRadius) * scale});
            cell.setFillColor(isWall(x, y) ? sf::Color(60, 60, 70, 210) : sf::Color(18, 18, 22, 180));
            worldTexture_.draw(cell);
        }
    }

    // player
    cell.setPosition({6.f + static_cast<float>(viewRadius) * scale, 30.f + static_cast<float>(viewRadius) * scale});
    cell.setFillColor(sf::Color(240, 240, 240));
    worldTexture_.draw(cell);

    // enemies
    for (const auto& enemy : enemies_) {
        if (!enemy.alive) continue;
        const sf::Vector2f rel = enemy.position - player_.position;
        if (std::abs(rel.x) > static_cast<float>(viewRadius) || std::abs(rel.y) > static_cast<float>(viewRadius)) continue;

        cell.setPosition({6.f + static_cast<float>(viewRadius) * scale + rel.x * scale,
                          30.f + static_cast<float>(viewRadius) * scale + rel.y * scale});
        cell.setFillColor(enemy.boss ? sf::Color(250, 110, 110)
                                     : (enemy.ranged ? sf::Color(140, 220, 250) : sf::Color(240, 190, 130)));
        worldTexture_.draw(cell);
    }
}

void Game::renderUpgradeDraft()
{
    sf::RectangleShape overlay;
    overlay.setPosition({0.f, 0.f});
    overlay.setSize({static_cast<float>(kWindowWidth), static_cast<float>(kWindowHeight)});
    overlay.setFillColor(sf::Color(0, 0, 0, 170));
    window_.draw(overlay);

    bitmapText_.draw(window_, "LEVEL UP - CHOOSE AN UPGRADE (1-3)", {80.f, 70.f}, 2.f, sf::Color(255, 240, 210));

    const sf::FloatRect cardBounds({80.f, 130.f}, {1120.f, 155.f});
    for (std::size_t i = 0; i < offeredUpgrades_.size(); ++i) {
        const UpgradeId id = offeredUpgrades_[i];
        const auto& def = upgrades_[static_cast<std::size_t>(id)];

        sf::RectangleShape card;
        card.setPosition({cardBounds.position.x,
                          cardBounds.position.y + static_cast<float>(i) * (cardBounds.size.y + 18.f)});
        card.setSize({cardBounds.size.x, cardBounds.size.y});
        card.setFillColor(sf::Color(20, 20, 26, 220));
        card.setOutlineThickness(2.f);
        card.setOutlineColor(def.synergy ? sf::Color(255, 190, 120) : sf::Color(120, 120, 140));
        window_.draw(card);

        const std::string head = std::to_string(static_cast<int>(i + 1)) + ". " + def.name + "  (" +
                                 std::to_string(upgradeStacks(id)) + "/" + std::to_string(def.maxStacks) + ")";
        bitmapText_.draw(window_, head, {card.getPosition().x + 18.f, card.getPosition().y + 18.f}, 1.6f, sf::Color(240, 240, 240));

        bitmapText_.drawWrapped(window_, def.description,
                                sf::FloatRect({card.getPosition().x + 18.f, card.getPosition().y + 48.f},
                                              {card.getSize().x - 36.f, card.getSize().y - 60.f}),
                                1.3f, sf::Color(200, 200, 210));
    }
}

void Game::renderEndingOverlay(const std::string& title, const std::string& subtitle, const sf::Color& color)
{
    sf::RectangleShape overlay;
    overlay.setPosition({0.f, 0.f});
    overlay.setSize({static_cast<float>(kWindowWidth), static_cast<float>(kWindowHeight)});
    overlay.setFillColor(sf::Color(0, 0, 0, 190));
    window_.draw(overlay);

    bitmapText_.draw(window_, title,
                     {static_cast<float>(kWindowWidth) * 0.5f - bitmapText_.measure(title, 4.f).x * 0.5f, 220.f},
                     4.f, color);

    bitmapText_.draw(window_, subtitle,
                     {static_cast<float>(kWindowWidth) * 0.5f - bitmapText_.measure(subtitle, 1.8f).x * 0.5f, 320.f},
                     1.8f, sf::Color(235, 235, 235));

    bitmapText_.draw(window_, "KILLS: " + std::to_string(player_.kills),
                     {static_cast<float>(kWindowWidth) * 0.5f - 70.f, 360.f}, 1.6f, sf::Color(235, 235, 235));
}

void Game::renderWeaponOverlay()
{
    // ── Class metadata ─────────────────────────────────────────────────────────
    struct ClassInfo {
        const char* className;
        const char* role;
        sf::Color   accent;
        sf::Color   dim;
    };

    static constexpr ClassInfo kClassInfo[] = {
        { "VANGUARD",     "MELEE SPECIALIST",   { 235, 214, 140, 255 }, { 180, 150,  70, 255 } },
        { "RANGER",       "ASSAULT SPECIALIST", { 140, 220, 250, 255 }, {  60, 160, 200, 255 } },
        { "SHARPSHOOTER", "SNIPER SPECIALIST",  { 190, 160, 255, 255 }, { 130,  90, 220, 255 } },
        { "BREACHER",     "SHOTGUN SPECIALIST", { 255, 170, 120, 255 }, { 200, 100,  50, 255 } },
    };

    const int classIdx  = static_cast<int>(selectedClass_);
    const ClassInfo& ci = kClassInfo[classIdx];

    // ── Panel geometry (window-space, bottom-right) ────────────────────────────
    constexpr float kPanelW = 240.f;
    constexpr float kPanelH = 80.f;
    const float     kPanelX = static_cast<float>(kWindowWidth)  - kPanelW - 18.f;
    const float     kPanelY = static_cast<float>(kWindowHeight) - kPanelH - 18.f;

    sf::RectangleShape panel;
    panel.setPosition({ kPanelX, kPanelY });
    panel.setSize({ kPanelW, kPanelH });
    panel.setFillColor(sf::Color(14, 14, 20, 210));
    panel.setOutlineThickness(2.f);
    panel.setOutlineColor(ci.accent);
    window_.draw(panel);

    // Left accent stripe
    sf::RectangleShape stripe;
    stripe.setPosition({ kPanelX, kPanelY });
    stripe.setSize({ 4.f, kPanelH });
    stripe.setFillColor(ci.accent);
    window_.draw(stripe);

    // ── Class name & role ──────────────────────────────────────────────────────
    bitmapText_.draw(window_, ci.className,
                     { kPanelX + 14.f, kPanelY + 10.f },
                     1.8f, ci.accent);

    bitmapText_.draw(window_, ci.role,
                     { kPanelX + 14.f, kPanelY + 30.f },
                     1.2f, sf::Color(180, 180, 200));

    // ── Class-specific stat line ───────────────────────────────────────────────
    std::string statLine;
    const WeaponState& aw = weapons_[static_cast<std::size_t>(player_.activeWeapon)];

    switch (selectedClass_) {
    case PlayerClass::Vanguard: {
        // Melee: show HP pool and weapon range
        const int hp    = static_cast<int>(player_.health);
        const int maxHp = static_cast<int>(player_.maxHealth);
        statLine = "HP " + std::to_string(hp) + "/" + std::to_string(maxHp)
                 + "  RNG " + std::to_string(static_cast<int>(aw.stats.range));
        break;
    }
    case PlayerClass::Ranger: {
        // Assault: show rounds-per-second and reload time
        const int rps = static_cast<int>(1.f / std::max(0.01f, aw.stats.fireInterval) + 0.5f);
        const int relDs = static_cast<int>(aw.stats.reloadDuration * 10.f);
        statLine = "RPS " + std::to_string(rps)
                 + "  RELOAD " + std::to_string(relDs / 10)
                 + "." + std::to_string(relDs % 10) + "S";
        break;
    }
    case PlayerClass::Sharpshooter: {
        // Sniper: show crit % and pierce depth
        const int critPct = static_cast<int>(aw.stats.critChance * 100.f);
        statLine = "CRIT " + std::to_string(critPct) + "%"
                 + "  PIERCE " + std::to_string(aw.stats.pierce);
        break;
    }
    case PlayerClass::Breacher: {
        // Shotgun: show pellet count and spread angle
        const int spread = static_cast<int>(aw.stats.spreadDegrees + 0.5f);
        statLine = "PELLETS " + std::to_string(aw.stats.pellets)
                 + "  SPR " + std::to_string(spread) + "DEG";
        break;
    }
    }

    bitmapText_.draw(window_, statLine,
                     { kPanelX + 14.f, kPanelY + 52.f },
                     1.1f, ci.dim);

    // ── Active buff badge (berserk / any class) ────────────────────────────────
    if (berserkTimer_ > 0.f) {
        const std::string badge = "BERSERK!";
        const float bx = kPanelX + kPanelW - bitmapText_.measure(badge, 1.2f).x - 10.f;
        bitmapText_.draw(window_, badge, { bx, kPanelY + 10.f },
                         1.2f, sf::Color(255, 80, 80));
    }
}
void Game::renderMainMenu()
{
    sf::RectangleShape overlay;
    overlay.setPosition({0.f, 0.f});
    overlay.setSize({static_cast<float>(kWindowWidth), static_cast<float>(kWindowHeight)});
    overlay.setFillColor(sf::Color(0, 0, 0, 220));
    window_.draw(overlay);

    bitmapText_.draw(window_, "DUNGEON FRONTLINE", {80.f, 80.f}, 3.2f, sf::Color(255, 240, 210));
    bitmapText_.draw(window_, "CHOOSE CLASS (ENTER)  |  1-4 QUICK SELECT", {80.f, 140.f}, 1.4f, sf::Color(200, 200, 210));

    struct Item { const char* name; const char* desc; PlayerClass cls; };
    const Item items[] = {
        {"1. VANGUARD",     "HIGH HP  |  IRON CLEAVER  (HEAVY MELEE, CLEAVE)", PlayerClass::Vanguard},
        {"2. RANGER",       "FAST RELOAD  |  VIPER SMG  (HIGH FIRE RATE)",     PlayerClass::Ranger},
        {"3. SHARPSHOOTER", "HIGH CRIT  |  LONGWATCH MR  (BOLT MARKSMAN)",     PlayerClass::Sharpshooter},
        {"4. BREACHER",     "CLOSE POWER  |  HELLMOUTH DB  (DOUBLE BARREL)",   PlayerClass::Breacher},
    };

    float y = 190.f;
    for (int i = 0; i < 4; ++i) {
        const bool isChosen = (selectedClass_ == items[i].cls);
        const bool isCursor = (menuSelection_ == i);

        const sf::Color c = isCursor ? sf::Color(255, 210, 140) : (isChosen ? sf::Color(170, 235, 170) : sf::Color(235, 235, 235));
        bitmapText_.draw(window_, items[i].name, {100.f, y}, 1.8f, c);
        bitmapText_.draw(window_, items[i].desc, {120.f, y + 22.f}, 1.2f, sf::Color(190, 190, 200));
        y += 70.f;
    }

    const bool startCursor = (menuSelection_ == 4);
    bitmapText_.draw(window_, startCursor ? "> START RUN <" : "START RUN", {100.f, y + 20.f}, 2.2f,
                     startCursor ? sf::Color(255, 210, 140) : sf::Color(235, 235, 235));
}
