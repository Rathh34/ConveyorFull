#include "ConveyorSimActor.h"

#include "Components/InstancedStaticMeshComponent.h"
#include "ConveyorTileActor.h"
#include "Engine/StaticMesh.h"
#include "EngineUtils.h"
#include "ProfilingDebugging/CpuProfilerTrace.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
/* Index in TileMeshes of the look shared by every stopped machine */
constexpr int32 StoppedLook = 5;

const FName TileLookNames[] = {TEXT("Belts"), TEXT("Sources"), TEXT("Sinks"), TEXT("Splitters"), TEXT("Mergers"), TEXT("StoppedMachines")};
}

AConveyorSimActor::AConveyorSimActor()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));

	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeMesh(TEXT("/Engine/BasicShapes/Cube.Cube"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> ConeMesh(TEXT("/Engine/BasicShapes/Cone.Cone"));

	for (const FName& LookName : TileLookNames)
	{
		TileMeshes.Add(AddMeshes(LookName, CubeMesh.Object));
	}
	ArrowMeshes = AddMeshes(TEXT("Arrows"), ConeMesh.Object);
	ItemMeshes = AddMeshes(TEXT("Items"), CubeMesh.Object);
}

void AConveyorSimActor::BeginPlay()
{
	Super::BeginPlay();

	Factory = ConveyorCore::Factory(GridWidth, GridHeight);
	ApplySettings();
	LoadPlacedTiles();
}

void AConveyorSimActor::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	ApplySettings();

	// The simulation advances by whole steps of SimStep, however long the frame was
	if (!bPaused)
	{
		Accumulator += DeltaSeconds;
		while (Accumulator >= SimStep)
		{
			StepOnce();
			Accumulator -= SimStep;
		}
	}

	TRACE_CPUPROFILER_EVENT_SCOPE(Conveyor_VisualUpdate);
	if (bTilesDirty)
	{
		RefreshTiles();
		bTilesDirty = false;
	}
	// Items are shown part of the way to their new tile, so they glide between two ticks
	RefreshItems(bPaused ? 1.f : FMath::Clamp(Accumulator / SimStep, 0.f, 1.f));
}

bool AConveyorSimActor::PlaceTile(int32 X, int32 Y, EConveyorTile Kind, EConveyorFacing Facing)
{
	const ConveyorCore::NodeKind CoreKind = static_cast<ConveyorCore::NodeKind>(Kind);
	const ConveyorCore::Direction CoreFacing = static_cast<ConveyorCore::Direction>(Facing);
	if (!Factory.Grid().Contains(X, Y))
	{
		return false;
	}

	// Nothing to do when the tile is already what was asked, a held mouse button asks every frame
	const ConveyorCore::Tile& Current = Factory.Grid().At(X, Y);
	if (Current.bPlaced && Current.Kind == CoreKind && Current.Facing == CoreFacing)
	{
		return true;
	}

	if (Factory.Place(X, Y, CoreKind, CoreFacing) != ConveyorCore::Result::Ok)
	{
		return false;
	}
	bTilesDirty = true;
	return true;
}

bool AConveyorSimActor::RemoveTile(int32 X, int32 Y)
{
	if (!Factory.Grid().Contains(X, Y) || !Factory.Grid().At(X, Y).bPlaced)
	{
		return true;
	}
	if (Factory.Remove(X, Y) != ConveyorCore::Result::Ok)
	{
		return false;
	}
	bTilesDirty = true;
	return true;
}

void AConveyorSimActor::ToggleMachine(int32 X, int32 Y)
{
	if (!Factory.Grid().Contains(X, Y))
	{
		return;
	}
	const ConveyorCore::NodeIndex Machine = Factory.Built().TileNode[Factory.Grid().TileIndex(X, Y)];
	if (Machine != ConveyorCore::InvalidIndex && Factory.SetRunning(X, Y, !Factory.Sim().IsRunning(Machine)) == ConveyorCore::Result::Ok)
	{
		bTilesDirty = true;
	}
}

