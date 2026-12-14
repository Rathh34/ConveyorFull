#include <doctest/doctest.h>

#include "ConveyorCore/Layout.h"
#include "ConveyorCore/Simulation.h"
#include "TestUtils.h"

using namespace ConveyorCore;

namespace
{
void PlaceBelts(Layout& Grid, std::int32_t FromX, std::int32_t ToX, std::int32_t Y)
{
    for (std::int32_t X = FromX; X <= ToX; ++X)
    {
        REQUIRE(Grid.Place(X, Y, NodeKind::Segment, Direction::Right) == Result::Ok);
    }
}
}

TEST_CASE("A row of belts becomes one segment between its machines")
{
    Layout Grid(8, 1);
    REQUIRE(Grid.Place(0, 0, NodeKind::Source, Direction::Right) == Result::Ok);
    PlaceBelts(Grid, 1, 4, 0);
    REQUIRE(Grid.Place(5, 0, NodeKind::Sink, Direction::Right) == Result::Ok);

    const BuiltLayout Built = Grid.Build();
    const std::vector<Node>& Nodes = Built.Net.Nodes();
    REQUIRE(Nodes.size() == 3);

    const NodeIndex Src = Built.TileNode[Grid.TileIndex(0, 0)];
    const NodeIndex Belt = Built.TileNode[Grid.TileIndex(1, 0)];
    const NodeIndex Out = Built.TileNode[Grid.TileIndex(5, 0)];
    CHECK(Nodes[Belt].CellCount == 4);
    CHECK(Nodes[Src].Outputs[0].Node == Belt);
    CHECK(Nodes[Belt].Outputs[0].Node == Out);

    // Cells follow the belt, and each one knows its tile
    for (std::int32_t X = 1; X <= 4; ++X)
    {
        const CellIndex Cell = Built.TileCell[Grid.TileIndex(X, 0)];
        CHECK(Cell == Nodes[Belt].FirstCell + X - 1);
        CHECK(Built.CellTile[Cell] == Grid.TileIndex(X, 0));
    }
    CHECK(Built.TileCell[Grid.TileIndex(0, 0)] == InvalidIndex);
    CHECK(Built.TileNode[Grid.TileIndex(6, 0)] == InvalidIndex);
}

TEST_CASE("A segment follows its belts around a corner")
{
    Layout Grid(4, 3);
    PlaceBelts(Grid, 0, 1, 0);
    REQUIRE(Grid.Place(2, 0, NodeKind::Segment, Direction::Down) == Result::Ok);
    REQUIRE(Grid.Place(2, 1, NodeKind::Segment, Direction::Down) == Result::Ok);
    REQUIRE(Grid.Place(2, 2, NodeKind::Sink, Direction::Right) == Result::Ok);

    const BuiltLayout Built = Grid.Build();
    REQUIRE(Built.Net.Nodes().size() == 2);
    const NodeIndex Belt = Built.TileNode[Grid.TileIndex(0, 0)];
    CHECK(Built.Net.Nodes()[Belt].CellCount == 4);
    CHECK(Built.TileNode[Grid.TileIndex(2, 1)] == Belt);
    CHECK(Built.Net.Nodes()[Belt].Outputs[0].Node == Built.TileNode[Grid.TileIndex(2, 2)]);
}

TEST_CASE("A splitter sends ahead and to its clockwise side")
{
    Layout Grid(6, 3);
    REQUIRE(Grid.Place(0, 0, NodeKind::Source, Direction::Right) == Result::Ok);
    REQUIRE(Grid.Place(1, 0, NodeKind::Segment, Direction::Right) == Result::Ok);
    REQUIRE(Grid.Place(2, 0, NodeKind::Splitter, Direction::Right) == Result::Ok);
    REQUIRE(Grid.Place(3, 0, NodeKind::Segment, Direction::Right) == Result::Ok);
    REQUIRE(Grid.Place(2, 1, NodeKind::Segment, Direction::Down) == Result::Ok);

    const BuiltLayout Built = Grid.Build();
    const Node& Split = Built.Net.Nodes()[Built.TileNode[Grid.TileIndex(2, 0)]];
    CHECK(Split.Inputs[0].Node == Built.TileNode[Grid.TileIndex(1, 0)]);
    CHECK(Split.Outputs[0].Node == Built.TileNode[Grid.TileIndex(3, 0)]);
    CHECK(Split.Outputs[1].Node == Built.TileNode[Grid.TileIndex(2, 1)]);
    CHECK(Built.TileCell[Grid.TileIndex(2, 0)] == Split.FirstCell);
}

