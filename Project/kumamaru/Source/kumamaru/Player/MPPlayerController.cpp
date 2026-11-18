#include "MPPlayerController.h"
#include "../Input/MPInputContextSubsystem.h"
#include "../Subsystem/MPDialogueSubsystem.h"
#include "EnhancedInputComponent.h"
#include "InputAction.h"
#include "InputMappingContext.h"
#include "Engine/World.h"

DEFINE_LOG_CATEGORY_STATIC(LogMPPlayerController, Log, All);

void AMPPlayerController::BeginPlay()
{
	Super::BeginPlay();

	UWorld* World = GetWorld();
	UMPInputContextSubsystem* InputContext = IsValid(World) ? World->GetSubsystem<UMPInputContextSubsystem>() : nullptr;
	if (!InputContext)
	{
		UE_LOG(LogMPPlayerController, Warning, TEXT("InputContext 서브시스템이 없음"));
		return;
	}

	if (DefaultContext)
	{
		InputContext->PushContext(this, DefaultContext, 0, false);
	}

	//LocalPlayer가 준비된 뒤이므로 보류된 IMC가 있으면 여기서 적용
	InputContext->RefreshContexts();
}

void AMPPlayerController::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	UWorld* World = GetWorld();
	if (IsValid(World))
	{
		if (UMPInputContextSubsystem* InputContext = World->GetSubsystem<UMPInputContextSubsystem>())
		{
			InputContext->PopContext(this);
		}
	}

	Super::EndPlay(EndPlayReason);
}

void AMPPlayerController::SetupInputComponent()
{
	Super::SetupInputComponent();

	UEnhancedInputComponent* EnhancedInput = Cast<UEnhancedInputComponent>(InputComponent);
	if (!EnhancedInput)
	{
		UE_LOG(LogMPPlayerController, Warning, TEXT("InputComponent가 UEnhancedInputComponent가 아님"));
		return;
	}

	if (!DialogueConfirmAction)
	{
		UE_LOG(LogMPPlayerController, Warning, TEXT("DialogueConfirmAction이 지정되지 않음"));
		return;
	}

	EnhancedInput->BindAction(DialogueConfirmAction, ETriggerEvent::Started, this, &AMPPlayerController::HandleDialogueConfirm);
}

void AMPPlayerController::HandleDialogueConfirm()
{
	UWorld* World = GetWorld();
	if (!IsValid(World))
	{
		return;
	}

	if (UMPDialogueSubsystem* Dialogue = World->GetSubsystem<UMPDialogueSubsystem>())
	{
		Dialogue->AdvanceDialogue();
	}
}
