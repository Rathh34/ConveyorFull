#include "ConveyorCore/Simulation.h"

#include <algorithm>
#include <utility>

namespace ConveyorCore
{
namespace
{
constexpr std::uint64_t FnvOffset = 14695981039346656037ull;
constexpr std::uint64_t FnvPrime = 1099511628211ull;

// Byte by byte so the hash doesn't depend on the platform's endianness
void HashValue(std::uint64_t& Hash, std::uint64_t Value)
{
    for (int Byte = 0; Byte < 8; ++Byte)
    {
        Hash ^= (Value >> (Byte * 8)) & 0xFF;
        Hash *= FnvPrime;
    }
}
}

Simulation::Simulation(Network InNetwork)
    : m_Network(std::move(InNetwork))
    , m_Cells(static_cast<std::size_t>(m_Network.CellCount()), EmptyItem)
    , m_Turns(m_Network.Nodes().size(), 0)
    , m_Streaks(m_Network.Nodes().size(), 0)
    , m_Running(m_Network.Nodes().size(), 1)
    , m_Requests(m_Network.Nodes().size(), {InvalidIndex, InvalidIndex})
    , m_Taken(m_Network.Nodes().size(), {0, 0})
    , m_CellNode(static_cast<std::size_t>(m_Network.CellCount()), InvalidIndex)
    , m_IsWoken(m_Network.Nodes().size(), 0)
{
    const std::vector<Node>& Nodes = m_Network.Nodes();
    for (NodeIndex Index = 0; Index < static_cast<NodeIndex>(Nodes.size()); ++Index)
    {
        if (Nodes[Index].Kind == NodeKind::Merger)
        {
            m_Mergers.push_back(Index);
        }
        for (CellIndex Cell = Nodes[Index].FirstCell; Cell < Nodes[Index].FirstCell + Nodes[Index].CellCount; ++Cell)
        {
            m_CellNode[Cell] = Index;
        }
    }
}

void Simulation::Tick()
{
    RunDueActions();
    DecideMoves();
    ArbitrateMergers();
    ApplyMoves();
    ++m_TickCount;
}

Result Simulation::SetRunning(NodeIndex Machine, bool bRunning)
{
    const std::vector<Node>& Nodes = m_Network.Nodes();
    if (Machine < 0 || Machine >= static_cast<NodeIndex>(Nodes.size()))
    {
        return Result::InvalidNode;
    }
    const Node& Target = Nodes[Machine];
    if (Target.Kind != NodeKind::Source && Target.Kind != NodeKind::Sink)
    {
        return Result::InvalidNode;
    }

    m_Running[Machine] = bRunning ? 1 : 0;

    // The machine and whatever it feeds or drains may move again
    Wake(Machine);
    for (PortIndex Port = 0; Port < MaxPorts; ++Port)
    {
        if (Target.Inputs[Port].IsLinked())
        {
            Wake(Target.Inputs[Port].Node);
        }
        if (Target.Outputs[Port].IsLinked())
        {
            Wake(Target.Outputs[Port].Node);
        }
    }
    return Result::Ok;
}

void Simulation::SetScript(std::vector<Action> Script)
{
    // Stable so that actions on the same tick keep the order they were given in
    std::stable_sort(Script.begin(), Script.end(), [](const Action& A, const Action& B) { return A.Tick < B.Tick; });
    m_Script = std::move(Script);
    m_NextAction = 0;
}

void Simulation::SetMode(TickMode Mode)
{
    // Full mode keeps no sleep state, so every node starts awake
    const bool bWasActive = m_Mode == TickMode::Active;
    m_Mode = Mode;
    if (Mode == TickMode::Active && !bWasActive)
    {
        WakeAll();
    }
}

std::uint64_t Simulation::StateHash() const
{
    std::uint64_t Hash = FnvOffset;
    HashValue(Hash, m_TickCount);
    HashValue(Hash, m_NextItem);
    HashValue(Hash, m_Consumed);
    HashValue(Hash, m_NextAction);
    for (const ItemId Item : m_Cells)
    {
        HashValue(Hash, Item);
    }
    for (std::size_t Index = 0; Index < m_Turns.size(); ++Index)
    {
        HashValue(Hash, m_Turns[Index]);
        HashValue(Hash, static_cast<std::uint32_t>(m_Streaks[Index]));
        HashValue(Hash, m_Running[Index]);
    }
    return Hash;
}

void Simulation::CarryOver(const Simulation& Previous, const std::vector<CellIndex>& PreviousCell, const std::vector<NodeIndex>& PreviousNode)
{
    m_TickCount = Previous.m_TickCount;
    m_NextItem = Previous.m_NextItem;
    m_Consumed = Previous.m_Consumed;

    for (std::size_t Cell = 0; Cell < m_Cells.size() && Cell < PreviousCell.size(); ++Cell)
    {
        if (PreviousCell[Cell] != InvalidIndex)
        {
            m_Cells[Cell] = Previous.m_Cells[PreviousCell[Cell]];
        }
    }

    const std::vector<Node>& Nodes = m_Network.Nodes();
    for (std::size_t Index = 0; Index < Nodes.size() && Index < PreviousNode.size(); ++Index)
    {
        const NodeIndex Old = PreviousNode[Index];
        // A node replaced by another kind starts fresh
        if (Old == InvalidIndex || Previous.m_Network.Nodes()[Old].Kind != Nodes[Index].Kind)
        {
            continue;
        }
        m_Turns[Index] = Previous.m_Turns[Old];
        m_Streaks[Index] = Previous.m_Streaks[Old];
        m_Running[Index] = Previous.m_Running[Old];
        m_Taken[Index] = Previous.m_Taken[Old];
    }

    m_Mode = Previous.m_Mode;
    WakeAll();
}

void Simulation::RunDueActions()
{
    // An action aimed at a node that isn't a machine does nothing
    while (m_NextAction < m_Script.size() && m_Script[m_NextAction].Tick <= m_TickCount)
    {
        const Action& Current = m_Script[m_NextAction];
        SetRunning(Current.Target, Current.Kind == ActionKind::StartMachine);
        ++m_NextAction;
    }
}

void Simulation::DecideMoves()
{
    // Reads m_Cells only, nothing changes until every move is known. Each busy cell proposes at most one move
    m_Moves.clear();
    m_CellsVisited = 0;

    if (m_Mode == TickMode::Full)
    {
        for (NodeIndex Index = 0; Index < static_cast<NodeIndex>(m_Network.Nodes().size()); ++Index)
        {
            DecideNode(Index);
        }
        return;
    }

    // Sorted so the moves come out in the same order as in full mode
    m_Active.swap(m_Woken);
    m_Woken.clear();
    std::sort(m_Active.begin(), m_Active.end());
    for (const NodeIndex Index : m_Active)
    {
        m_IsWoken[Index] = 0;
    }
    for (const NodeIndex Index : m_Active)
    {
        if (DecideNode(Index))
        {
            Wake(Index);
        }
    }
}

bool Simulation::DecideNode(NodeIndex Index)
{
    const Node& Current = m_Network.Nodes()[Index];
    const std::size_t MovesBefore = m_Moves.size();
    m_bWaitingOnSink = false;

    switch (Current.Kind)
    {
    case NodeKind::Segment:
    {
        const CellIndex Last = Current.FirstCell + Current.CellCount - 1;
        m_CellsVisited += static_cast<std::uint32_t>(Current.CellCount);
        for (CellIndex Cell = Current.FirstCell; Cell <= Last; ++Cell)
        {
            if (IsFree(Cell))
            {
                continue;
            }
            // A cell busy at the start of the tick stays unavailable, even if its item leaves this tick
            if (Cell < Last)
            {
                if (IsFree(Cell + 1))
                {
                    m_Moves.push_back({Cell, Cell + 1});
                }
            }
            else
            {
                ProposeMove(Cell, Current.Outputs[0]);
            }
        }
        break;
    }
    case NodeKind::Source:
    {
        if (IsMachineReady(Index))
        {
            ProposeMove(InvalidIndex, Current.Outputs[0]);
        }
        // A running source acts on a clock, nothing else would wake it
        return m_Running[Index] != 0;
    }
    case NodeKind::Splitter:
    {
        ++m_CellsVisited;
        if (IsFree(Current.FirstCell))
        {
            break;
        }
        // Output whose turn it is first, the other one when it is blocked
        for (PortIndex Offset = 0; Offset < 2; ++Offset)
        {
            const PortIndex Port = static_cast<PortIndex>((m_Turns[Index] + Offset) % 2);
            if (ProposeMove(Current.FirstCell, Current.Outputs[Port], Index, static_cast<PortIndex>((Port + 1) % 2)))
            {
                break;
            }
        }
        break;
    }
    case NodeKind::Merger:
    {
        ++m_CellsVisited;
        if (!IsFree(Current.FirstCell))
        {
            ProposeMove(Current.FirstCell, Current.Outputs[0]);
        }
        break;
    }
    default:
        // Sinks are fed by the node upstream
        break;
    }

    // A node that proposed nothing can only move again once a neighbour frees or fills one of its cells
    return m_Moves.size() > MovesBefore || m_bWaitingOnSink;
}

void Simulation::ArbitrateMergers()
{
    for (const NodeIndex Merger : m_Mergers)
    {
        std::array<std::int32_t, 2>& Requests = m_Requests[Merger];
        if (Requests[0] != InvalidIndex || Requests[1] != InvalidIndex)
        {
            // The input whose turn it is wins when both ask
            const PortIndex Turn = m_Turns[Merger];
            const PortIndex Winner = Requests[Turn] != InvalidIndex ? Turn : static_cast<PortIndex>(1 - Turn);
            const PortIndex Other = static_cast<PortIndex>(1 - Winner);
            if (Requests[Other] != InvalidIndex)
            {
                m_Moves[Requests[Other]].bCancelled = true;
            }
            ++m_Taken[Merger][Winner];

            // The turn passes once the input on turn has taken its weight in a row
            if (Winner == Turn && ++m_Streaks[Merger] >= m_Network.Nodes()[Merger].Weights[Winner])
            {
                m_Turns[Merger] = Other;
                m_Streaks[Merger] = 0;
            }
        }
        Requests = {InvalidIndex, InvalidIndex};
    }
}

void Simulation::ApplyMoves()
{
    // Every From was busy and every To was free at the start of the tick, so no move can see another's result
    for (const Move& Current : m_Moves)
    {
        if (Current.bCancelled)
        {
            continue;
        }

        ItemId Item = EmptyItem;
        if (Current.From == InvalidIndex)
        {
            Item = m_NextItem++;
        }
        else
        {
            Item = m_Cells[Current.From];
            m_Cells[Current.From] = EmptyItem;
            WakeFeeder(Current.From);
        }

        if (Current.To == InvalidIndex)
        {
            ++m_Consumed;
        }
        else
        {
            m_Cells[Current.To] = Item;
            Wake(m_CellNode[Current.To]);
        }

        if (Current.Junction != InvalidIndex)
        {
            m_Turns[Current.Junction] = Current.NextTurn;
        }
    }
}

bool Simulation::ProposeMove(CellIndex From, const PortRef& Out, NodeIndex Junction, PortIndex NextTurn)
{
    CellIndex Target = InvalidIndex;
    if (!FindTarget(Out, Target))
    {
        // A running sink gets ready on its own clock, so the node must keep checking it
        if (Out.IsLinked() && m_Network.Nodes()[Out.Node].Kind == NodeKind::Sink && m_Running[Out.Node])
        {
            m_bWaitingOnSink = true;
        }
        return false;
    }

    // A move into a merger is recorded per input so ArbitrateMergers can pick one
    if (m_Network.Nodes()[Out.Node].Kind == NodeKind::Merger)
    {
        m_Requests[Out.Node][Out.Port] = static_cast<std::int32_t>(m_Moves.size());
    }
    m_Moves.push_back({From, Target, Junction, NextTurn});
    return true;
}

bool Simulation::FindTarget(const PortRef& Out, CellIndex& OutTarget) const
{
    if (!Out.IsLinked())
    {
        return false;
    }

    const Node& Next = m_Network.Nodes()[Out.Node];
    if (Next.Kind == NodeKind::Sink)
    {
        OutTarget = InvalidIndex;
        return IsMachineReady(Out.Node);
    }
    OutTarget = Next.FirstCell;
    return IsFree(OutTarget);
}

void Simulation::Wake(NodeIndex Index)
{
    if (m_Mode == TickMode::Active && !m_IsWoken[Index])
    {
        m_IsWoken[Index] = 1;
        m_Woken.push_back(Index);
    }
}

void Simulation::WakeAll()
{
    m_Woken.clear();
    std::fill(m_IsWoken.begin(), m_IsWoken.end(), static_cast<std::uint8_t>(0));
    for (NodeIndex Index = 0; Index < static_cast<NodeIndex>(m_Network.Nodes().size()); ++Index)
    {
        Wake(Index);
    }
}

void Simulation::WakeFeeder(CellIndex FreedCell)
{
    if (m_Mode != TickMode::Active)
    {
        return;
    }
    const NodeIndex Owner = m_CellNode[FreedCell];
    const Node& OwnerNode = m_Network.Nodes()[Owner];
    if (FreedCell != OwnerNode.FirstCell)
    {
        Wake(Owner);
        return;
    }
    for (const PortRef& Input : OwnerNode.Inputs)
    {
        if (Input.IsLinked())
        {
            Wake(Input.Node);
        }
    }
}
}
