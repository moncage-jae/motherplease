// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Engine/GameInstance.h"
#include "KumaGameInstance.generated.h"

class UAudioComponent;
class USoundBase;
class UWorld;

//시작 화면 BGM만 담당. 챕터 진행과 저장은 UMPGameProgressSubsystem
UCLASS(Config = Game)
class KUMAMARU_API UKumaGameInstance : public UGameInstance
{
	GENERATED_BODY()

public:
	virtual void Init() override;
	virtual void Shutdown() override;

private:
	UPROPERTY(Config, EditAnywhere, Category = "Kuma Start Scene|Audio")
	FName StartSceneLevelName = FName(TEXT("StartScene"));

	UPROPERTY(EditDefaultsOnly, Category = "Kuma Start Scene|Audio")
	TSoftObjectPtr<USoundBase> StartSceneBgmSound = TSoftObjectPtr<USoundBase>(FSoftObjectPath(TEXT("/Game/Audio/MP_themesong.MP_themesong")));

	UPROPERTY(Transient)
	TObjectPtr<UAudioComponent> StartSceneBgmAudioComponent;

	bool bStartSceneBgmShouldLoop = false;

	UFUNCTION()
	void HandleStartSceneBgmFinished();

	void HandlePreLoadMap(const FString& MapName);
	void HandlePostLoadMapWithWorld(UWorld* LoadedWorld);
	void UpdateStartSceneBgmForWorld(UWorld* LoadedWorld);
	void StartStartSceneBgm(UWorld* World);
	void StopStartSceneBgm();
};
