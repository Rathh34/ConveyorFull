#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

#include "ConveyorCore/Actions.h"
#include "ConveyorCore/Network.h"
#include "ConveyorCore/Types.h"

namespace ConveyorCore
{
inline constexpr const char* Version = "v1";

enum class TickMode : std::uint8_t
{
    /* Every node is looked at on every tick */
    Full,
    /* Only nodes that may move are looked at, the others sleep until a neighbour wakes them */
    Active,
};

class Simulation
{
public:
    /* InvalidIndex as From spawns a new item, as To consumes it */
    struct Move
    {
        CellIndex From = InvalidIndex;
        CellIndex To = InvalidIndex;
        /* Junction whose turn changes to NextTurn once this move is applied */
        NodeIndex Junction = InvalidIndex;
        PortIndex NextTurn = 0;
        /* Set when the move loses a merger arbitration, it is then skipped */
        bool bCancelled = false;
    };

    explicit Simulation(Network InNetwork = {});

    /* Decides every transfer from the state at the start of the tick, then applies them all at once */
    void Tick();

    const Network& GetNetwork() const { return m_Network; }
    std::uint64_t TickCount() const { return m_TickCount; }
    /* Item in each cell, EmptyItem when free */
    const std::vector<ItemId>& Cells() const { return m_Cells; }

    std::uint32_t Produced() const { return m_NextItem - 1; }
    std::uint32_t Consumed() const { return m_Consumed; }

    /* Moves of the last tick, cancelled ones included */
    const std::vector<Move>& LastMoves() const { return m_Moves; }
    /* Cells looked at while deciding the last tick */
    std::uint32_t CellsVisited() const { return m_CellsVisited; }
    /* Items a merger took from one input since the start */
    std::uint32_t MergerTaken(NodeIndex Merger, PortIndex Input) const { return m_Taken[Merger][Input]; }

    /* Stops or restarts a source or a sink. InvalidNode if Machine is not one */
    Result SetRunning(NodeIndex Machine, bool bRunning);
    bool IsRunning(NodeIndex Machine) const { return m_Running[Machine] != 0; }

    /* Actions run at the start of their tick, before any move is decided. Actions on the same tick keep their order */
    void SetScript(std::vector<Action> Script);

    /* Both modes give the same state on every tick, only the work done differs */
    void SetMode(TickMode Mode);
    TickMode Mode() const { return m_Mode; }

    /* FNV-1a over everything that decides the next ticks, two runs match when their hashes do */
    std::uint64_t StateHash() const;

    /* Takes over counters and mode from Previous. Each map gives, per cell or node of this network, its index in Previous or InvalidIndex */
    void CarryOver(const Simulation& Previous, const std::vector<CellIndex>& PreviousCell, const std::vector<NodeIndex>& PreviousNode);

private:
    /* Runs every scripted action due by the current tick */
    void RunDueActions();
    void DecideMoves();
    /* Proposes the moves of one node. True if it must be looked at again next tick */
    bool DecideNode(NodeIndex Index);
    /* Both inputs of a merger may claim its cell, only the one whose turn it is keeps its move */
    void ArbitrateMergers();
    void ApplyMoves();

    /* Adds a move for the item in From, or a new one when From is InvalidIndex, leaving through Out. False if it can't leave */
    bool ProposeMove(CellIndex From, const PortRef& Out, NodeIndex Junction = InvalidIndex, PortIndex NextTurn = 0);

    /* Where an item leaving through Out goes: a free cell, or InvalidIndex when a ready sink takes it. False if it can't leave */
    bool FindTarget(const PortRef& Out, CellIndex& OutTarget) const;

    bool IsFree(CellIndex Cell) const { return m_Cells[Cell] == EmptyItem; }

    /* A machine acts on ticks that are a multiple of its period, and only while it runs */
    bool IsMachineReady(NodeIndex Machine) const
    {
        return m_Running[Machine] && m_TickCount % static_cast<std::uint64_t>(m_Network.Nodes()[Machine].Period) == 0;
    }

    /* Queues a node for the next decide, active mode only */
    void Wake(NodeIndex Index);
    void WakeAll();
    /* A freed cell lets the node that feeds it move again */
    void WakeFeeder(CellIndex FreedCell);

    Network m_Network;
    std::vector<ItemId> m_Cells;
    std::vector<Move> m_Moves;
    /* Round-robin turn of each junction, the port it tries first */
    std::vector<PortIndex> m_Turns;
    /* Mergers only, items the input on turn has taken in a row */
    std::vector<std::int32_t> m_Streaks;

    /* 1 while a machine runs, unused for the other nodes */
    std::vector<std::uint8_t> m_Running;

    /* Index in m_Moves of the move each merger input proposed this tick, InvalidIndex when none */
    std::vector<std::array<std::int32_t, 2>> m_Requests;
    std::vector<std::array<std::uint32_t, 2>> m_Taken;
    std::vector<NodeIndex> m_Mergers;

    std::vector<Action> m_Script;
    /* Index of the next scripted action to run */
    std::size_t m_NextAction = 0;

    TickMode m_Mode = TickMode::Full;
    /* Node that owns each cell */
    std::vector<NodeIndex> m_CellNode;
    /* Nodes decided this tick, and nodes queued for the next one with their flag */
    std::vector<NodeIndex> m_Active;
    std::vector<NodeIndex> m_Woken;
    std::vector<std::uint8_t> m_IsWoken;
    /* Set while deciding a node held back only by a sink that isn't ready yet */
    bool m_bWaitingOnSink = false;

    std::uint64_t m_TickCount = 0;
    ItemId m_NextItem = 1;
    std::uint32_t m_Consumed = 0;
    std::uint32_t m_CellsVisited = 0;
};
}