void AConveyorSimActor::StepOnce()
{
	TRACE_CPUPROFILER_EVENT_SCOPE(Conveyor_SimStep);
	Factory.Tick();
}

int32 AConveyorSimActor::GetItemsInFlight() const
{
	return static_cast<int32>(Factory.Sim().Produced() - Factory.Sim().Consumed());
}

float AConveyorSimActor::GetOccupancy() const
{
	const std::vector<ConveyorCore::ItemId>& Cells = Factory.Sim().Cells();
	return Cells.empty() ? 0.f : static_cast<float>(GetItemsInFlight()) / static_cast<float>(Cells.size());
}

bool AConveyorSimActor::WorldToTile(const FVector& WorldLocation, int32& OutX, int32& OutY) const
{
	// Grid X runs along the actor's Y axis and grid Y along its -X axis, which is right and down for a camera looking straight down
	const FVector Local = GetActorTransform().InverseTransformPosition(WorldLocation);
	OutX = FMath::FloorToInt32(Local.Y / TileSize);
	OutY = FMath::FloorToInt32(-Local.X / TileSize);
	return Factory.Grid().Contains(OutX, OutY);
}

FVector AConveyorSimActor::GetGridCenter() const
{
	return GetActorTransform().TransformPosition(FVector(-GridHeight * TileSize * 0.5f, GridWidth * TileSize * 0.5f, 0.f));
}

UInstancedStaticMeshComponent* AConveyorSimActor::AddMeshes(FName Name, UStaticMesh* Mesh)
{
	UInstancedStaticMeshComponent* Meshes = CreateDefaultSubobject<UInstancedStaticMeshComponent>(Name);
	Meshes->SetupAttachment(RootComponent);
	Meshes->SetStaticMesh(Mesh);
	Meshes->SetMobility(EComponentMobility::Movable);
	Meshes->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Meshes->SetCastShadow(false);
	return Meshes;
}

void AConveyorSimActor::ApplySettings()
{
	// SetSettings rebuilds the network, so it is only called when a value changed
	ConveyorCore::BuildSettings Wanted;
	Wanted.SourcePeriod = SourcePeriod;
	Wanted.SinkPeriod = SinkPeriod;
	Wanted.MergerWeights = {MergerWeights.X, MergerWeights.Y};

	const ConveyorCore::BuildSettings& Current = Factory.Settings();
	if (Current.SourcePeriod != Wanted.SourcePeriod || Current.SinkPeriod != Wanted.SinkPeriod || Current.MergerWeights != Wanted.MergerWeights)
	{
		Factory.SetSettings(Wanted);
	}
	Factory.SetMode(bActiveVersion ? ConveyorCore::TickMode::Active : ConveyorCore::TickMode::Full);
}

void AConveyorSimActor::LoadPlacedTiles()
{
	ConveyorCore::Layout Grid(GridWidth, GridHeight);
	for (TActorIterator<AConveyorTileActor> It(GetWorld()); It; ++It)
	{
		int32 X = 0;
		int32 Y = 0;
		if (!WorldToTile(It->GetActorLocation(), X, Y) || Grid.At(X, Y).bPlaced)
		{
			// Left visible in the level, so the misplaced tile is easy to spot
			UE_LOG(LogTemp, Warning, TEXT("%s is off the grid or on a square already taken, ignored"), *It->GetName());
			continue;
		}

		// The grid direction closest to where the actor points. Grid right is the actor's Y axis, grid down its -X axis
		const FVector Forward = GetActorTransform().InverseTransformVectorNoScale(It->GetActorForwardVector());
		ConveyorCore::Direction Facing = Forward.X > 0.f ? ConveyorCore::Direction::Up : ConveyorCore::Direction::Down;
		if (FMath::Abs(Forward.Y) > FMath::Abs(Forward.X))
		{
			Facing = Forward.Y > 0.f ? ConveyorCore::Direction::Right : ConveyorCore::Direction::Left;
		}
		Grid.Place(X, Y, static_cast<ConveyorCore::NodeKind>(It->Kind), Facing);

		// The instanced meshes draw the tile from here on
		It->Destroy();
	}
	Factory.Load(Grid);
}

