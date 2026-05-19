#pragma once

#include <SFML/Graphics.hpp>

#include <array>
#include <string>
#include <unordered_map>

class BitmapText {
public:
    BitmapText();

    void draw(sf::RenderTarget& target, const std::string& text, sf::Vector2f position, float scale,
              sf::Color color) const;
    void drawWrapped(sf::RenderTarget& target, const std::string& text, sf::FloatRect bounds, float scale,
                     sf::Color color) const;
    sf::Vector2f measure(const std::string& text, float scale) const;

private:
    const std::array<std::uint8_t, 7>& glyph(char character) const;

    std::unordered_map<char, std::array<std::uint8_t, 7>> glyphs_;
    mutable sf::RectangleShape pixel_;
};
