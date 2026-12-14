#pragma once

#include <cstdint>

namespace ConveyorCore
{
/* Unique id handed out by a source, never reused */
using ItemId = std::uint32_t;
/* Value of a cell that holds nothing */
inline constexpr ItemId EmptyItem = 0;

/* Index into the flat cell array shared by every node */
using CellIndex = std::int32_t;
using NodeIndex = std::int32_t;
inline constexpr std::int32_t InvalidIndex = -1;

/* Input or output slot of a node, only junctions use slot 1 */
using PortIndex = std::uint8_t;
inline constexpr PortIndex MaxPorts = 2;

enum class NodeKind : std::uint8_t
{
    /* Queue of cells, one item each */
    Segment,
    /* Machine that spawns items */
    Source,
    /* Machine that consumes items */
    Sink,
    /* One input, two outputs */
    Splitter,
    /* Two inputs, one output */
    Merger,
};

/* Core never throws so it can run inside Unreal, every fallible call returns one of these */
enum class Result : std::uint8_t
{
    Ok,
    InvalidNode,
    InvalidPort,
    PortAlreadyLinked,
    /* A tile can't be removed or replaced while it holds an item, so no item is ever lost */
    SegmentOccupied,
    OutOfGrid,
};

/* Inputs and outputs per kind, the network checks links against these */
constexpr PortIndex InputCount(NodeKind Kind)
{
    switch (Kind)
    {
    case NodeKind::Source: return 0;
    case NodeKind::Merger: return 2;
    default: return 1;
    }
}

constexpr PortIndex OutputCount(NodeKind Kind)
{
    switch (Kind)
    {
    case NodeKind::Sink: return 0;
    case NodeKind::Splitter: return 2;
    default: return 1;
    }
}
}
