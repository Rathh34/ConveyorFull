#include "Scenarios.h"

using namespace ConveyorCore;

namespace
{
/* Belts from (X, Y) for Count tiles, each facing the way the line goes */
void PlaceRun(Layout& Grid, std::int32_t X, std::int32_t Y, Direction Facing, std::int32_t Count)
{
    for (std::int32_t i = 0; i < Count; ++i)
    {
        Grid.Place(X + i * StepX(Facing), Y + i * StepY(Facing), NodeKind::Segment, Facing);
    }
}
}

namespace Scenarios
{
Layout MakeY(std::int32_t Width, std::int32_t Height)
{
    Layout Grid(Width, Height);
    Grid.Place(27, 12, NodeKind::Source, Direction::Right);
    PlaceRun(Grid, 28, 12, Direction::Right, 9);
    Grid.Place(37, 12, NodeKind::Splitter, Direction::Right);

    PlaceRun(Grid, 38, 12, Direction::Right, 12);
    Grid.Place(50, 12, NodeKind::Sink, Direction::Right);

    PlaceRun(Grid, 37, 13, Direction::Down, 3);
    PlaceRun(Grid, 37, 16, Direction::Right, 15);
    Grid.Place(52, 16, NodeKind::Sink, Direction::Right);
    return Grid;
}

Layout MakeLoop(std::int32_t Width, std::int32_t Height)
{
    Layout Grid(Width, Height);
    Grid.Place(27, 10, NodeKind::Source, Direction::Right);
    PlaceRun(Grid, 28, 10, Direction::Right, 4);
    Grid.Place(32, 10, NodeKind::Merger, Direction::Right);
    PlaceRun(Grid, 33, 10, Direction::Right, 10);
    Grid.Place(43, 10, NodeKind::Splitter, Direction::Right);

    PlaceRun(Grid, 44, 10, Direction::Right, 6);
    Grid.Place(50, 10, NodeKind::Sink, Direction::Right);

    // Back to the merger, around the bottom
    PlaceRun(Grid, 43, 11, Direction::Down, 4);
    PlaceRun(Grid, 43, 15, Direction::Left, 11);
    PlaceRun(Grid, 32, 15, Direction::Up, 5);
    return Grid;
}

Layout MakeMerger(std::int32_t Width, std::int32_t Height)
{
    Layout Grid(Width, Height);
    Grid.Place(37, 6, NodeKind::Source, Direction::Down);
    PlaceRun(Grid, 37, 7, Direction::Down, 5);

    Grid.Place(27, 12, NodeKind::Source, Direction::Right);
    PlaceRun(Grid, 28, 12, Direction::Right, 9);

    Grid.Place(37, 12, NodeKind::Merger, Direction::Right);
    PlaceRun(Grid, 38, 12, Direction::Right, 12);
    Grid.Place(50, 12, NodeKind::Sink, Direction::Right);
    return Grid;
}
}
