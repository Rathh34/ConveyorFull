#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "ConveyorSimActor.h"
#include "ConveyorPlayerController.generated.h"

class ACameraActor;
class UInputAction;
class UInputMappingContext;

/* Camera over the grid, and the input actions that edit it */
UCLASS()
class CONVEYORUE_API AConveyorPlayerController : public APlayerController
{
	GENERATED_BODY()

public:
	AConveyorPlayerController();

	virtual void BeginPlay() override;

	const AConveyorSimActor* GetSim() const { return Sim; }
	EConveyorTile GetTool() const { return Tool; }
	EConveyorFacing GetFacing() const { return Facing; }

	/* True for a short while after an edit was refused, so the HUD can say so */
	bool WasEditRefused() const;

protected:
	virtual void SetupInputComponent() override;

	/* Keys for every action below. All of them are assigned in the Blueprint child */
	UPROPERTY(EditDefaultsOnly, Category = "Input")
	TObjectPtr<UInputMappingContext> MappingContext;

	/* Both fire every frame while held, so a drag paints or clears a line */
	UPROPERTY(EditDefaultsOnly, Category = "Input")
	TObjectPtr<UInputAction> PlaceAction;

	UPROPERTY(EditDefaultsOnly, Category = "Input")
	TObjectPtr<UInputAction> RemoveAction;

	UPROPERTY(EditDefaultsOnly, Category = "Input")
	TObjectPtr<UInputAction> RotateAction;

	UPROPERTY(EditDefaultsOnly, Category = "Input")
	TObjectPtr<UInputAction> ToggleMachineAction;

	UPROPERTY(EditDefaultsOnly, Category = "Input")
	TObjectPtr<UInputAction> PauseAction;

	UPROPERTY(EditDefaultsOnly, Category = "Input")
	TObjectPtr<UInputAction> StepAction;

	/* While held, moving the mouse turns the camera around the grid */
	UPROPERTY(EditDefaultsOnly, Category = "Input")
	TObjectPtr<UInputAction> OrbitCameraAction;

	/* One per tool, in EConveyorTile order */
	UPROPERTY(EditDefaultsOnly, Category = "Input")
	TArray<TObjectPtr<UInputAction>> ToolActions;

	/* Downward tilt the camera starts with in degrees, -90 looks straight down */
	UPROPERTY(EditDefaultsOnly, Category = "Conveyor", meta = (ClampMin = "-85.0", ClampMax = "-15.0"))
	float CameraPitch = -60.f;

	/* Degrees the camera turns for each pixel the mouse moves */
	UPROPERTY(EditDefaultsOnly, Category = "Conveyor", meta = (ClampMin = "0.01"))
	float CameraOrbitSpeed = 0.25f;

	/* How far the camera stands from the grid centre, as a share of the grid's width */
	UPROPERTY(EditDefaultsOnly, Category = "Conveyor", meta = (ClampMin = "0.1"))
	float CameraDistancePerGridWidth = 0.65f;

private:
	/* Grid tile the mouse points at. False when it is off the grid */
	bool FindTileUnderCursor(int32& OutX, int32& OutY) const;

	void PlaceUnderCursor();
	void RemoveUnderCursor();
	void ToggleMachineUnderCursor();
	void SelectTool(EConveyorTile NewTool);
	void RotateTool();
	void TogglePause();
	void StepOnce();
	void OrbitCamera();
	void StopOrbit();

	/* Puts the camera on its orbit around the grid centre, looking at it */
	void PlaceCamera();

	/* Uses the one placed in the level, or spawns one when the level has none */
	UPROPERTY()
	TObjectPtr<AConveyorSimActor> Sim;

	UPROPERTY()
	TObjectPtr<ACameraActor> GridCamera;

	FRotator CameraRotation = FRotator::ZeroRotator;
	FVector2D LastOrbitMouse = FVector2D::ZeroVector;
	/* Edits are held back while the camera turns */
	bool bOrbiting = false;

	EConveyorTile Tool = EConveyorTile::Belt;
	EConveyorFacing Facing = EConveyorFacing::Right;
	double RefusedAtSeconds = -100.0;
};
