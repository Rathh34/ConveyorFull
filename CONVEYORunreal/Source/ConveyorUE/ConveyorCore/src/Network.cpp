#include "ConveyorCore/Network.h"

namespace ConveyorCore
{
NodeIndex Network::AddSegment(std::int32_t Length)
{
    if (Length < 1)
    {
        return InvalidIndex;
    }
    return AddNode(NodeKind::Segment, Length);
}

NodeIndex Network::AddSource(std::int32_t Period)
{
    if (Period < 1)
    {
        return InvalidIndex;
    }
    return AddNode(NodeKind::Source, 0, Period);
}

NodeIndex Network::AddSink(std::int32_t Period)
{
    if (Period < 1)
    {
        return InvalidIndex;
    }
    return AddNode(NodeKind::Sink, 0, Period);
}

NodeIndex Network::AddSplitter()
{
    return AddNode(NodeKind::Splitter, 1);
}

NodeIndex Network::AddMerger(std::int32_t Weight0, std::int32_t Weight1)
{
    if (Weight0 < 1 || Weight1 < 1)
    {
        return InvalidIndex;
    }
    const NodeIndex Merger = AddNode(NodeKind::Merger, 1);
    m_Nodes[Merger].Weights = {Weight0, Weight1};
    return Merger;
}

Result Network::Link(NodeIndex From, PortIndex OutPort, NodeIndex To, PortIndex InPort)
{
    if (!IsValid(From) || !IsValid(To))
    {
        return Result::InvalidNode;
    }

    Node& Upstream = m_Nodes[From];
    Node& Downstream = m_Nodes[To];
    if (OutPort >= OutputCount(Upstream.Kind) || InPort >= InputCount(Downstream.Kind))
    {
        return Result::InvalidPort;
    }
    if (Upstream.Outputs[OutPort].IsLinked() || Downstream.Inputs[InPort].IsLinked())
    {
        return Result::PortAlreadyLinked;
    }

    Upstream.Outputs[OutPort] = {To, InPort};
    Downstream.Inputs[InPort] = {From, OutPort};
    return Result::Ok;
}

NodeIndex Network::AddNode(NodeKind Kind, std::int32_t CellCount, std::int32_t Period)
{
    Node NewNode;
    NewNode.Kind = Kind;
    NewNode.FirstCell = m_CellCount;
    NewNode.CellCount = CellCount;
    NewNode.Period = Period;

    // Cells are handed out in creation order so each node owns a contiguous range
    m_CellCount += CellCount;
    m_Nodes.push_back(NewNode);
    return static_cast<NodeIndex>(m_Nodes.size()) - 1;
}
}
