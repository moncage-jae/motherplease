#include "MPLookControlComponent.h"
#include "Camera/CameraComponent.h"
#include "GameFramework/Controller.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/SpringArmComponent.h"

DEFINE_LOG_CATEGORY_STATIC(LogMPLookControl, Log, All);

void UMPLookControlComponent::BeginPlay()
{
	Super::BeginPlay();

	if (AActor* Owner = GetOwner())
	{
		CameraBoom = Owner->FindComponentByClass<USpringArmComponent>();
		FollowCamera = Owner->FindComponentByClass<UCameraComponent>();
	}

	if (FollowCamera)
	{
		StartCameraLocation = FollowCamera->GetComponentLocation();
	}
}

AController* UMPLookControlComponent::GetOwnerController() const
{
	const APawn* OwnerPawn = Cast<APawn>(GetOwner());
	return OwnerPawn ? OwnerPawn->GetController() : nullptr;
}

void UMPLookControlComponent::BeginLookMode()
{
	if (bIsLookMode)		//두 번 호출돼도 저장값이 Look 상태로 덮이지 않게
	{
		return;
	}

	if (!CameraBoom || !FollowCamera)
	{
		UE_LOG(LogMPLookControl, Warning, TEXT("BeginLookMode 실패 - CameraBoom 또는 FollowCamera가 없음"));
		return;
	}

	AController* OwnerController = GetOwnerController();
	if (!OwnerController)
	{
		UE_LOG(LogMPLookControl, Warning, TEXT("BeginLookMode 실패 - Controller가 없음"));
		return;
	}

	bSavedAbsoluteLocation = CameraBoom->IsUsingAbsoluteLocation();
	bSavedAbsoluteRotation = CameraBoom->IsUsingAbsoluteRotation();
	bSavedAbsoluteScale = CameraBoom->IsUsingAbsoluteScale();
	SavedBoomRelativeLocation = CameraBoom->GetRelativeLocation();
	SavedTargetArmLength = CameraBoom->TargetArmLength;
	bSavedUsePawnControlRotation = CameraBoom->bUsePawnControlRotation;
	SavedControlRotation = OwnerController->GetControlRotation();

	//전환 시 화면이 튀지 않게 현재 카메라 회전으로 맞춤
	const FRotator CameraRotation = FollowCamera->GetComponentRotation();
	OwnerController->SetControlRotation(CameraRotation);
	BaseRotation = CameraRotation;

	//시작 위치에 고정하고 제자리에서 회전 (캐릭터 중심 공전이 아님)
	CameraBoom->SetAbsolute(true, false, false);
	CameraBoom->SetWorldLocation(StartCameraLocation);
	CameraBoom->TargetArmLength = 0.0f;
	CameraBoom->bUsePawnControlRotation = true;

	bIsLookMode = true;
}

void UMPLookControlComponent::EndLookMode()
{
	if (!bIsLookMode)
	{
		return;
	}

	bIsLookMode = false;

	if (CameraBoom)
	{
		CameraBoom->SetAbsolute(bSavedAbsoluteLocation, bSavedAbsoluteRotation, bSavedAbsoluteScale);
		CameraBoom->SetRelativeLocation(SavedBoomRelativeLocation);
		CameraBoom->TargetArmLength = SavedTargetArmLength;
		CameraBoom->bUsePawnControlRotation = bSavedUsePawnControlRotation;
	}

	if (AController* OwnerController = GetOwnerController())
	{
		OwnerController->SetControlRotation(SavedControlRotation);
	}
}

void UMPLookControlComponent::ApplyLookInput(FVector2D LookValue)
{
	if (!bIsLookMode)
	{
		return;
	}

	APawn* OwnerPawn = Cast<APawn>(GetOwner());
	if (!OwnerPawn)
	{
		return;
	}

	OwnerPawn->AddControllerYawInput(LookValue.X * LookSensitivity);
	OwnerPawn->AddControllerPitchInput((bInvertPitch ? -LookValue.Y : LookValue.Y) * LookSensitivity);
}
