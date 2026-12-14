#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "ConveyorSimActor.h"
#include "ConveyorTileActor.generated.h"

class UArrowComponent;
class UStaticMeshComponent;

/* One tile placed by hand in the level. The simulation reads every tile when play begins and draws them itself from then on. The way the actor points is the way the tile sends its items */
UCLASS()
class CONVEYORUE_API AConveyorTileActor : public AActor
{
	GENERATED_BODY()

public:
	AConveyorTileActor();

	/* What this tile is, set once in each Blueprint child */
	UPROPERTY(EditDefaultsOnly, Category = "Conveyor")
	EConveyorTile Kind = EConveyorTile::Belt;

protected:
	/* How the tile looks in the editor, the mesh and its material are picked in the Blueprint child */
	UPROPERTY(VisibleAnywhere, Category = "Components")
	TObjectPtr<UStaticMeshComponent> Mesh;

	/* Shows the facing while placing, never drawn in game */
	UPROPERTY(VisibleAnywhere, Category = "Components")
	TObjectPtr<UArrowComponent> Arrow;
};
