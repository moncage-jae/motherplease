#include "MPMiniGame1Machine.h"
#include "MPMiniGame1CameraShake.h"
#include "UI/MPMiniGame1Widget.h"
#include "Subsystem/MPDialogueSubsystem.h"
#include "Subsystem/MPChapterSubsystem.h"
#include "ArmControlComponent.h"
#include "EnhancedInputComponent.h"
#include "InputAction.h"
#include "LevelSequence.h"
#include "LevelSequenceActor.h"
#include "LevelSequencePlayer.h"
#include "Components/AudioComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Camera/PlayerCameraManager.h"
#include "Kismet/GameplayStatics.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "TimerManager.h"

DEFINE_LOG_CATEGORY_STATIC(LogMPMiniGame1, Log, All);

AMPMiniGame1Machine::AMPMiniGame1Machine()
{
	FirstMoveShake = UMPMiniGame1CameraShake::StaticClass();
}

void AMPMiniGame1Machine::SetupMiniGameInput(UEnhancedInputComponent* EnhancedInput)
{
	if (!EnhancedInput)
	{
		UE_LOG(LogMPMiniGame1, Warning, TEXT("EnhancedInputComponent가 없어 입력을 받을 수 없음"));
		return;
	}

	if (DirectionAction)
	{
		EnhancedInput->BindAction(DirectionAction, ETriggerEvent::Started, this, &AMPMiniGame1Machine::HandleDirection);
	}

	if (InteractAction)
	{
		EnhancedInput->BindAction(InteractAction, ETriggerEvent::Started, this, &AMPMiniGame1Machine::HandleInteract);
	}
}

void AMPMiniGame1Machine::HandleMiniGameStarted()
{
	if (APlayerController* PlayerController = GetWorld()->GetFirstPlayerController())
	{
		bSavedLookIgnored = PlayerController->IsLookInputIgnored();
		PlayerController->SetIgnoreLookInput(true);		//카메라는 고정, 팔만 움직임
		PlayerController->SetShowMouseCursor(false);
		PlayerController->SetInputMode(FInputModeGameOnly());
		if (PlayerController->GetPawn())
		{
			PlayerController->SetViewTargetWithBlend(PlayerController->GetPawn(), 0.f);
		}
	}

	StartLoopSound();
	BeginRound();
}

void AMPMiniGame1Machine::HandleMiniGameFinished(EMPFinishResult Result)
{
	Phase = EMPMiniGame1Phase::None;
	GetWorldTimerManager().ClearAllTimersForObject(this);
	StopLoopSound();

	if (bPlayingDialogue)
	{
		bPlayingDialogue = false;
		if (UMPDialogueSubsystem* Dialogue = GetWorld()->GetSubsystem<UMPDialogueSubsystem>())
		{
			Dialogue->StopDialogue();
		}
	}

	if (Result != EMPFinishResult::Completed && EndSequenceActor)
	{
		EndSequenceActor->GetSequencePlayer()->Stop();
		EndSequenceActor->Destroy();
	}
	EndSequenceActor = nullptr;		//성공이면 화면이 검게 남으므로 시퀀스 마지막 자세를 그대로 둠

	SetArmInputEnabled(true);

	if (APlayerController* PlayerController = GetWorld()->GetFirstPlayerController())
	{
		PlayerController->ResetIgnoreLookInput();
		PlayerController->SetIgnoreLookInput(bSavedLookIgnored);
	}
}

void AMPMiniGame1Machine::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (Phase != EMPMiniGame1Phase::Countdown)
	{
		return;
	}

	RemainingSeconds -= DeltaSeconds;
	if (UMPMiniGame1Widget* Widget = GetWidget())
	{
		Widget->UpdateCountdown(FMath::Max(0, FMath::CeilToInt(RemainingSeconds)), true);
	}

	if (RemainingSeconds <= 0.f)
	{
		StartFailure();
	}
}

void AMPMiniGame1Machine::BeginRound()
{
	if (UArmControlComponent* ArmControl = FindArmControl())
	{
		ArmControl->ResetHandTarget();
	}

	if (UMPMiniGame1Widget* Widget = GetWidget())
	{
		Widget->ResetOverlay();
	}

	ShowPrompt(EMPMiniGame1Phase::FirstPrompt, MoveInstruction);
}

void AMPMiniGame1Machine::ShowPrompt(EMPMiniGame1Phase PromptPhase, const FText& Instruction)
{
	Phase = PromptPhase;
	SetArmInputEnabled(false);		//안내 문구가 사라질 때까지 팔 잠금

	if (UMPMiniGame1Widget* Widget = GetWidget())
	{
		Widget->ShowInstruction(Instruction);
	}

	GetWorldTimerManager().SetTimer(PhaseTimer, this, &AMPMiniGame1Machine::HandlePromptFinished, InstructionSeconds, false);
}

