#include "ConveyorHUD.h"

#include "ConveyorPlayerController.h"
#include "ConveyorSimActor.h"

void AConveyorHUD::DrawHUD()
{
	Super::DrawHUD();

	const AConveyorPlayerController* Controller = Cast<AConveyorPlayerController>(GetOwningPlayerController());
	const AConveyorSimActor* Sim = Controller ? Controller->GetSim() : nullptr;
	if (!Sim)
	{
		return;
	}

	const float Scale = 1.5f;
	const float LineHeight = 24.f;
	float Y = 20.f;
	const auto DrawLine = [&](const FString& Line, const FLinearColor& Color)
	{
		DrawText(Line, Color, 20.f, Y, nullptr, Scale);
		Y += LineHeight;
	};

	const ConveyorCore::Simulation& Core = Sim->GetSimulation();
	DrawLine(FString::Printf(TEXT("Tick %llu   %s"), Core.TickCount(), Sim->bPaused ? TEXT("paused") : TEXT("")), FLinearColor::White);
	DrawLine(FString::Printf(TEXT("Items in flight %d"), Sim->GetItemsInFlight()), FLinearColor::White);
	DrawLine(FString::Printf(TEXT("Occupancy %.0f %%"), Sim->GetOccupancy() * 100.f), FLinearColor::White);
	DrawLine(FString::Printf(TEXT("Produced %u   Consumed %u"), Core.Produced(), Core.Consumed()), FLinearColor::White);
	DrawLine(FString::Printf(TEXT("Cells visited %u (%s version)"), Core.CellsVisited(), Sim->bActiveVersion ? TEXT("active") : TEXT("full")), FLinearColor::White);
	DrawLine(FString::Printf(TEXT("Tool %s facing %s"), *UEnum::GetDisplayValueAsText(Controller->GetTool()).ToString(), *UEnum::GetDisplayValueAsText(Controller->GetFacing()).ToString()), FLinearColor::Yellow);
	if (Controller->WasEditRefused())
	{
		DrawLine(TEXT("Refused: this tile holds an item"), FLinearColor::Red);
	}

	Y += LineHeight * 0.5f;
	DrawLine(TEXT("& \u00E9 \" ' ( tool, R rotate, left click place, right click remove"), FLinearColor::White);
	DrawLine(TEXT("T stop or start the machine under the mouse, Space pause, N step"), FLinearColor::White);
	DrawLine(TEXT("Hold Alt and move the mouse to turn the camera"), FLinearColor::White);
}
