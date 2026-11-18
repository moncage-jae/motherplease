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