void AMPMiniGame1Machine::HandlePromptFinished()
{
	switch (Phase)
	{
	case EMPMiniGame1Phase::FirstPrompt:
		Phase = EMPMiniGame1Phase::FirstDirection;
		SetArmInputEnabled(true);
		break;

	case EMPMiniGame1Phase::SecondPrompt:
		Phase = EMPMiniGame1Phase::SecondDirection;
		SetArmInputEnabled(true);
		break;

	case EMPMiniGame1Phase::ButtonPrompt:
		Phase = EMPMiniGame1Phase::Countdown;
		RemainingSeconds = CountdownSeconds;
		SetArmInputEnabled(true);
		if (UMPMiniGame1Widget* Widget = GetWidget())
		{
			Widget->UpdateCountdown(FMath::CeilToInt(RemainingSeconds), true);
		}
		UE_LOG(LogMPMiniGame1, Log, TEXT("[MiniGame1] 카운트다운 시작: %.0f초"), CountdownSeconds);
		break;

	default:
		break;
	}
}

void AMPMiniGame1Machine::HandleDirection()
{
	if (Phase == EMPMiniGame1Phase::FirstDirection)
	{
		Phase = EMPMiniGame1Phase::FirstDialogue;
		LockArmNextTick();

		APlayerController* PlayerController = GetWorld()->GetFirstPlayerController();
		if (PlayerController && FirstMoveShake)
		{
			PlayerController->ClientStartCameraShake(FirstMoveShake);
		}

		PlayBlock(FirstMoveBlockID, [this]() { ShowPrompt(EMPMiniGame1Phase::SecondPrompt, MoveInstruction); });
	}
	else if (Phase == EMPMiniGame1Phase::SecondDirection)
	{
		Phase = EMPMiniGame1Phase::SecondDialogue;
		LockArmNextTick();
		PlayBlock(SecondMoveBlockID, [this]() { ShowPrompt(EMPMiniGame1Phase::ButtonPrompt, ButtonInstruction); });
	}
}

void AMPMiniGame1Machine::HandleInteract()
{
	if (Phase == EMPMiniGame1Phase::Countdown && IsHandAtButton())
	{
		StartSuccess();
	}
}

void AMPMiniGame1Machine::StartFailure()
{
	Phase = EMPMiniGame1Phase::Failure;
	StopLoopSound();
	SetArmInputEnabled(false);

	if (UMPMiniGame1Widget* Widget = GetWidget())
	{
		Widget->UpdateCountdown(0, false);
	}

	UE_LOG(LogMPMiniGame1, Log, TEXT("[MiniGame1] 시간 초과 - 실패 대사 후 다시 시작"));

	PlayBlock(FailureBlockID, [this]()
	{
		if (UMPMiniGame1Widget* Widget = GetWidget())
		{
			Widget->PlayFailureFade();
		}

		GetWorldTimerManager().SetTimer(PhaseTimer, FTimerDelegate::CreateWeakLambda(this, [this]()
		{
			StartLoopSound();
			BeginRound();
		}), RestartDelaySeconds, false);
	});
}

void AMPMiniGame1Machine::StartSuccess()
{
	Phase = EMPMiniGame1Phase::Success;
	StopLoopSound();
	if (UMPChapterSubsystem* Chapter = GetWorld()->GetSubsystem<UMPChapterSubsystem>())
	{
		Chapter->StopBackgroundSound();		//버튼 성공 순간
	}
	SetArmInputEnabled(false);

	if (UMPMiniGame1Widget* Widget = GetWidget())
	{
		Widget->ResetOverlay();
	}

	UE_LOG(LogMPMiniGame1, Log, TEXT("[MiniGame1] 버튼 성공"));

	bEndSequenceFinished = false;
	bEndDialogueFinished = false;

	ULevelSequence* Sequence = EndSequence.LoadSynchronous();
	ALevelSequenceActor* SequenceActor = nullptr;
	ULevelSequencePlayer* Player = Sequence
		? ULevelSequencePlayer::CreateLevelSequencePlayer(this, Sequence, FMovieSceneSequencePlaybackSettings(), SequenceActor)
		: nullptr;

	if (Player && SequenceActor)
	{
		EndSequenceActor = SequenceActor;
		Player->OnNativeFinished.BindWeakLambda(this, [this]()
		{
			bEndSequenceFinished = true;
			TryFinishSuccess();
		});
		Player->Play();
	}
	else
	{
		UE_LOG(LogMPMiniGame1, Warning, TEXT("끝 시퀀스 재생 실패 - 바로 페이드"));
		bEndSequenceFinished = true;
	}

	PlayBlock(EndSequenceBlockID, [this]()
	{
		bEndDialogueFinished = true;
		TryFinishSuccess();
	});
}

