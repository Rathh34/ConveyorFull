#pragma once

#include <cstdint>
#include <vector>

#include <SFML/Graphics.hpp>

#include "ConveyorCore/Factory.h"

inline constexpr float TileSize = 32.f;

/* Draws a factory, it only reads the simulation */
class View
{
public:
    /* Forgets which tiles were blocked, call after the grid changed */
    void Reset(const ConveyorCore::Factory& Target);

    /* Call after each tick, counts how long each item has been waiting */
    void OnTick(const ConveyorCore::Factory& Target);

    /* Alpha is how far we are between the last tick and the next, 0 to 1 */
    void Draw(sf::RenderTarget& Canvas, const ConveyorCore::Factory& Target, float Alpha, float FrameSeconds);

    /* Faint tile under the mouse, showing what a click would place */
    void DrawGhost(sf::RenderTarget& Canvas, std::int32_t X, std::int32_t Y, ConveyorCore::NodeKind Kind, ConveyorCore::Direction Facing);

    /* Blinks a tile red, for an edit that was refused */
    void Flash(std::int32_t X, std::int32_t Y);

    /* Tiles whose item hasn't moved for a while */
    int BlockedCount() const { return m_BlockedCount; }

private:
    /* Per tile, ticks in a row its item stayed put */
    std::vector<int> m_Stalled;
    int m_BlockedCount = 0;

    sf::Vector2f m_FlashCenter;
    float m_FlashLeft = 0.f;

    /* Rebuilt every frame and drawn in one call each */
    sf::VertexArray m_Tiles{sf::PrimitiveType::Triangles};
    sf::VertexArray m_Items{sf::PrimitiveType::Triangles};
};
