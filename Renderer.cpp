#include "Game.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <sstream>
#include <vector>

namespace {
constexpr float kPi = 3.14159265358979323846f;

float clampf(float v, float lo, float hi) { return std::max(lo, std::min(hi, v)); }

float lengthV(const sf::Vector2f& v) { return std::sqrt(v.x * v.x + v.y * v.y); }

float wrapAngle(float angle)
{
    while (angle < -kPi) angle += 2.f * kPi;
    while (angle > kPi) angle -= 2.f * kPi;
    return angle;
}

float degToRad(float degrees) { return degrees * (kPi / 180.f); }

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
} // namespace

// ─────────────────────────────────────────────────────────────────────────────
//  Top-level render dispatcher
// ─────────────────────────────────────────────────────────────────────────────
void Game::render()
{
    window_.clear(sf::Color(34, 24, 18));

    renderWorld();
    window_.draw(worldSprite_);

    if (scene_ == SceneState::MainMenu) {
        renderMainMenu();
        window_.display();
        return;
    }

    if (scene_ == SceneState::UpgradeDraft) renderUpgradeDraft();

    if (scene_ == SceneState::Victory)
        renderEndingOverlay("VICTORY", "WARFRONT SECURED. PRESS ENTER TO REDEPLOY.", sf::Color(70, 220, 120));
    if (scene_ == SceneState::Defeat)
        renderEndingOverlay("DEFEAT", "YOU FELL IN THE DUNGEON. PRESS ENTER TO REDEPLOY.", sf::Color(240, 90, 90));

    window_.display();
}

