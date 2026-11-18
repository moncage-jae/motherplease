#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "MPCharacterTypes.h"
#include "MPCharacter.generated.h"

class USpringArmComponent;
class UCameraComponent;
class UInputAction;
class UInputMappingContext;
class UMPArmControlComponent;
class UMPLookControlComponent;
class UMPInputContextSubsystem;
struct FInputActionValue;

//어떤 Requester가 어떤 모듈을 켰는지 기록
struct FMPControlRequest
{
    TWeakObjectPtr<UObject> Requester;
    TArray<EMPCharacterControl> Controls;
};

UCLASS()
class KUMAMARU_API AMPCharacter : public ACharacter
{
    GENERATED_BODY()

public:
    AMPCharacter();

    virtual void SetupPlayerInputComponent(UInputComponent* PlayerInputComponent) override;

    //외부(미니게임)는 어떤 모듈을 켤지만 요청한다
    UFUNCTION(BlueprintCallable, Category = "Character Control")
    void EnableControls(UObject* Requester, const TArray<EMPCharacterControl>& Controls);

    UFUNCTION(BlueprintCallable, Category = "Character Control")
    void DisableControls(UObject* Requester);

protected:
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

    UPROPERTY(EditDefaultsOnly, Category = "Input")
    TObjectPtr<UInputAction> ArmMoveAction;

    UPROPERTY(EditDefaultsOnly, Category = "Input")
    TObjectPtr<UInputAction> LookAction;

    UPROPERTY(EditDefaultsOnly, Category = "Input")
    TObjectPtr<UInputMappingContext> ArmContext;

    UPROPERTY(EditDefaultsOnly, Category = "Input")
    TObjectPtr<UInputMappingContext> LookContext;

    UPROPERTY(EditDefaultsOnly, Category = "Input")
    int32 ControlContextPriority = 10;

private:
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Camera", meta = (AllowPrivateAccess = "true"))
    TObjectPtr<USpringArmComponent> CameraBoom;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Camera", meta = (AllowPrivateAccess = "true"))
    TObjectPtr<UCameraComponent> FollowCamera;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Control", meta = (AllowPrivateAccess = "true"))
    TObjectPtr<UMPArmControlComponent> ArmControl;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Control", meta = (AllowPrivateAccess = "true"))
    TObjectPtr<UMPLookControlComponent> LookControl;

    TArray<FMPControlRequest> ActiveControlRequests;

    UMPInputContextSubsystem* GetInputContextSubsystem() const;
    UInputMappingContext* GetContextForControl(EMPCharacterControl Control) const;
    bool IsControlEnabledByOther(const UObject* Requester, EMPCharacterControl Control) const;

    void HandleArmMove(const FInputActionValue& Value);
    void HandleLook(const FInputActionValue& Value);
};
