#pragma once

#include "CoreMinimal.h"
#include "MPCharacterTypes.generated.h"

UENUM(BlueprintType)
enum class EMPCharacterControl : uint8      //캐릭터 조작 모듈 (모듈마다 IA와 IMC가 따로 있음)
{
    Arm,
    Look
};
