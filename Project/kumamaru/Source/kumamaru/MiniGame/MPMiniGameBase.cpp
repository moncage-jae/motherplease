#include "MPMiniGameBase.h"
#include "Input/MPInputContextSubsystem.h"
#include "EnhancedInputComponent.h"
#include "InputMappingContext.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Blueprint/UserWidget.h"

DEFINE_LOG_CATEGORY_STATIC(LogMPMiniGame, Log, All);

AMPMiniGameBase::AMPMiniGameBase()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false;		//실행 중에만 Tick
}

void AMPMiniGameBase::StartMiniGame(FMPOnExecutionFinished OnFinished)
{
	if (bIsRunning)
	{
		UE_LOG(LogMPMiniGame, Warning, TEXT("이미 실행 중인 미니게임 - %s"), *GetName());
		return;
	}

	bIsRunning = true;
	FinishCallback = MoveTemp(OnFinished);
	SetActorTickEnabled(true);

	if (MiniGameContext)
	{
		if (UMPInputContextSubsystem* InputContext = GetWorld()->GetSubsystem<UMPInputContextSubsystem>())
		{
			InputContext->PushContext(this, MiniGameContext, MiniGameContextPriority, bExclusiveContext);
		}
	}

	if (APlayerController* PlayerController = GetWorld()->GetFirstPlayerController())
	{
		EnableInput(PlayerController);
		if (!bInputBound)
		{
			bInputBound = true;
			SetupMiniGameInput(Cast<UEnhancedInputComponent>(InputComponent));
		}

		if (HudWidgetClass)
		{
			HudWidget = CreateWidget<UUserWidget>(PlayerController, HudWidgetClass);
			if (HudWidget)
			{
				HudWidget->AddToViewport(500);
			}
		}
	}

	UE_LOG(LogMPMiniGame, Log, TEXT("[MiniGame] Start - %s"), *GetName());
	HandleMiniGameStarted();
}

void AMPMiniGameBase::StopMiniGame()
{
	if (bIsRunning)
	{
		FinishMiniGame(EMPFinishResult::Skipped);
	}
}

void AMPMiniGameBase::FinishMiniGame(EMPFinishResult Result)
{
	if (!bIsRunning)
	{
		return;
	}

	bIsRunning = false;
	SetActorTickEnabled(false);
	Cleanup();

	UE_LOG(LogMPMiniGame, Log, TEXT("[MiniGame] Finish - %s (Result: %s)"), *GetName(), *UEnum::GetValueAsString(Result));
	HandleMiniGameFinished(Result);

	FMPOnExecutionFinished Callback = MoveTemp(FinishCallback);		//콜백 안에서 다음 스텝이 시작될 수 있으므로 먼저 비움
	FinishCallback.Unbind();
	Callback.ExecuteIfBound(Result);

	Destroy();
}

void AMPMiniGameBase::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	//맵 전환 등으로 실행 중에 사라지면 콜백 없이 입력만 정리
	FinishCallback.Unbind();
	if (bIsRunning)
	{
		bIsRunning = false;
		Cleanup();
	}

	Super::EndPlay(EndPlayReason);
}

void AMPMiniGameBase::Cleanup()
{
	if (HudWidget)
	{
		HudWidget->RemoveFromParent();
		HudWidget = nullptr;
	}

	if (UWorld* World = GetWorld())
	{
		if (UMPInputContextSubsystem* InputContext = World->GetSubsystem<UMPInputContextSubsystem>())
		{
			InputContext->PopContext(this);
		}

		if (APlayerController* PlayerController = World->GetFirstPlayerController())
		{
			DisableInput(PlayerController);
		}
	}
}
