#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Subsystem/MPFlowTypes.h"
#include "MPScreenWidget.generated.h"

//챕터 Screen 스텝용 전체 화면. 연출이 끝나거나 "다음" 버튼을 누르면 BP가 FinishScreen을 부름
UCLASS(Abstract, Blueprintable)
class KUMAMARU_API UMPScreenWidget : public UUserWidget
{
    GENERATED_BODY()

public:
    void StartScreen(FMPOnExecutionFinished OnFinished);   //화면에 띄우고 완료를 기다림
    void StopScreen();                                      //챕터가 중간에 멈출 때 (Skipped)

    UFUNCTION(BlueprintCallable, Category = "Screen")
    void FinishScreen();

protected:
    virtual void NativeDestruct() override;

private:
    FMPOnExecutionFinished FinishCallback;

    void Finish(EMPFinishResult Result);
};
