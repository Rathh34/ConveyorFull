#pragma once

#include <cstdint>

#include "ConveyorCore/Layout.h"

/* Ready-made grids for the demo buttons */
namespace Scenarios
{
/* One source, a splitter, two branches each ending in its own sink */
ConveyorCore::Layout MakeY(std::int32_t Width, std::int32_t Height);

/* A ring: the splitter sends half of the items back to the merger at the entry */
ConveyorCore::Layout MakeLoop(std::int32_t Width, std::int32_t Height);

/* Two sources sharing one belt through a merger */
ConveyorCore::Layout MakeMerger(std::int32_t Width, std::int32_t Height);
}