// ─────────────────────────────────────────────────────────────────────────────
//  renderWorld  — raycaster + billboards + decals + gun
// ─────────────────────────────────────────────────────────────────────────────
void Game::renderWorld()
{
    worldTexture_.clear(sf::Color(28, 20, 16));

    // ── Ceiling / floor ───────────────────────────────────────────────────────
    const float fov = degToRad(66.f);
    const sf::Vector2f playerDir {std::cos(player_.angle), std::sin(player_.angle)};
    const sf::Vector2f plane {-playerDir.y * std::tan(fov / 2.f), playerDir.x * std::tan(fov / 2.f)};

    const float horizon = clampf(static_cast<float>(kRenderHeight) * 0.5f + player_.pitch * 60.f,
                                 0.f, static_cast<float>(kRenderHeight));

    sf::RectangleShape rect;

    rect.setPosition({0.f, 0.f});
    rect.setSize({static_cast<float>(kRenderWidth), horizon});
    rect.setFillColor(sf::Color(58, 40, 28));
    worldTexture_.draw(rect);

    rect.setPosition({0.f, horizon});
    rect.setSize({static_cast<float>(kRenderWidth), static_cast<float>(kRenderHeight) - horizon});
    rect.setFillColor(sf::Color(44, 30, 22));
    worldTexture_.draw(rect);

    // ── Raycaster walls ───────────────────────────────────────────────────────
    for (int x = 0; x < kRenderWidth; ++x) {
        const float cameraX = 2.f * static_cast<float>(x) / static_cast<float>(kRenderWidth) - 1.f;
        const sf::Vector2f rayDir = playerDir + plane * cameraX;

        sf::Vector2i mapPos {static_cast<int>(player_.position.x), static_cast<int>(player_.position.y)};
        const sf::Vector2f deltaDist {
            std::abs(1.f / (rayDir.x == 0.f ? 0.0001f : rayDir.x)),
            std::abs(1.f / (rayDir.y == 0.f ? 0.0001f : rayDir.y))};

        sf::Vector2i step;
        sf::Vector2f sideDist;

        if (rayDir.x < 0.f) { step.x = -1; sideDist.x = (player_.position.x - static_cast<float>(mapPos.x)) * deltaDist.x; }
        else                 { step.x =  1; sideDist.x = (static_cast<float>(mapPos.x + 1) - player_.position.x) * deltaDist.x; }

        if (rayDir.y < 0.f) { step.y = -1; sideDist.y = (player_.position.y - static_cast<float>(mapPos.y)) * deltaDist.y; }
        else                 { step.y =  1; sideDist.y = (static_cast<float>(mapPos.y + 1) - player_.position.y) * deltaDist.y; }

        bool hit = false; int side = 0; int cellValue = 1;
        for (int iter = 0; iter < 128 && !hit; ++iter) {
            if (sideDist.x < sideDist.y) { sideDist.x += deltaDist.x; mapPos.x += step.x; side = 0; }
            else                         { sideDist.y += deltaDist.y; mapPos.y += step.y; side = 1; }

            if (mapPos.x < 0 || mapPos.y < 0 || mapPos.x >= kMapWidth || mapPos.y >= kMapHeight) { hit = true; cellValue = 1; }
            else if (isWall(mapPos.x, mapPos.y)) { hit = true; cellValue = mapCell(mapPos.x, mapPos.y); }
        }

        float perpWallDist = (side == 0) ? (sideDist.x - deltaDist.x) : (sideDist.y - deltaDist.y);
        perpWallDist = std::max(0.0001f, perpWallDist);
        depthBuffer_[static_cast<std::size_t>(x)] = perpWallDist;

        const int lineHeight = static_cast<int>(static_cast<float>(kRenderHeight) / perpWallDist);
        int drawStart = -lineHeight / 2 + static_cast<int>(horizon);
        int drawEnd   =  lineHeight / 2 + static_cast<int>(horizon);
        drawStart = std::max(0, drawStart);
        drawEnd   = std::min(kRenderHeight - 1, drawEnd);

        sf::Color wall = (cellValue == 2) ? sf::Color(150, 120, 90) : sf::Color(115, 115, 125);
        if (cellValue == 3) wall = sf::Color(95, 140, 160);
        if (cellValue == 4) wall = sf::Color(150, 95, 140);
        if (side == 1) wall = blend(wall, sf::Color::Black, 0.35f);
        wall = blend(wall, sf::Color::Black, clampf((perpWallDist - 2.f) / 22.f, 0.f, 0.8f));

        rect.setPosition({static_cast<float>(x), static_cast<float>(drawStart)});
        rect.setSize({1.f, static_cast<float>(drawEnd - drawStart + 1)});
        rect.setFillColor(wall);
        worldTexture_.draw(rect);
    }

    // ── Death decals (floor-projected billboards) ─────────────────────────────
    // Rendered before enemy sprites so they appear under enemies
    for (const auto& decal : decals_) {
        const sf::Vector2f rel = decal.position - player_.position;
        const float dist = std::max(0.001f, lengthV(rel));

        const float angleTo = std::atan2(rel.y, rel.x);
        const float diff = wrapAngle(angleTo - player_.angle);
        if (std::abs(diff) > fov * 0.65f) continue;

        const float screenX =
            (static_cast<float>(kRenderWidth) / 2.f) * (1.f + std::tan(diff) / std::tan(fov / 2.f));

        // Project onto floor: decal sits flat on the floor so it uses the
        // floor row corresponding to this world-space distance.
        // We compute the screen-y of the "foot" (floor level) at this dist.
        const float floorScreenY = horizon + static_cast<float>(kRenderHeight) / dist * 0.5f;

        // Decal half-size in screen pixels (world tile is 1×1 so divide by dist)
        const float decalSize = clampf(static_cast<float>(kRenderHeight) / dist * 0.6f, 4.f, 40.f);

        // Choose texture
        const sf::Texture* tex = nullptr;
        switch (decal.type) {
            case DecalType::MeleeDeath:  tex = &decalMeleeTex_;  break;
            case DecalType::RangedDeath: tex = &decalRangedTex_; break;
            case DecalType::BossDeath:   tex = &decalBossTex_;   break;
        }

        if (!tex) continue;
        const sf::Vector2u ts = tex->getSize();
        if (ts.x == 0 || ts.y == 0) continue;

        // Wall-occlusion: only draw if depth allows
        const int cxi = static_cast<int>(screenX);
        if (cxi < 0 || cxi >= kRenderWidth) continue;
        if (depthBuffer_[static_cast<std::size_t>(cxi)] < dist - 0.05f) continue;

        sf::Sprite decalSprite(*tex);
        decalSprite.setOrigin({static_cast<float>(ts.x) * 0.5f, static_cast<float>(ts.y) * 0.5f});
        decalSprite.setPosition({screenX, floorScreenY});
        decalSprite.setScale({decalSize / static_cast<float>(ts.x),
                              decalSize / static_cast<float>(ts.y)});

        const auto alpha = static_cast<std::uint8_t>(clampf(decal.alpha, 0.f, 1.f) * 200.f);
        decalSprite.setColor(sf::Color(255, 255, 255, alpha));
        worldTexture_.draw(decalSprite);
    }

    // ── Enemy billboards ───────────────────────────────────────────────────────
    std::vector<std::pair<float, std::size_t>> sorted;
    sorted.reserve(enemies_.size());
    for (std::size_t i = 0; i < enemies_.size(); ++i) {
        if (!enemies_[i].alive) continue;
        sorted.push_back({lengthV(enemies_[i].position - player_.position), i});
    }
    std::sort(sorted.begin(), sorted.end(), [](auto a, auto b) { return a.first > b.first; });

    sf::Sprite enemySprite(enemyMeleeTex_);

    for (const auto& [distRaw, idx] : sorted) {
        const EnemyState& enemy = enemies_[idx];
        const float dist = std::max(0.001f, distRaw);

        const sf::Vector2f rel = enemy.position - player_.position;
        const float angleTo = std::atan2(rel.y, rel.x);
        const float diff = wrapAngle(angleTo - player_.angle);
        if (std::abs(diff) > fov * 0.6f) continue;

        const float screenX =
            (static_cast<float>(kRenderWidth) / 2.f) * (1.f + std::tan(diff) / std::tan(fov / 2.f));

        const float spriteH = (static_cast<float>(kRenderHeight) / dist) * 0.72f * enemy.scale;
        const float spriteW = spriteH;
        const float top = horizon - spriteH * 0.5f;

        // Pick texture: boss gets its own texture, otherwise melee/ranged
        const sf::Texture* tex;
        if (enemy.boss || enemy.type == EnemyType::Juggernaut) {
            tex = &enemyBossTex_;
        } else {
            tex = enemy.ranged ? &enemyRangedTex_ : &enemyMeleeTex_;
        }

        const sf::Vector2u texSize = tex->getSize();
        if (texSize.x == 0 || texSize.y == 0) continue;

        enemySprite.setTexture(*tex, true);
        enemySprite.setOrigin({0.5f, static_cast<float>(texSize.y)});

        // Hit-flash tint
        const sf::Color tint = (enemy.hitFlash > 0.f) ? sf::Color(255, 180, 180) : sf::Color::White;
        enemySprite.setColor(tint);

        const float leftF = screenX - spriteW * 0.5f;
        const int left  = static_cast<int>(std::floor(leftF));
        const int right = static_cast<int>(std::floor(screenX + spriteW * 0.5f));

        for (int x = left; x <= right; ++x) {
            if (x < 0 || x >= kRenderWidth) continue;
            if (depthBuffer_[static_cast<std::size_t>(x)] < dist - 0.05f) continue;

            const float u = (static_cast<float>(x) - leftF) / spriteW;
            if (u < 0.f || u > 1.f) continue;

            const int texX = std::clamp(static_cast<int>(u * static_cast<float>(texSize.x)), 0,
                                        static_cast<int>(texSize.x) - 1);

            enemySprite.setTextureRect(sf::IntRect({texX, 0}, {1, static_cast<int>(texSize.y)}));
            enemySprite.setPosition({static_cast<float>(x), top + spriteH});
            enemySprite.setScale({1.f, spriteH / static_cast<float>(texSize.y)});
            worldTexture_.draw(enemySprite);
        }
    }

    renderHud();
    if (showMiniMap_) renderMiniMap();

    // Gun sprite drawn last, on top of HUD elements
    renderGunSprite();

    worldTexture_.display();
}