void AMPMiniGame1Machine::TryFinishSuccess()
{
	if (Phase != EMPMiniGame1Phase::Success || !bEndSequenceFinished || !bEndDialogueFinished)
	{
		return;		//시퀀스와 대사가 둘 다 끝나야 함
	}

	Phase = EMPMiniGame1Phase::None;

	APlayerController* PlayerController = GetWorld()->GetFirstPlayerController();
	if (PlayerController && PlayerController->PlayerCameraManager)
	{
		//검은 화면을 유지한 채 끝냄 → 성공 대사는 챕터의 다음 스텝
		PlayerController->PlayerCameraManager->StartCameraFade(0.f, 1.f, EndFadeSeconds, FLinearColor::Black, false, true);
	}

	GetWorldTimerManager().SetTimer(PhaseTimer, FTimerDelegate::CreateWeakLambda(this, [this]()
	{
		FinishMiniGame(EMPFinishResult::Completed);
	}), EndFadeSeconds, false);
}

void AMPMiniGame1Machine::PlayBlock(FName BlockID, TFunction<void()> Then)
{
	UMPDialogueSubsystem* Dialogue = GetWorld()->GetSubsystem<UMPDialogueSubsystem>();

	bPlayingDialogue = !BlockID.IsNone() && Dialogue && Dialogue->PlayDialogueBlock(BlockID,
		FMPOnExecutionFinished::CreateWeakLambda(this, [this, Then](EMPFinishResult)
		{
			bPlayingDialogue = false;
			if (IsMiniGameRunning())
			{
				Then();
			}
		}));

	if (!bPlayingDialogue)
	{
		if (!BlockID.IsNone())
		{
			UE_LOG(LogMPMiniGame1, Warning, TEXT("대사 재생 실패 - BlockID: %s"), *BlockID.ToString());
		}
		Then();
	}
}

void AMPMiniGame1Machine::LockArmNextTick()
{
	//이번 프레임의 팔 움직임은 보여준 뒤 잠금
	GetWorldTimerManager().SetTimerForNextTick(FTimerDelegate::CreateWeakLambda(this, [this]()
	{
		SetArmInputEnabled(false);
	}));
}

void AMPMiniGame1Machine::StartLoopSound()
{
	StopLoopSound();

	USoundBase* Sound = LoopSound.LoadSynchronous();
	if (!Sound)
	{
		return;
	}

	LoopAudio = UGameplayStatics::SpawnSound2D(this, Sound, 1.f, 1.f, 0.f, nullptr, false, false);
	if (LoopAudio)
	{
		LoopAudio->OnAudioFinished.AddDynamic(this, &AMPMiniGame1Machine::HandleLoopSoundFinished);
	}
}

void AMPMiniGame1Machine::StopLoopSound()
{
	if (LoopAudio)
	{
		LoopAudio->OnAudioFinished.RemoveDynamic(this, &AMPMiniGame1Machine::HandleLoopSoundFinished);
		LoopAudio->Stop();
		LoopAudio = nullptr;
	}
}

void AMPMiniGame1Machine::HandleLoopSoundFinished()
{
	if (LoopAudio)
	{
		LoopAudio->Play(0.f);
	}
}

UArmControlComponent* AMPMiniGame1Machine::FindArmControl() const
{
	APlayerController* PlayerController = GetWorld()->GetFirstPlayerController();
	APawn* Pawn = PlayerController ? PlayerController->GetPawn() : nullptr;
	return Pawn ? Pawn->FindComponentByClass<UArmControlComponent>() : nullptr;
}

void AMPMiniGame1Machine::SetArmInputEnabled(bool bEnabled) const
{
	if (UArmControlComponent* ArmControl = FindArmControl())
	{
		ArmControl->SetArmInputEnabled(bEnabled);
	}
}

bool AMPMiniGame1Machine::IsHandAtButton() const
{
	UArmControlComponent* ArmControl = FindArmControl();
	if (!ArmControl)
	{
		return false;
	}

	for (TActorIterator<AActor> It(GetWorld()); It; ++It)
	{
		const UStaticMeshComponent* MeshComponent = It->FindComponentByClass<UStaticMeshComponent>();
		const UStaticMesh* Mesh = MeshComponent ? MeshComponent->GetStaticMesh() : nullptr;
		if (!Mesh || !Mesh->GetFName().IsEqual(ButtonMeshName, ENameCase::IgnoreCase))
		{
			continue;
		}

		const float Distance = FVector::Dist(ArmControl->GetHandWorldLocation(), It->GetComponentsBoundingBox(true).GetCenter());
		UE_LOG(LogMPMiniGame1, Log, TEXT("[MiniGame1] 손-버튼 거리: %.2f cm (기준 %.2f)"), Distance, ButtonReachDistance);
		return Distance <= ButtonReachDistance;
	}

	UE_LOG(LogMPMiniGame1, Warning, TEXT("버튼 액터를 찾지 못함 - Mesh: %s"), *ButtonMeshName.ToString());
	return false;
}

UMPMiniGame1Widget* AMPMiniGame1Machine::GetWidget() const
{
	return Cast<UMPMiniGame1Widget>(GetHudWidget());
}
