#include <doctest/doctest.h>

#include <cstdint>
#include <initializer_list>

#include "ConveyorCore/Simulation.h"
#include "TestUtils.h"

using namespace ConveyorCore;

namespace
{
/* Source -> belts of the given lengths -> Sink */
Network MakeBeltLine(std::int32_t SourcePeriod, std::initializer_list<std::int32_t> BeltLengths, std::int32_t SinkPeriod)
{
    Network Net;
    NodeIndex Previous = Net.AddSource(SourcePeriod);
    for (const std::int32_t Length : BeltLengths)
    {
        const NodeIndex Belt = Net.AddSegment(Length);
        REQUIRE(Net.Link(Previous, 0, Belt, 0) == Result::Ok);
        Previous = Belt;
    }
    REQUIRE(Net.Link(Previous, 0, Net.AddSink(SinkPeriod), 0) == Result::Ok);
    return Net;
}
}

TEST_CASE("Items are conserved on a free flowing line")
{
    Simulation Sim(MakeBeltLine(2, {5, 4, 3}, 1));
    for (int i = 0; i < 300; ++i)
    {
        Sim.Tick();
        CheckNoItemLostOrDuplicated(Sim);
    }
    CHECK(Sim.Consumed() > 0);
}

TEST_CASE("Items are conserved when a slow sink backs the line up")
{
    // The sink eats one item every 5 ticks, the source tries every tick, so the line fills up
    Simulation Sim(MakeBeltLine(1, {6, 6}, 5));
    for (int i = 0; i < 300; ++i)
    {
        Sim.Tick();
        CheckNoItemLostOrDuplicated(Sim);
    }
    CHECK(Sim.Consumed() > 0);
}

TEST_CASE("Items are conserved when nothing consumes them")
{
    // Line without a sink, it fills and the source stops producing
    Network Net;
    const NodeIndex Src = Net.AddSource();
    const NodeIndex Belt = Net.AddSegment(8);
    REQUIRE(Net.Link(Src, 0, Belt, 0) == Result::Ok);

    Simulation Sim(Net);
    for (int i = 0; i < 100; ++i)
    {
        Sim.Tick();
        CheckNoItemLostOrDuplicated(Sim);
    }
    CHECK(Sim.Consumed() == 0);
    CHECK(Sim.Produced() == 8);
}