void AConveyorSimActor::RefreshTiles()
{
	for (UInstancedStaticMeshComponent* Meshes : TileMeshes)
	{
		Meshes->ClearInstances();
	}
	ArrowMeshes->ClearInstances();

	const FVector TileScale(TileSize * 0.0096f, TileSize * 0.0096f, 0.1f);
	const FVector ArrowScale(TileSize * 0.003f);
	const std::vector<ConveyorCore::Tile>& Tiles = Factory.Grid().Tiles();
	for (int32 Index = 0; Index < static_cast<int32>(Tiles.size()); ++Index)
	{
		const ConveyorCore::Tile& Current = Tiles[Index];
		if (!Current.bPlaced)
		{
			continue;
		}

		const bool bMachine = Current.Kind == ConveyorCore::NodeKind::Source || Current.Kind == ConveyorCore::NodeKind::Sink;
		const bool bStopped = bMachine && !Factory.Sim().IsRunning(Factory.Built().TileNode[Index]);
		const FVector Center = TileToLocal(Index);
		TileMeshes[bStopped ? StoppedLook : static_cast<int32>(Current.Kind)]->AddInstance(FTransform(FRotator::ZeroRotator, Center, TileScale));

		// One arrow per output, the cone's tip is its +Z axis
		for (ConveyorCore::PortIndex Port = 0; Port < ConveyorCore::OutputCount(Current.Kind); ++Port)
		{
			const ConveyorCore::Direction Facing = Port == 0 ? Current.Facing : ConveyorCore::Clockwise(Current.Facing);
			const FVector Forward(-ConveyorCore::StepY(Facing), ConveyorCore::StepX(Facing), 0.f);
			const FVector Offset = Forward * TileSize * (Current.Kind == ConveyorCore::NodeKind::Splitter ? 0.25f : 0.f);
			ArrowMeshes->AddInstance(FTransform(FRotationMatrix::MakeFromZ(Forward).Rotator(), Center + Offset + FVector(0.f, 0.f, 12.f), ArrowScale));
		}
	}
}

void AConveyorSimActor::RefreshItems(float Alpha)
{
	const std::vector<ConveyorCore::ItemId>& Cells = Factory.Sim().Cells();
	const std::vector<int32>& CellTile = Factory.Built().CellTile;
	const std::vector<int32>& CameFrom = Factory.CameFrom();
	const FVector ItemScale(TileSize * 0.0045f);

	ItemTransforms.Reset();
	for (int32 Cell = 0; Cell < static_cast<int32>(Cells.size()); ++Cell)
	{
		if (Cells[Cell] == ConveyorCore::EmptyItem)
		{
			continue;
		}
		const FVector Now = TileToLocal(CellTile[Cell]);
		const FVector Before = CameFrom[Cell] != ConveyorCore::InvalidIndex ? TileToLocal(CameFrom[Cell]) : Now;
		ItemTransforms.Emplace(FRotator::ZeroRotator, FMath::Lerp(Before, Now, Alpha) + FVector(0.f, 0.f, 30.f), ItemScale);
	}

	// Instances are reused from one frame to the next, only the difference is added or removed
	while (ItemMeshes->GetInstanceCount() > ItemTransforms.Num())
	{
		ItemMeshes->RemoveInstance(ItemMeshes->GetInstanceCount() - 1);
	}
	while (ItemMeshes->GetInstanceCount() < ItemTransforms.Num())
	{
		ItemMeshes->AddInstance(FTransform::Identity);
	}
	if (ItemTransforms.Num() > 0)
	{
		ItemMeshes->BatchUpdateInstancesTransforms(0, ItemTransforms, false, true);
	}
}

FVector AConveyorSimActor::TileToLocal(int32 TileIndex) const
{
	const int32 X = TileIndex % Factory.Grid().Width();
	const int32 Y = TileIndex / Factory.Grid().Width();
	return FVector(-(Y + 0.5f) * TileSize, (X + 0.5f) * TileSize, 0.f);
}
