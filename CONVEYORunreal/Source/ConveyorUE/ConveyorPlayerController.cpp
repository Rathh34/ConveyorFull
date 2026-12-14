#include "ConveyorPlayerController.h"

#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "InputAction.h"
#include "InputMappingContext.h"
#include "Kismet/GameplayStatics.h"

namespace
{
/* Seconds the refusal message stays on screen */
constexpr float RefusedMessageSeconds = 1.f;
}

AConveyorPlayerController::AConveyorPlayerController()
{
	bShowMouseCursor = true;
	// The view stays on the camera spawned in BeginPlay, there is no pawn to follow
	bAutoManageActiveCameraTarget = false;
}

void AConveyorPlayerController::BeginPlay()
{
	Super::BeginPlay();

	Sim = Cast<AConveyorSimActor>(UGameplayStatics::GetActorOfClass(this, AConveyorSimActor::StaticClass()));
	if (!Sim)
	{
		Sim = GetWorld()->SpawnActor<AConveyorSimActor>();
	}

	// Starts above and behind the grid, looking at its middle
	GridCamera = GetWorld()->SpawnActor<ACameraActor>();
	GridCamera->GetCameraComponent()->SetConstraintAspectRatio(false);
	CameraRotation = FRotator(CameraPitch, 0.f, 0.f);
	PlaceCamera();
	SetViewTarget(GridCamera);

	FInputModeGameAndUI InputMode;
	InputMode.SetHideCursorDuringCapture(false);
	SetInputMode(InputMode);

	if (UEnhancedInputLocalPlayerSubsystem* Subsystem = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(GetLocalPlayer()))
	{
		Subsystem->AddMappingContext(MappingContext, 0);
	}
}

void AConveyorPlayerController::SetupInputComponent()
{
	Super::SetupInputComponent();

	UEnhancedInputComponent* Input = CastChecked<UEnhancedInputComponent>(InputComponent);
	Input->BindAction(PlaceAction, ETriggerEvent::Triggered, this, &AConveyorPlayerController::PlaceUnderCursor);
	Input->BindAction(RemoveAction, ETriggerEvent::Triggered, this, &AConveyorPlayerController::RemoveUnderCursor);
	Input->BindAction(RotateAction, ETriggerEvent::Started, this, &AConveyorPlayerController::RotateTool);
	Input->BindAction(ToggleMachineAction, ETriggerEvent::Started, this, &AConveyorPlayerController::ToggleMachineUnderCursor);
	Input->BindAction(PauseAction, ETriggerEvent::Started, this, &AConveyorPlayerController::TogglePause);
	Input->BindAction(StepAction, ETriggerEvent::Started, this, &AConveyorPlayerController::StepOnce);
	Input->BindAction(OrbitCameraAction, ETriggerEvent::Triggered, this, &AConveyorPlayerController::OrbitCamera);
	Input->BindAction(OrbitCameraAction, ETriggerEvent::Completed, this, &AConveyorPlayerController::StopOrbit);
	for (int32 Index = 0; Index < ToolActions.Num(); ++Index)
	{
		Input->BindAction(ToolActions[Index], ETriggerEvent::Started, this, &AConveyorPlayerController::SelectTool, static_cast<EConveyorTile>(Index));
	}
}

bool AConveyorPlayerController::WasEditRefused() const
{
	return GetWorld()->GetTimeSeconds() - RefusedAtSeconds < RefusedMessageSeconds;
}

bool AConveyorPlayerController::FindTileUnderCursor(int32& OutX, int32& OutY) const
{
	FVector Origin;
	FVector Direction;
	if (!DeprojectMousePositionToWorld(Origin, Direction) || FMath::IsNearlyZero(Direction.Z))
	{
		return false;
	}

	// Where the mouse ray crosses the plane the grid lies on
	const float Distance = (Sim->GetActorLocation().Z - Origin.Z) / Direction.Z;
	return Sim->WorldToTile(Origin + Direction * Distance, OutX, OutY);
}

void AConveyorPlayerController::PlaceUnderCursor()
{
	int32 X = 0;
	int32 Y = 0;
	if (!bOrbiting && FindTileUnderCursor(X, Y) && !Sim->PlaceTile(X, Y, Tool, Facing))
	{
		RefusedAtSeconds = GetWorld()->GetTimeSeconds();
	}
}

void AConveyorPlayerController::RemoveUnderCursor()
{
	int32 X = 0;
	int32 Y = 0;
	if (!bOrbiting && FindTileUnderCursor(X, Y) && !Sim->RemoveTile(X, Y))
	{
		RefusedAtSeconds = GetWorld()->GetTimeSeconds();
	}
}

void AConveyorPlayerController::ToggleMachineUnderCursor()
{
	int32 X = 0;
	int32 Y = 0;
	if (FindTileUnderCursor(X, Y))
	{
		Sim->ToggleMachine(X, Y);
	}
}

void AConveyorPlayerController::SelectTool(EConveyorTile NewTool)
{
	Tool = NewTool;
}

void AConveyorPlayerController::RotateTool()
{
	Facing = static_cast<EConveyorFacing>((static_cast<int32>(Facing) + 1) % 4);
}

void AConveyorPlayerController::TogglePause()
{
	Sim->bPaused = !Sim->bPaused;
}

void AConveyorPlayerController::StepOnce()
{
	Sim->bPaused = true;
	Sim->StepOnce();
}

void AConveyorPlayerController::OrbitCamera()
{
	FVector2D Mouse;
	if (!GetMousePosition(Mouse.X, Mouse.Y))
	{
		return;
	}

	// The first frame only remembers where the mouse is, there is nothing to compare it with yet
	if (bOrbiting)
	{
		const FVector2D Moved = Mouse - LastOrbitMouse;
		CameraRotation.Yaw += Moved.X * CameraOrbitSpeed;
		// Never flat on the ground and never past straight down, the view would flip over
		CameraRotation.Pitch = FMath::Clamp(CameraRotation.Pitch - Moved.Y * CameraOrbitSpeed, -85.0, -15.0);
		PlaceCamera();
	}
	bOrbiting = true;
	LastOrbitMouse = Mouse;
}

void AConveyorPlayerController::StopOrbit()
{
	bOrbiting = false;
}

void AConveyorPlayerController::PlaceCamera()
{
	// Far enough to see the whole grid
	const float Distance = Sim->GridWidth * Sim->TileSize * CameraDistancePerGridWidth;
	GridCamera->SetActorLocationAndRotation(Sim->GetGridCenter() - CameraRotation.Vector() * Distance, CameraRotation);
}