TEST_CASE("A merger numbers its inputs in reading order")
{
    Layout Grid(4, 2);
    REQUIRE(Grid.Place(2, 0, NodeKind::Segment, Direction::Down) == Result::Ok);
    REQUIRE(Grid.Place(1, 1, NodeKind::Segment, Direction::Right) == Result::Ok);
    REQUIRE(Grid.Place(2, 1, NodeKind::Merger, Direction::Right) == Result::Ok);
    REQUIRE(Grid.Place(3, 1, NodeKind::Segment, Direction::Right) == Result::Ok);

    BuildSettings Settings;
    Settings.MergerWeights = {3, 1};
    const BuiltLayout Built = Grid.Build(Settings);
    const Node& Merge = Built.Net.Nodes()[Built.TileNode[Grid.TileIndex(2, 1)]];
    CHECK(Merge.Inputs[0].Node == Built.TileNode[Grid.TileIndex(2, 0)]);
    CHECK(Merge.Inputs[1].Node == Built.TileNode[Grid.TileIndex(1, 1)]);
    CHECK(Merge.Outputs[0].Node == Built.TileNode[Grid.TileIndex(3, 1)]);
    CHECK(Merge.Weights[0] == 3);
    CHECK(Merge.Weights[1] == 1);
}

TEST_CASE("Two belts facing each other stay unlinked")
{
    Layout Grid(2, 1);
    REQUIRE(Grid.Place(0, 0, NodeKind::Segment, Direction::Right) == Result::Ok);
    REQUIRE(Grid.Place(1, 0, NodeKind::Segment, Direction::Left) == Result::Ok);

    const BuiltLayout Built = Grid.Build();
    REQUIRE(Built.Net.Nodes().size() == 2);
    CHECK_FALSE(Built.Net.Nodes()[0].Outputs[0].IsLinked());
    CHECK_FALSE(Built.Net.Nodes()[1].Outputs[0].IsLinked());
}

TEST_CASE("A closed ring of belts is one segment linked to itself")
{
    Layout Grid(2, 2);
    REQUIRE(Grid.Place(0, 0, NodeKind::Segment, Direction::Right) == Result::Ok);
    REQUIRE(Grid.Place(1, 0, NodeKind::Segment, Direction::Down) == Result::Ok);
    REQUIRE(Grid.Place(1, 1, NodeKind::Segment, Direction::Left) == Result::Ok);
    REQUIRE(Grid.Place(0, 1, NodeKind::Segment, Direction::Up) == Result::Ok);

    const BuiltLayout Built = Grid.Build();
    REQUIRE(Built.Net.Nodes().size() == 1);
    CHECK(Built.Net.Nodes()[0].CellCount == 4);
    CHECK(Built.Net.Nodes()[0].Outputs[0].Node == 0);
}

TEST_CASE("Tiles outside the grid are refused")
{
    Layout Grid(2, 2);
    CHECK(Grid.Place(2, 0, NodeKind::Segment, Direction::Right) == Result::OutOfGrid);
    CHECK(Grid.Place(0, -1, NodeKind::Segment, Direction::Right) == Result::OutOfGrid);
    CHECK(Grid.Clear(5, 5) == Result::OutOfGrid);
}

TEST_CASE("A built layout carries items from its source to its sink")
{
    Layout Grid(8, 1);
    REQUIRE(Grid.Place(0, 0, NodeKind::Source, Direction::Right) == Result::Ok);
    PlaceBelts(Grid, 1, 4, 0);
    REQUIRE(Grid.Place(5, 0, NodeKind::Sink, Direction::Right) == Result::Ok);

    Simulation Sim(Grid.Build().Net);
    Run(Sim, 20);
    CHECK(Sim.Consumed() > 0);
}
