#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "MPLookControlComponent.generated.h"

class USpringArmComponent;
class UCameraComponent;
class AController;

UCLASS(ClassGroup = (Custom), meta = (BlueprintSpawnableComponent))
class KUMAMARU_API UMPLookControlComponent : public UActorComponent
{
    GENERATED_BODY()

public:
    void BeginLookMode();
    void EndLookMode();
    void ApplyLookInput(FVector2D LookValue);
    bool IsLookMode() const { return bIsLookMode; }

    UPROPERTY(EditAnywhere, Category = "Look")
    float LookSensitivity = 1.0f;

    UPROPERTY(EditAnywhere, Category = "Look")
    bool bInvertPitch = true;

protected:
    virtual void BeginPlay() override;

private:
    UPROPERTY(Transient)
    TObjectPtr<USpringArmComponent> CameraBoom = nullptr;

    UPROPERTY(Transient)
    TObjectPtr<UCameraComponent> FollowCamera = nullptr;

    FVector StartCameraLocation = FVector::ZeroVector;      //레벨 시작 시 카메라 월드 위치
    FRotator BaseRotation = FRotator::ZeroRotator;          //진입 시점 회전 (2.5c 회전 범위 제한 기준)
    bool bIsLookMode = false;

    //진입 전 상태 (EndLookMode에서 복원)
    bool bSavedAbsoluteLocation = false;
    bool bSavedAbsoluteRotation = false;
    bool bSavedAbsoluteScale = false;
    FVector SavedBoomRelativeLocation = FVector::ZeroVector;
    float SavedTargetArmLength = 0.0f;
    bool bSavedUsePawnControlRotation = false;
    FRotator SavedControlRotation = FRotator::ZeroRotator;

    AController* GetOwnerController() const;
};
