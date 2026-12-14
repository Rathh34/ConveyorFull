#include <doctest/doctest.h>

#include <vector>

#include "ConveyorCore/Factory.h"
#include "TestUtils.h"

using namespace ConveyorCore;

namespace
{
/* Source at (0, 1), belts from (1, 1) to (5, 1), sink at (6, 1), on an 8 x 3 grid */
Factory MakeSourceToSinkRow()
{
    Factory Line(8, 3);
    REQUIRE(Line.Place(0, 1, NodeKind::Source, Direction::Right) == Result::Ok);
    for (std::int32_t X = 1; X <= 5; ++X)
    {
        REQUIRE(Line.Place(X, 1, NodeKind::Segment, Direction::Right) == Result::Ok);
    }
    REQUIRE(Line.Place(6, 1, NodeKind::Sink, Direction::Right) == Result::Ok);
    return Line;
}

/* Item on each tile, EmptyItem where there is none */
std::vector<ItemId> ItemsByTile(const Factory& Target)
{
    std::vector<ItemId> Items;
    for (const CellIndex Cell : Target.Built().TileCell)
    {
        Items.push_back(Cell == InvalidIndex ? EmptyItem : Target.Sim().Cells()[Cell]);
    }
    return Items;
}
}

TEST_CASE("A factory runs the grid it was given")
{
    Factory Line = MakeSourceToSinkRow();
    Run(Line, 20);
    CHECK(Line.Sim().Consumed() > 0);
    CheckNoItemLostOrDuplicated(Line.Sim());
}

TEST_CASE("Editing the grid keeps every item on its tile")
{
    Factory Line = MakeSourceToSinkRow();
    Run(Line, 5);
    const std::vector<ItemId> Before = ItemsByTile(Line);
    const std::uint64_t Tick = Line.Sim().TickCount();
    const std::uint32_t Produced = Line.Sim().Produced();
    REQUIRE(Produced > 0);

    // A new belt off to the side, then a splitter in the middle of the line
    REQUIRE(Line.Place(3, 2, NodeKind::Segment, Direction::Down) == Result::Ok);
    REQUIRE(Line.Place(3, 1, NodeKind::Splitter, Direction::Right) == Result::Ok);

    CHECK(ItemsByTile(Line) == Before);
    CHECK(Line.Sim().TickCount() == Tick);
    CHECK(Line.Sim().Produced() == Produced);
    CheckNoItemLostOrDuplicated(Line.Sim());
}

TEST_CASE("Removing an occupied tile is refused and changes nothing")
{
    Factory Line = MakeSourceToSinkRow();
    Run(Line, 3);
    REQUIRE(Line.IsOccupied(1, 1));
    const std::uint64_t Before = Line.Sim().StateHash();

    CHECK(Line.Remove(1, 1) == Result::SegmentOccupied);
    CHECK(Line.Grid().At(1, 1).bPlaced);
    CHECK(Line.Sim().StateHash() == Before);
    CHECK(ItemsByTile(Line)[Line.Grid().TileIndex(1, 1)] != EmptyItem);
}

TEST_CASE("Removing a free tile cuts the line without losing items")
{
    Factory Line = MakeSourceToSinkRow();
    Run(Line, 3);
    REQUIRE_FALSE(Line.IsOccupied(5, 1));
    const std::vector<ItemId> Before = ItemsByTile(Line);

    CHECK(Line.Remove(5, 1) == Result::Ok);
    CHECK_FALSE(Line.Grid().At(5, 1).bPlaced);
    CHECK(ItemsByTile(Line) == Before);

    // Nothing reaches the sink any more, the items pile up before the gap
    Run(Line, 40);
    CHECK(Line.Sim().Consumed() == 0);
    CHECK(Line.IsOccupied(4, 1));
    CheckNoItemLostOrDuplicated(Line.Sim());
}

TEST_CASE("A machine can't replace a tile that holds an item")
{
    Factory Line = MakeSourceToSinkRow();
    Run(Line, 3);
    REQUIRE(Line.IsOccupied(1, 1));
    const std::uint64_t Before = Line.Sim().StateHash();

    CHECK(Line.Place(1, 1, NodeKind::Sink, Direction::Right) == Result::SegmentOccupied);
    CHECK(Line.Grid().At(1, 1).Kind == NodeKind::Segment);
    CHECK(Line.Sim().StateHash() == Before);
}

TEST_CASE("Items are conserved while the grid is edited under them")
{
    Factory Line = MakeSourceToSinkRow();
    for (int i = 0; i < 200; ++i)
    {
        Line.Tick();
        // Refused whenever the tile is busy, so the line keeps opening and closing
        if (i % 7 == 0)
        {
            Line.Remove(4, 1);
        }
        if (i % 7 == 3)
        {
            Line.Place(4, 1, NodeKind::Segment, Direction::Right);
        }
        CheckNoItemLostOrDuplicated(Line.Sim());
    }
    CHECK(Line.Sim().Consumed() > 0);
}

TEST_CASE("A stopped machine stays stopped through an edit")
{
    Factory Line = MakeSourceToSinkRow();
    REQUIRE(Line.SetRunning(6, 1, false) == Result::Ok);
    REQUIRE(Line.Place(3, 2, NodeKind::Segment, Direction::Down) == Result::Ok);

    CHECK_FALSE(Line.Sim().IsRunning(Line.Built().TileNode[Line.Grid().TileIndex(6, 1)]));
    Run(Line, 30);
    CHECK(Line.Sim().Consumed() == 0);
}

TEST_CASE("Only machine tiles can be stopped")
{
    Factory Line = MakeSourceToSinkRow();
    CHECK(Line.SetRunning(2, 1, false) == Result::InvalidNode);
    CHECK(Line.SetRunning(0, 0, false) == Result::InvalidNode);
    CHECK(Line.SetRunning(9, 9, false) == Result::OutOfGrid);
}

TEST_CASE("Source period applies to the running factory")
{
    Factory Line = MakeSourceToSinkRow();
    BuildSettings Settings = Line.Settings();
    Settings.SourcePeriod = 5;
    Line.SetSettings(Settings);
    Run(Line, 50);
    CHECK(Line.Sim().Produced() == 10);
}

TEST_CASE("A factory tells where each item was before the tick")
{
    Factory Line = MakeSourceToSinkRow();
    const Layout& Grid = Line.Grid();

    // The first item comes out of the source tile
    Line.Tick();
    const CellIndex First = Line.Built().TileCell[Grid.TileIndex(1, 1)];
    CHECK(Line.CameFrom()[First] == Grid.TileIndex(0, 1));

    // Then it moves one belt further, and the tile it left is free
    Line.Tick();
    const CellIndex Second = Line.Built().TileCell[Grid.TileIndex(2, 1)];
    CHECK(Line.CameFrom()[Second] == Grid.TileIndex(1, 1));
    CHECK(Line.CameFrom()[First] == InvalidIndex);

    // An edit moves cells around, so the trail is dropped
    REQUIRE(Line.Place(3, 2, NodeKind::Segment, Direction::Down) == Result::Ok);
    for (const std::int32_t Tile : Line.CameFrom())
    {
        CHECK(Tile == InvalidIndex);
    }
}