// ─────────────────────────────────────────────────────────────────────────────
//  Animated gun / muzzle flash
// ─────────────────────────────────────────────────────────────────────────────
void Game::renderGunSprite()
{
    // Choose the right gun texture for the active weapon
    const sf::Texture* gunTex = nullptr;
    switch (static_cast<WeaponClass>(player_.activeWeapon)) {
    case WeaponClass::Melee:   gunTex = &gunMeleeTex_;   break;
    case WeaponClass::Assault: gunTex = &gunAssaultTex_; break;
    case WeaponClass::Sniper:  gunTex = &gunSniperTex_;  break;
    case WeaponClass::Shotgun: gunTex = &gunShotgunTex_; break;
    default: return;
    }

    // --- Compute animation offsets ---
    const float recoilNorm = gunRecoilTimer_ > 0.f ? gunRecoilTimer_ / 0.12f : 0.f;
    const float recoilY = -8.f * recoilNorm * (1.f - recoilNorm) * 4.f;
    const float recoilX =  2.f * recoilNorm;

    const float bobY = std::sin(movementBob_) * 2.0f;
    const float bobX = std::cos(movementBob_ * 0.5f) * 1.2f;

    const float swayX = gunSwayX_;
    const float swayY = gunSwayY_;

    const float baseX = static_cast<float>(kRenderWidth)  * 0.72f + swayX + bobX + recoilX;
    const float baseY = static_cast<float>(kRenderHeight) * 0.88f + swayY + bobY + recoilY;

    const sf::Vector2u ts = gunTex->getSize();

    if (ts.x == 0 || ts.y == 0) {
        // --- Fallback: draw a solid coloured rectangle so the gun slot is never empty ---
        sf::Color fallbackCol;
        switch (static_cast<WeaponClass>(player_.activeWeapon)) {
        case WeaponClass::Melee:   fallbackCol = sf::Color(235, 214, 140); break;
        case WeaponClass::Assault: fallbackCol = sf::Color(140, 220, 250); break;
        case WeaponClass::Sniper:  fallbackCol = sf::Color(190, 160, 255); break;
        case WeaponClass::Shotgun: fallbackCol = sf::Color(255, 170, 120); break;
        default:                   fallbackCol = sf::Color(200, 200, 200); break;
        }
        // Simple gun-shaped pair of rectangles (barrel + grip)
        sf::RectangleShape barrel({30.f, 8.f});
        barrel.setFillColor(fallbackCol);
        barrel.setOrigin({15.f, 8.f});
        barrel.setPosition({baseX - 4.f, baseY - 22.f});
        worldTexture_.draw(barrel);

        sf::RectangleShape grip({14.f, 20.f});
        grip.setFillColor(sf::Color(
            static_cast<std::uint8_t>(fallbackCol.r * 0.7f),
            static_cast<std::uint8_t>(fallbackCol.g * 0.7f),
            static_cast<std::uint8_t>(fallbackCol.b * 0.7f)));
        grip.setOrigin({7.f, 0.f});
        grip.setPosition({baseX - 4.f, baseY - 14.f});
        worldTexture_.draw(grip);

        // Muzzle flash on fallback gun too
        if (muzzleFlashTimer_ > 0.f) {
            const float flashAlpha = clampf(muzzleFlashTimer_ / 0.06f, 0.f, 1.f);
            sf::CircleShape flash(7.f);
            flash.setFillColor(sf::Color(255, 230, 80, static_cast<std::uint8_t>(flashAlpha * 220.f)));
            flash.setOrigin({7.f, 7.f});
            flash.setPosition({baseX + 12.f, baseY - 26.f});
            worldTexture_.draw(flash);
        }
        return;
    }

    // --- Normal path: real texture loaded ---
    const float targetH = static_cast<float>(kRenderHeight) * 0.38f;
    const float scale   = targetH / static_cast<float>(ts.y);

    sf::Sprite gunSprite(*gunTex);
    gunSprite.setOrigin({static_cast<float>(ts.x) * 0.5f, static_cast<float>(ts.y)});
    gunSprite.setPosition({baseX, baseY});
    gunSprite.setScale({scale, scale});
    worldTexture_.draw(gunSprite);

    // --- Muzzle flash ---
    if (muzzleFlashTimer_ > 0.f) {
        const sf::Vector2u mts = muzzleFlashTex_.getSize();
        if (mts.x > 0 && mts.y > 0) {
            const float muzzleOffX = 0.f;
            const float muzzleOffY = -static_cast<float>(ts.y) * scale;

            sf::Sprite flashSprite(muzzleFlashTex_);
            flashSprite.setOrigin({static_cast<float>(mts.x) * 0.5f, static_cast<float>(mts.y) * 0.5f});
            flashSprite.setPosition({baseX + muzzleOffX, baseY + muzzleOffY});

            const float flashScale = scale * 1.8f;
            flashSprite.setScale({flashScale, flashScale});

            const float flashAlpha = clampf(muzzleFlashTimer_ / 0.06f, 0.f, 1.f);
            flashSprite.setColor(sf::Color(255, 220, 120,
                                           static_cast<std::uint8_t>(flashAlpha * 230.f)));
            worldTexture_.draw(flashSprite);
        } else {
            // Fallback circle flash when muzzle texture is also missing
            const float flashAlpha = clampf(muzzleFlashTimer_ / 0.06f, 0.f, 1.f);
            sf::CircleShape flash(7.f * scale);
            flash.setFillColor(sf::Color(255, 230, 80, static_cast<std::uint8_t>(flashAlpha * 220.f)));
            flash.setOrigin({7.f * scale, 7.f * scale});
            flash.setPosition({baseX, baseY - static_cast<float>(ts.y) * scale});
            worldTexture_.draw(flash);
        }
    }
}

