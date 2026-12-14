#include <doctest/doctest.h>

#include "ConveyorCore/Types.h"

using namespace ConveyorCore;

TEST_CASE("Port counts match each node kind")
{
    CHECK(InputCount(NodeKind::Source) == 0);
    CHECK(OutputCount(NodeKind::Source) == 1);
    CHECK(InputCount(NodeKind::Sink) == 1);
    CHECK(OutputCount(NodeKind::Sink) == 0);
    CHECK(InputCount(NodeKind::Segment) == 1);
    CHECK(OutputCount(NodeKind::Segment) == 1);
    CHECK(InputCount(NodeKind::Splitter) == 1);
    CHECK(OutputCount(NodeKind::Splitter) == 2);
    CHECK(InputCount(NodeKind::Merger) == 2);
    CHECK(OutputCount(NodeKind::Merger) == 1);
}
