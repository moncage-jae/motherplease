#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "../Data/MPChapterData.h"
#include "MPFlowTypes.h"
#include "MPChapterSubsystem.generated.h"

class UMPDialogueSubsystem;

UCLASS()
class KUMAMARU_API UMPChapterSubsystem : public UWorldSubsystem
{
    GENERATED_BODY()

public:
    virtual void Initialize(FSubsystemCollectionBase& Collection) override;
    virtual void Deinitialize() override;

    UFUNCTION(BlueprintCallable, Category = "Chapter")
    void StartChapter(UMPChapterData* ChapterData);

protected:
    virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;

private:
    UPROPERTY(Transient)
    TObjectPtr<UMPChapterData> CurrentChapterData = nullptr;

    UPROPERTY(Transient)
    TObjectPtr<UMPDialogueSubsystem> DialogueSubsystem = nullptr;

    int32 CurrentStepIndex = INDEX_NONE;
    bool bIsStepRunning = false;

    void StartCurrentStep();
    void FinishChapter(EMPFinishResult Result);

    void HandleStepFinished(EMPFinishResult Result, int32 StepIndex);   //모든 스텝 타입의 완료 보고를 받는 곳
};
