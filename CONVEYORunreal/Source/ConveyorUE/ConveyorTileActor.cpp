#include "ConveyorTileActor.h"

#include "Components/ArrowComponent.h"
#include "Components/StaticMeshComponent.h"

AConveyorTileActor::AConveyorTileActor()
{
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));

	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	Mesh->SetupAttachment(RootComponent);
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Mesh->SetCastShadow(false);

	Arrow = CreateDefaultSubobject<UArrowComponent>(TEXT("Arrow"));
	Arrow->SetupAttachment(RootComponent);
	// Just above the tile so the mesh doesn't hide it
	Arrow->SetRelativeLocation(FVector(0.f, 0.f, 10.f));
}
