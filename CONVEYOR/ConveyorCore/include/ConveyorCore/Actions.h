#pragma once

#include <cstdint>

#include "ConveyorCore/Types.h"

namespace ConveyorCore
{
enum class ActionKind : std::uint8_t
{
    StopMachine,
    StartMachine,
};

/* Something done to the network at the start of a given tick */
struct Action
{
    std::uint64_t Tick = 0;
    ActionKind Kind = ActionKind::StopMachine;
    NodeIndex Target = InvalidIndex;
};
}
