// Fill out your copyright notice in the Description page of Project Settings.

#include "KumaGameInstance.h"

#include "Components/AudioComponent.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"
#include "TimerManager.h"
#include "UObject/UObjectGlobals.h"

DEFINE_LOG_CATEGORY_STATIC(LogKumaSave, Log, All);

void UKumaGameInstance::Init()
{
	Super::Init();

	FCoreUObjectDelegates::PreLoadMap.AddUObject(this, &UKumaGameInstance::HandlePreLoadMap);
	FCoreUObjectDelegates::PostLoadMapWithWorld.AddUObject(this, &UKumaGameInstance::HandlePostLoadMapWithWorld);
	UpdateStartSceneBgmForWorld(GetWorld());
}

void UKumaGameInstance::Shutdown()
{
	StopStartSceneBgm();
	FCoreUObjectDelegates::PreLoadMap.RemoveAll(this);
	FCoreUObjectDelegates::PostLoadMapWithWorld.RemoveAll(this);

	Super::Shutdown();
}

void UKumaGameInstance::HandlePreLoadMap(const FString& MapName)
{
	StopStartSceneBgm();
}

void UKumaGameInstance::HandlePostLoadMapWithWorld(UWorld* LoadedWorld)
{
	UpdateStartSceneBgmForWorld(LoadedWorld);
}

void UKumaGameInstance::UpdateStartSceneBgmForWorld(UWorld* LoadedWorld)
{
	if (!LoadedWorld || !LoadedWorld->IsGameWorld())
	{
		return;
	}

	const FName CurrentLevelName(*UGameplayStatics::GetCurrentLevelName(LoadedWorld, true));
	if (CurrentLevelName.IsEqual(StartSceneLevelName, ENameCase::IgnoreCase))
	{
		// PIE creates the world before its audio device is attached. Starting on
		// the next tick guarantees that SpawnSound2D has an audio device to use.
		LoadedWorld->GetTimerManager().SetTimerForNextTick(
			FTimerDelegate::CreateUObject(this, &UKumaGameInstance::StartStartSceneBgm, LoadedWorld));
	}
	else
	{
		StopStartSceneBgm();
	}
}

void UKumaGameInstance::StartStartSceneBgm(UWorld* World)
{
	if (!World || (StartSceneBgmAudioComponent && StartSceneBgmAudioComponent->IsPlaying()))
	{
		return;
	}

	StopStartSceneBgm();

	USoundBase* BgmSound = StartSceneBgmSound.LoadSynchronous();
	if (!BgmSound)
	{
		UE_LOG(LogKumaSave, Warning, TEXT("[KumaAudio] Could not load StartScene BGM: %s"), *StartSceneBgmSound.ToSoftObjectPath().ToString());
		return;
	}

	bStartSceneBgmShouldLoop = true;
	StartSceneBgmAudioComponent = UGameplayStatics::SpawnSound2D(World, BgmSound, 1.f, 1.f, 0.f, nullptr, false, false);
	if (!StartSceneBgmAudioComponent)
	{
		bStartSceneBgmShouldLoop = false;
		UE_LOG(LogKumaSave, Warning, TEXT("[KumaAudio] Could not create the StartScene BGM audio component."));
		return;
	}

	StartSceneBgmAudioComponent->OnAudioFinished.AddDynamic(this, &UKumaGameInstance::HandleStartSceneBgmFinished);
	UE_LOG(LogKumaSave, Log, TEXT("[KumaAudio] StartScene BGM started and will loop while StartScene is active."));
}

void UKumaGameInstance::StopStartSceneBgm()
{
	bStartSceneBgmShouldLoop = false;
	if (StartSceneBgmAudioComponent)
	{
		StartSceneBgmAudioComponent->OnAudioFinished.RemoveDynamic(this, &UKumaGameInstance::HandleStartSceneBgmFinished);
		StartSceneBgmAudioComponent->Stop();
		StartSceneBgmAudioComponent = nullptr;
		UE_LOG(LogKumaSave, Log, TEXT("[KumaAudio] StartScene BGM stopped."));
	}
}

void UKumaGameInstance::HandleStartSceneBgmFinished()
{
	if (bStartSceneBgmShouldLoop && StartSceneBgmAudioComponent)
	{
		StartSceneBgmAudioComponent->Play(0.f);
	}
}
