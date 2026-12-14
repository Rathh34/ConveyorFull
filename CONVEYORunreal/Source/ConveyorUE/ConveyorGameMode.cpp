#include "ConveyorGameMode.h"

#include "ConveyorHUD.h"
#include "ConveyorPlayerController.h"

AConveyorGameMode::AConveyorGameMode()
{
	DefaultPawnClass = nullptr;
	PlayerControllerClass = AConveyorPlayerController::StaticClass();
	HUDClass = AConveyorHUD::StaticClass();
}
