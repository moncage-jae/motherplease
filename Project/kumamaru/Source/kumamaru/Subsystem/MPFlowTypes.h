#pragma once

#include "CoreMinimal.h"
#include "MPFlowTypes.generated.h"

UENUM(BlueprintType)
enum class EMPFinishResult : uint8      //실행 주체의 완료 결과
{
    Completed,
    Failed,
    Skipped
};

//요청한 쪽에게만 완료를 알리는 싱글캐스트 콜백 (Dialogue/MiniGame/Sequence 공용)
DECLARE_DELEGATE_OneParam(FMPOnExecutionFinished, EMPFinishResult);

UENUM(BlueprintType)
enum class EMPStepAdvancePolicy : uint8     //언제 다음 스텝으로 넘어가나
{
    OnFinished,         //이 스텝이 끝나면
    Immediately,        //시작하자마자 (자기는 뒤에서 계속 실행)
    OnSignal            //AdvanceSignal 신호가 오면
};

UENUM(BlueprintType)
enum class EMPStepStopCondition : uint8     //뒤에서 실행 중인 스텝을 언제 멈추나
{
    RunToEnd,               //스스로 끝날 때까지 둠
    StopWhenStepFinishes,   //StopAtStepID 스텝이 끝나면 멈춤
    StopAtChapterEnd        //챕터가 끝날 때 멈춤
};
