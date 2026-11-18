#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "MPInputContextSubsystem.generated.h"

class UInputMappingContext;
class UEnhancedInputLocalPlayerSubsystem;

USTRUCT()
struct FMPInputContextEntry
{
    GENERATED_BODY()

    UPROPERTY()
    TWeakObjectPtr<UObject> Owner;

    UPROPERTY()
    TObjectPtr<UInputMappingContext> Context = nullptr;

    UPROPERTY()
    int32 Priority = 0;

    UPROPERTY()
    bool bExclusive = false;
};

//게임플레이 IMC는 전부 이 서브시스템을 통해서만 추가한다 (EI에 직접 AddMappingContext 금지)
UCLASS()
class KUMAMARU_API UMPInputContextSubsystem : public UWorldSubsystem
{
    GENERATED_BODY()

public:
    virtual void Deinitialize() override;

    void PushContext(UObject* Owner, UInputMappingContext* Context, int32 Priority, bool bExclusive);
    void PopContext(UObject* Owner);            //해당 Owner가 넣은 항목 전부 제거
    void RefreshContexts();                     //외부에서 LocalPlayer 준비 후 재적용용

protected:
    virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;

private:
    UPROPERTY(Transient)
    TArray<FMPInputContextEntry> ContextStack;                      //Push 순서 (마지막이 가장 최근)

    UPROPERTY(Transient)
    TArray<TObjectPtr<UInputMappingContext>> AppliedContexts;       //이 서브시스템이 EI에 추가한 IMC

    TWeakObjectPtr<UEnhancedInputLocalPlayerSubsystem> AppliedInputSubsystem;   //IMC를 추가한 대상 (제거용)

    bool bIsDeinitialized = false;

    UEnhancedInputLocalPlayerSubsystem* FindInputSubsystem() const;
    void RebuildContexts();
    void RemoveAppliedContexts();
};
