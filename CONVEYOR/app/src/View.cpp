#include "View.h"

#include <cstddef>

using namespace ConveyorCore;

namespace
{
/* An item on a packed belt waits one tick out of two, longer than that means it is stuck */
constexpr int BlockedAfterTicks = 2;
constexpr float FlashSeconds = 0.3f;

const sf::Color BeltColor(58, 58, 64);
const sf::Color BlockedColor(125, 45, 45);
const sf::Color SourceColor(60, 150, 70);
const sf::Color SinkColor(215, 130, 40);
const sf::Color StoppedColor(90, 90, 96);
const sf::Color SplitterColor(60, 110, 200);
const sf::Color MergerColor(135, 90, 200);
const sf::Color ArrowColor(200, 200, 210, 110);

const sf::Color ItemColors[] = {
    {240, 200, 70}, {90, 200, 230}, {235, 110, 110}, {130, 220, 130}, {230, 140, 220}, {240, 160, 80}, {160, 170, 250}, {220, 220, 220},
};

sf::Vector2f TileCenter(std::int32_t X, std::int32_t Y)
{
    return {(static_cast<float>(X) + 0.5f) * TileSize, (static_cast<float>(Y) + 0.5f) * TileSize};
}

sf::Vector2f TileCenter(const Layout& Grid, std::int32_t Tile)
{
    return TileCenter(Tile % Grid.Width(), Tile / Grid.Width());
}

void AppendSquare(sf::VertexArray& Out, sf::Vector2f Center, float HalfSize, sf::Color Color)
{
    const sf::Vector2f A(Center.x - HalfSize, Center.y - HalfSize);
    const sf::Vector2f B(Center.x + HalfSize, Center.y - HalfSize);
    const sf::Vector2f C(Center.x + HalfSize, Center.y + HalfSize);
    const sf::Vector2f D(Center.x - HalfSize, Center.y + HalfSize);
    for (const sf::Vector2f Corner : {A, B, C, A, C, D})
    {
        Out.append({Corner, Color});
    }
}

/* Small triangle pointing where items leave */
void AppendArrow(sf::VertexArray& Out, sf::Vector2f Center, Direction Facing, float Size, sf::Color Color)
{
    const sf::Vector2f Forward(static_cast<float>(StepX(Facing)), static_cast<float>(StepY(Facing)));
    const sf::Vector2f Side(-Forward.y, Forward.x);
    Out.append({Center + Forward * Size, Color});
    Out.append({Center - Forward * Size * 0.5f + Side * Size, Color});
    Out.append({Center - Forward * Size * 0.5f - Side * Size, Color});
}

void AppendTile(sf::VertexArray& Out, sf::Vector2f Center, const Tile& Current, sf::Color Color)
{
    AppendSquare(Out, Center, TileSize * 0.5f - 1.f, Color);
    if (Current.Kind == NodeKind::Sink)
    {
        return;
    }
    if (Current.Kind == NodeKind::Splitter)
    {
        // One arrow per output, pushed toward the edge it leaves through
        for (const Direction Facing : {Current.Facing, Clockwise(Current.Facing)})
        {
            const sf::Vector2f Offset(static_cast<float>(StepX(Facing)) * 7.f, static_cast<float>(StepY(Facing)) * 7.f);
            AppendArrow(Out, Center + Offset, Facing, 5.f, ArrowColor);
        }
        return;
    }
    AppendArrow(Out, Center, Current.Facing, 7.f, ArrowColor);
}

sf::Color TileColor(const Tile& Current, bool bRunning, bool bBlocked)
{
    switch (Current.Kind)
    {
    case NodeKind::Source: return bRunning ? SourceColor : StoppedColor;
    case NodeKind::Sink: return bRunning ? SinkColor : StoppedColor;
    case NodeKind::Splitter: return bBlocked ? BlockedColor : SplitterColor;
    case NodeKind::Merger: return bBlocked ? BlockedColor : MergerColor;
    default: return bBlocked ? BlockedColor : BeltColor;
    }
}
}

void View::Reset(const Factory& Target)
{
    m_Stalled.assign(Target.Grid().Tiles().size(), 0);
    m_BlockedCount = 0;
}

void View::OnTick(const Factory& Target)
{
    const std::vector<std::int32_t>& CellTile = Target.Built().CellTile;
    m_BlockedCount = 0;
    for (std::size_t Cell = 0; Cell < CellTile.size(); ++Cell)
    {
        int& Stalled = m_Stalled[CellTile[Cell]];
        const bool bStayed = Target.Sim().Cells()[Cell] != EmptyItem && Target.CameFrom()[Cell] == InvalidIndex;
        Stalled = bStayed ? Stalled + 1 : 0;
        m_BlockedCount += Stalled >= BlockedAfterTicks ? 1 : 0;
    }
}

void View::Draw(sf::RenderTarget& Canvas, const Factory& Target, float Alpha, float FrameSeconds)
{
    const Layout& Grid = Target.Grid();
    const BuiltLayout& Built = Target.Built();
    const std::vector<Tile>& Tiles = Grid.Tiles();

    m_Tiles.clear();
    for (std::int32_t Index = 0; Index < static_cast<std::int32_t>(Tiles.size()); ++Index)
    {
        if (!Tiles[Index].bPlaced)
        {
            continue;
        }
        const NodeIndex Node = Built.TileNode[Index];
        const bool bRunning = Node != InvalidIndex && Target.Sim().IsRunning(Node);
        const bool bBlocked = m_Stalled[Index] >= BlockedAfterTicks;
        AppendTile(m_Tiles, TileCenter(Grid, Index), Tiles[Index], TileColor(Tiles[Index], bRunning, bBlocked));
    }

    if (m_FlashLeft > 0.f)
    {
        m_FlashLeft -= FrameSeconds;
        AppendSquare(m_Tiles, m_FlashCenter, TileSize * 0.5f, sf::Color(255, 40, 40, 200));
    }

    m_Items.clear();
    const std::vector<ItemId>& Cells = Target.Sim().Cells();
    const std::vector<std::int32_t>& CameFrom = Target.CameFrom();
    for (std::size_t Cell = 0; Cell < Cells.size(); ++Cell)
    {
        if (Cells[Cell] == EmptyItem)
        {
            continue;
        }
        const sf::Vector2f Now = TileCenter(Grid, Built.CellTile[Cell]);
        const sf::Vector2f Before = CameFrom[Cell] != InvalidIndex ? TileCenter(Grid, CameFrom[Cell]) : Now;
        AppendSquare(m_Items, Before + (Now - Before) * Alpha, 8.f, ItemColors[Cells[Cell] % std::size(ItemColors)]);
    }

    Canvas.draw(m_Tiles);
    Canvas.draw(m_Items);
}

void View::DrawGhost(sf::RenderTarget& Canvas, std::int32_t X, std::int32_t Y, NodeKind Kind, Direction Facing)
{
    const Tile Ghost{true, Kind, Facing};
    sf::Color Color = TileColor(Ghost, true, false);
    Color.a = 120;

    sf::VertexArray Shape(sf::PrimitiveType::Triangles);
    AppendTile(Shape, TileCenter(X, Y), Ghost, Color);
    Canvas.draw(Shape);
}

void View::Flash(std::int32_t X, std::int32_t Y)
{
    m_FlashCenter = TileCenter(X, Y);
    m_FlashLeft = FlashSeconds;
}
