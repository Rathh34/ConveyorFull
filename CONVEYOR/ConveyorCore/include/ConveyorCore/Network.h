#pragma once

#include <array>
#include <cstdint>
#include <vector>

#include "ConveyorCore/Types.h"

namespace ConveyorCore
{
/* One end of a link, unlinked while Node is InvalidIndex */
struct PortRef
{
    NodeIndex Node = InvalidIndex;
    PortIndex Port = 0;

    bool IsLinked() const { return Node != InvalidIndex; }
};

struct Node
{
    NodeKind Kind = NodeKind::Segment;
    /* Range of this node in the flat cell array */
    CellIndex FirstCell = 0;
    std::int32_t CellCount = 0;
    /* Machines only, ticks between two items produced or consumed */
    std::int32_t Period = 1;
    /* Mergers only, items taken in a row from each input before the turn passes */
    std::array<std::int32_t, MaxPorts> Weights = {1, 1};
    /* Upstream end of each input, downstream end of each output */
    std::array<PortRef, MaxPorts> Inputs;
    std::array<PortRef, MaxPorts> Outputs;
};

/* Topology only, item positions live in the simulation */
class Network
{
public:
    /* Adds a queue of Length cells, InvalidIndex if Length < 1 */
    NodeIndex AddSegment(std::int32_t Length);

    /* Machines own no cells, they write to or read from the segment they are linked to. InvalidIndex if Period < 1 */
    NodeIndex AddSource(std::int32_t Period = 1);
    NodeIndex AddSink(std::int32_t Period = 1);

    /* One buffer cell that sends each item to output 0 or 1 */
    NodeIndex AddSplitter();

    /* One buffer cell fed by input 0 or 1. Each input gets Weight items in a row when both wait, InvalidIndex if a weight is < 1 */
    NodeIndex AddMerger(std::int32_t Weight0 = 1, std::int32_t Weight1 = 1);

    /* Connects output OutPort of From to input InPort of To */
    Result Link(NodeIndex From, PortIndex OutPort, NodeIndex To, PortIndex InPort);

    const std::vector<Node>& Nodes() const { return m_Nodes; }
    std::int32_t CellCount() const { return m_CellCount; }

private:
    NodeIndex AddNode(NodeKind Kind, std::int32_t CellCount, std::int32_t Period = 1);
    bool IsValid(NodeIndex Index) const { return Index >= 0 && Index < static_cast<NodeIndex>(m_Nodes.size()); }

    std::vector<Node> m_Nodes;
    std::int32_t m_CellCount = 0;
};
}
