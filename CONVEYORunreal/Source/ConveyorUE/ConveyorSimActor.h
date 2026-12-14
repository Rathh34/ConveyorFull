#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "ConveyorCore/Factory.h"
#include "ConveyorSimActor.generated.h"

class UInstancedStaticMeshComponent;
class UStaticMesh;

/* Same order as ConveyorCore::NodeKind */
UENUM(BlueprintType)
enum class EConveyorTile : uint8
{
	Belt,
	Source,
	Sink,
	Splitter,
	Merger,
};

/* Same order as ConveyorCore::Direction. Right and Down are as seen on screen */
UENUM(BlueprintType)
enum class EConveyorFacing : uint8
{
	Right,
	Down,
	Left,
	Up,
};

/* Runs the conveyor core at a fixed step and draws it with instanced meshes. The simulation never waits for a frame, the visuals only read it */
UCLASS()
class CONVEYORUE_API AConveyorSimActor : public AActor
{
	GENERATED_BODY()

public:
	AConveyorSimActor();

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	/* False if the tile is off the grid, or holds an item the new tile couldn't keep */
	bool PlaceTile(int32 X, int32 Y, EConveyorTile Kind, EConveyorFacing Facing);

	/* False if the tile holds an item, it is then left as it is so no item is lost */
	bool RemoveTile(int32 X, int32 Y);

	/* Stops a running source or sink, restarts a stopped one */
	void ToggleMachine(int32 X, int32 Y);

	/* One simulation tick, whatever the pause state */
	void StepOnce();

	int32 GetItemsInFlight() const;

	/* Share of the belt cells that hold an item, 0 to 1 */
	float GetOccupancy() const;

	/* The core simulation, to read its counters */
	const ConveyorCore::Simulation& GetSimulation() const { return Factory.Sim(); }

	/* False when the location is outside the grid */
	bool WorldToTile(const FVector& WorldLocation, int32& OutX, int32& OutY) const;
	FVector GetGridCenter() const;

	/* Seconds of simulated time per tick. Frame rate doesn't change how fast items move */
	UPROPERTY(EditAnywhere, Category = "Conveyor|Simulation", meta = (ClampMin = "0.01", ClampMax = "1.0"))
	float SimStep = 0.1f;

	/* Ticks between two items of a source, 1 is the fastest production rate */
	UPROPERTY(EditAnywhere, Category = "Conveyor|Simulation", meta = (ClampMin = "1", ClampMax = "100"))
	int32 SourcePeriod = 1;

	/* Ticks between two items a sink can take */
	UPROPERTY(EditAnywhere, Category = "Conveyor|Simulation", meta = (ClampMin = "1", ClampMax = "100"))
	int32 SinkPeriod = 1;

	/* Items a merger takes in a row from its first and second input when both wait */
	UPROPERTY(EditAnywhere, Category = "Conveyor|Simulation", meta = (ClampMin = "1", ClampMax = "16"))
	FIntPoint MergerWeights = FIntPoint(1, 1);

	/* Only looks at the nodes that can move. Same result as the full version, less work */
	UPROPERTY(EditAnywhere, Category = "Conveyor|Simulation")
	bool bActiveVersion = false;

	UPROPERTY(EditAnywhere, Category = "Conveyor|Simulation")
	bool bPaused = false;

	/* Grid size in tiles, read once when play begins */
	UPROPERTY(EditAnywhere, Category = "Conveyor|Grid", meta = (ClampMin = "4", ClampMax = "200"))
	int32 GridWidth = 40;

	UPROPERTY(EditAnywhere, Category = "Conveyor|Grid", meta = (ClampMin = "4", ClampMax = "200"))
	int32 GridHeight = 24;

	/* Side of one tile in world units */
	UPROPERTY(EditAnywhere, Category = "Conveyor|Grid", meta = (ClampMin = "10.0"))
	float TileSize = 100.f;

protected:
	/* One component per tile look: the five kinds in EConveyorTile order, then stopped machines. Each gets its material in the Blueprint child */
	UPROPERTY(VisibleAnywhere, Category = "Components")
	TArray<TObjectPtr<UInstancedStaticMeshComponent>> TileMeshes;

	/* Small cones showing where each tile sends its items */
	UPROPERTY(VisibleAnywhere, Category = "Components")
	TObjectPtr<UInstancedStaticMeshComponent> ArrowMeshes;

	/* Every item on the belts, one instance each */
	UPROPERTY(VisibleAnywhere, Category = "Components")
	TObjectPtr<UInstancedStaticMeshComponent> ItemMeshes;

private:
	UInstancedStaticMeshComponent* AddMeshes(FName Name, UStaticMesh* Mesh);

	/* Copies the values edited in the Details panel into the running simulation */
	void ApplySettings();
	/* Builds the starting circuit from the tile actors placed in the level, then removes them */
	void LoadPlacedTiles();

	/* Tiles only change on an edit or a machine toggle, items move every frame */
	void RefreshTiles();
	void RefreshItems(float Alpha);

	/* Centre of a tile, relative to the actor */
	FVector TileToLocal(int32 TileIndex) const;

	ConveyorCore::Factory Factory;
	/* Simulated time not yet turned into ticks */
	float Accumulator = 0.f;
	bool bTilesDirty = true;
	TArray<FTransform> ItemTransforms;
};
