#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "ConveyorHUD.generated.h"

/* Plain text overlay: tick, items in flight, occupancy and the current tool */
UCLASS()
class CONVEYORUE_API AConveyorHUD : public AHUD
{
	GENERATED_BODY()

public:
	virtual void DrawHUD() override;
};
