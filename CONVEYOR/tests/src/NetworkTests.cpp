#include <doctest/doctest.h>

#include "ConveyorCore/Network.h"

using namespace ConveyorCore;

TEST_CASE("Segments own contiguous cell ranges")
{
    Network Net;
    const NodeIndex A = Net.AddSegment(3);
    const NodeIndex B = Net.AddSegment(5);

    CHECK(Net.Nodes()[A].FirstCell == 0);
    CHECK(Net.Nodes()[A].CellCount == 3);
    CHECK(Net.Nodes()[B].FirstCell == 3);
    CHECK(Net.Nodes()[B].CellCount == 5);
    CHECK(Net.CellCount() == 8);
}

TEST_CASE("Empty segment is refused")
{
    Network Net;
    CHECK(Net.AddSegment(0) == InvalidIndex);
    CHECK(Net.Nodes().empty());
}

TEST_CASE("Machines own no cells and keep their period")
{
    Network Net;
    const NodeIndex Src = Net.AddSource(4);
    const NodeIndex Belt = Net.AddSegment(3);
    const NodeIndex Out = Net.AddSink(2);

    CHECK(Net.Nodes()[Src].CellCount == 0);
    CHECK(Net.Nodes()[Src].Period == 4);
    CHECK(Net.Nodes()[Out].CellCount == 0);
    CHECK(Net.Nodes()[Out].Period == 2);
    CHECK(Net.Nodes()[Belt].FirstCell == 0);
    CHECK(Net.CellCount() == 3);

    CHECK(Net.AddSource(0) == InvalidIndex);
    CHECK(Net.AddSink(0) == InvalidIndex);
}

TEST_CASE("Source feeds a segment that feeds a sink")
{
    Network Net;
    const NodeIndex Src = Net.AddSource();
    const NodeIndex Belt = Net.AddSegment(3);
    const NodeIndex Out = Net.AddSink();

    CHECK(Net.Link(Src, 0, Belt, 0) == Result::Ok);
    CHECK(Net.Link(Belt, 0, Out, 0) == Result::Ok);

    // A source has no input and a sink has no output
    CHECK(Net.Link(Belt, 0, Src, 0) == Result::InvalidPort);
    CHECK(Net.Link(Out, 0, Belt, 0) == Result::InvalidPort);
}

TEST_CASE("Link connects both ends")
{
    Network Net;
    const NodeIndex A = Net.AddSegment(2);
    const NodeIndex B = Net.AddSegment(2);

    REQUIRE(Net.Link(A, 0, B, 0) == Result::Ok);
    CHECK(Net.Nodes()[A].Outputs[0].Node == B);
    CHECK(Net.Nodes()[B].Inputs[0].Node == A);
}

TEST_CASE("Bad links are refused")
{
    Network Net;
    const NodeIndex A = Net.AddSegment(2);
    const NodeIndex B = Net.AddSegment(2);
    const NodeIndex C = Net.AddSegment(2);

    CHECK(Net.Link(A, 0, 42, 0) == Result::InvalidNode);
    CHECK(Net.Link(A, 1, B, 0) == Result::InvalidPort);

    REQUIRE(Net.Link(A, 0, B, 0) == Result::Ok);
    CHECK(Net.Link(A, 0, C, 0) == Result::PortAlreadyLinked);
    CHECK(Net.Link(C, 0, B, 0) == Result::PortAlreadyLinked);
}
