#include "MPCharacter.h"
#include "MPArmControlComponent.h"
#include "MPLookControlComponent.h"
#include "../Input/MPInputContextSubsystem.h"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Engine/World.h"
#include "EnhancedInputComponent.h"
#include "GameFramework/SpringArmComponent.h"
#include "InputAction.h"
#include "InputActionValue.h"
#include "InputMappingContext.h"

DEFINE_LOG_CATEGORY_STATIC(LogMPCharacter, Log, All);

AMPCharacter::AMPCharacter()
{
	PrimaryActorTick.bCanEverTick = true;

	GetCapsuleComponent()->InitCapsuleSize(42.f, 96.0f);

	//컨트롤러 회전은 카메라에만 영향을 주고 몸은 돌지 않는다
	bUseControllerRotationPitch = false;
	bUseControllerRotationYaw = false;
	bUseControllerRotationRoll = false;

	CameraBoom = CreateDefaultSubobject<USpringArmComponent>(TEXT("CameraBoom"));
	CameraBoom->SetupAttachment(RootComponent);
	CameraBoom->TargetArmLength = 400.0f;
	CameraBoom->bUsePawnControlRotation = true;

	FollowCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("FollowCamera"));
	FollowCamera->SetupAttachment(CameraBoom, USpringArmComponent::SocketName);
	FollowCamera->bUsePawnControlRotation = false;

	ArmControl = CreateDefaultSubobject<UMPArmControlComponent>(TEXT("ArmControl"));
	LookControl = CreateDefaultSubobject<UMPLookControlComponent>(TEXT("LookControl"));
}

void AMPCharacter::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	Super::SetupPlayerInputComponent(PlayerInputComponent);

	UEnhancedInputComponent* EnhancedInput = Cast<UEnhancedInputComponent>(PlayerInputComponent);
	if (!EnhancedInput)
	{
		UE_LOG(LogMPCharacter, Warning, TEXT("InputComponent가 UEnhancedInputComponent가 아님"));
		return;
	}

	//바인딩은 항상 해 두고, 활성화는 IMC가 스택에 있느냐로 결정한다
	if (ArmMoveAction)
	{
		EnhancedInput->BindAction(ArmMoveAction, ETriggerEvent::Triggered, this, &AMPCharacter::HandleArmMove);
	}
	else
	{
		UE_LOG(LogMPCharacter, Warning, TEXT("ArmMoveAction이 지정되지 않음"));
	}

	if (LookAction)
	{
		EnhancedInput->BindAction(LookAction, ETriggerEvent::Triggered, this, &AMPCharacter::HandleLook);
	}
	else
	{
		UE_LOG(LogMPCharacter, Warning, TEXT("LookAction이 지정되지 않음"));
	}
}

void AMPCharacter::HandleArmMove(const FInputActionValue& Value)
{
	ArmControl->ApplyArmInput(Value.Get<FVector2D>());
}

void AMPCharacter::HandleLook(const FInputActionValue& Value)
{
	LookControl->ApplyLookInput(Value.Get<FVector2D>());
}

UMPInputContextSubsystem* AMPCharacter::GetInputContextSubsystem() const
{
	UWorld* World = GetWorld();
	return IsValid(World) ? World->GetSubsystem<UMPInputContextSubsystem>() : nullptr;
}

UInputMappingContext* AMPCharacter::GetContextForControl(EMPCharacterControl Control) const
{
	switch (Control)
	{
	case EMPCharacterControl::Arm:
		return ArmContext;

	case EMPCharacterControl::Look:
		return LookContext;
	}

	return nullptr;
}

bool AMPCharacter::IsControlEnabledByOther(const UObject* Requester, EMPCharacterControl Control) const
{
	return ActiveControlRequests.ContainsByPredicate([Requester, Control](const FMPControlRequest& Request)
	{
		return Request.Requester.Get() != Requester && Request.Controls.Contains(Control);
	});
}

void AMPCharacter::EnableControls(UObject* Requester, const TArray<EMPCharacterControl>& Controls)
{
	if (!IsValid(Requester))
	{
		UE_LOG(LogMPCharacter, Warning, TEXT("EnableControls 실패 - Requester가 유효하지 않음"));
		return;
	}

	UMPInputContextSubsystem* InputContext = GetInputContextSubsystem();
	if (!InputContext)
	{
		UE_LOG(LogMPCharacter, Warning, TEXT("EnableControls 실패 - InputContext 서브시스템이 없음"));
		return;
	}

	FMPControlRequest* Request = ActiveControlRequests.FindByPredicate([Requester](const FMPControlRequest& Entry)
	{
		return Entry.Requester.Get() == Requester;
	});

	for (const EMPCharacterControl Control : Controls)
	{
		if (Request && Request->Controls.Contains(Control))
		{
			continue;		//같은 Requester가 이미 켠 모듈
		}

		const FString ControlName = UEnum::GetValueAsString(Control);

		UInputMappingContext* Context = GetContextForControl(Control);
		if (!Context)
		{
			UE_LOG(LogMPCharacter, Warning, TEXT("IMC가 지정되지 않아 모듈을 켜지 못함 - %s"), *ControlName);
			continue;
		}

		if (IsControlEnabledByOther(Requester, Control))
		{
			UE_LOG(LogMPCharacter, Warning, TEXT("다른 Requester가 이미 켠 모듈 - %s, Requester: %s"), *ControlName, *GetNameSafe(Requester));
		}

		if (!Request)
		{
			Request = &ActiveControlRequests.AddDefaulted_GetRef();
			Request->Requester = Requester;
		}

		InputContext->PushContext(Requester, Context, ControlContextPriority, false);
		Request->Controls.Add(Control);

		if (Control == EMPCharacterControl::Look)
		{
			LookControl->BeginLookMode();
		}
	}
}

void AMPCharacter::DisableControls(UObject* Requester)
{
	const int32 RequestIndex = ActiveControlRequests.IndexOfByPredicate([Requester](const FMPControlRequest& Entry)
	{
		return Entry.Requester.Get() == Requester;
	});

	if (RequestIndex == INDEX_NONE)
	{
		return;
	}

	const bool bHadLook = ActiveControlRequests[RequestIndex].Controls.Contains(EMPCharacterControl::Look);
	ActiveControlRequests.RemoveAt(RequestIndex);

	if (UMPInputContextSubsystem* InputContext = GetInputContextSubsystem())
	{
		InputContext->PopContext(Requester);
	}

	if (bHadLook)
	{
		LookControl->EndLookMode();
	}
}

void AMPCharacter::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	//Requester가 먼저 사라진 기록은 Get()이 nullptr이고, 같은 경로로 정리된다
	while (!ActiveControlRequests.IsEmpty())
	{
		DisableControls(ActiveControlRequests.Last().Requester.Get());
	}

	Super::EndPlay(EndPlayReason);
}
