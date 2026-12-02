#pragma once

#include "CoreMinimal.h"
#include "MPMiniGameBase.h"
#include "MPTVVideo.generated.h"

class UMediaPlayer;
class UMaterialInterface;
class UStaticMeshComponent;

//TV 화면 메시에 영상을 띄우고, 끝나면 원래 재질로 되돌림. MiniGame 스텝으로 실행 (입력 없음)
UCLASS(Abstract, Blueprintable)
class KUMAMARU_API AMPTVVideo : public AMPMiniGameBase
{
    GENERATED_BODY()

protected:
    virtual void HandleMiniGameStarted() override;
    virtual void HandleMiniGameFinished(EMPFinishResult Result) override;
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

    UPROPERTY(EditDefaultsOnly, Category = "TV")
    TSoftObjectPtr<UMediaPlayer> MediaPlayer;

    UPROPERTY(EditDefaultsOnly, Category = "TV")
    TSoftObjectPtr<UMaterialInterface> VideoMaterial;   //MediaPlayer의 Media Texture를 쓰는 재질

    UPROPERTY(EditDefaultsOnly, Category = "TV")
    FString VideoFile = TEXT("Movies/mp_cave.mp4");     //Content 폴더 기준 (패키징 빌드에서도 같은 경로)

    UPROPERTY(EditDefaultsOnly, Category = "TV")
    FName ScreenMeshName = TEXT("SM_TVStand_Glass");

    UPROPERTY(EditDefaultsOnly, Category = "TV", meta = (ClampMin = "0.01", Units = "s"))
    float StartDelay = 1.f;                             //0이면 SetTimer가 타이머를 지워 버리므로 최소값 있음

private:
    UPROPERTY(Transient)
    TObjectPtr<UMediaPlayer> ActivePlayer;

    UPROPERTY(Transient)
    TObjectPtr<UStaticMeshComponent> ScreenMesh;

    UPROPERTY(Transient)
    TObjectPtr<UMaterialInterface> OriginalMaterial;

    FTimerHandle StartTimer;

    void StartVideo();
    void StopVideo();                                   //여러 번 불려도 안전

    UFUNCTION()
    void HandleVideoEnded();

    UFUNCTION()
    void HandleOpenFailed(FString FailedUrl);
};
