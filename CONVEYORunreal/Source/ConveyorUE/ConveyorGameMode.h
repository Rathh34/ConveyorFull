#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "ConveyorGameMode.generated.h"

/* No pawn, the player only looks at the grid from above and edits it */
UCLASS()
class CONVEYORUE_API AConveyorGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	AConveyorGameMode();
};
