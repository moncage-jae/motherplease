#include "MPMiniGame0Butterfly.h"
#include "Subsystem/MPDialogueSubsystem.h"
#include "Subsystem/MPChapterSubsystem.h"
#include "AMPPlayerCharacter.h"
#include "ArmControlComponent.h"
#include "UI/MPEyeDragWidget.h"
#include "LevelSequence.h"
#include "LevelSequenceActor.h"
#include "LevelSequencePlayer.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"

DEFINE_LOG_CATEGORY_STATIC(LogMPMiniGame0, Log, All);

void AMPMiniGame0Butterfly::HandleMiniGameStarted()
{
	if (Moves.IsEmpty())
	{
		UE_LOG(LogMPMiniGame0, Warning, TEXT("Moves가 비어 있음 - %s"), *GetName());
		FinishMiniGame(EMPFinishResult::Failed);
		return;
	}

	APlayerController* PlayerController = GetWorld()->GetFirstPlayerController();
	bSavedLookIgnored = PlayerController && PlayerController->IsLookInputIgnored();

	SetArmInputEnabled(false);
	BeginLookMode();

	EyeWidget = Cast<UMPEyeDragWidget>(GetHudWidget());
	if (!EyeWidget)
	{
		UE_LOG(LogMPMiniGame0, Warning, TEXT("HudWidgetClass가 UMPEyeDragWidget이 아님 - 시점 조작 불가 (%s)"), *GetName());
	}

	PlayMove(0);
}

void AMPMiniGame0Butterfly::HandleMiniGameFinished(EMPFinishResult Result)
{
	bSearching = false;

	if (bPlayingFoundDialogue)
	{
		bPlayingFoundDialogue = false;
		if (UMPDialogueSubsystem* Dialogue = GetWorld()->GetSubsystem<UMPDialogueSubsystem>())
		{
			Dialogue->StopDialogue();		//중간에 멈추면 내가 튼 대사도 멈춤
		}
	}

	StopButterflySequence();
	SetArmInputEnabled(true);
	EyeWidget = nullptr;		//HUD는 베이스 Cleanup에서 이미 제거됨

	if (APlayerController* PlayerController = GetWorld()->GetFirstPlayerController())
	{
		PlayerController->ResetIgnoreLookInput();
		PlayerController->SetIgnoreLookInput(bSavedLookIgnored);	//false면 카운터가 0 아래로 안 내려가므로 그대로 0
		PlayerController->SetShowMouseCursor(false);
		PlayerController->SetInputMode(FInputModeGameOnly());
	}
}

void AMPMiniGame0Butterfly::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	ApplyEyeDrag(DeltaSeconds);		//날아가는 중에도 조작 가능. 판정만 bSearching으로 막음

	if (bSearching && IsButterflyAtReticle())
	{
		HandleButterflyFound();
	}
}

void AMPMiniGame0Butterfly::PlayMove(int32 Index)
{
	StopButterflySequence();		//이전 나비는 다음 이동이 시작될 때 지움 (찾는 동안은 보여야 함)
	MoveIndex = Index;
	bSearching = false;

	ULevelSequence* Sequence = Moves[Index].Sequence.LoadSynchronous();

	FMovieSceneSequencePlaybackSettings Settings;
	Settings.bPauseAtEnd = true;		//끝 프레임에서 멈춰 나비가 그 자리에 남음

	ALevelSequenceActor* SequenceActor = nullptr;
	ULevelSequencePlayer* Player = Sequence
		? ULevelSequencePlayer::CreateLevelSequencePlayer(this, Sequence, Settings, SequenceActor)
		: nullptr;

	if (!Player || !SequenceActor)
	{
		UE_LOG(LogMPMiniGame0, Warning, TEXT("나비 시퀀스 재생 실패 (Move %d) - 바로 찾기 시작"), Index);
		BeginSearch();
		return;
	}

	ButterflySequenceActor = SequenceActor;
	Player->SetDisableCameraCuts(true);		//나비 시퀀스가 플레이어 카메라를 가져가지 않게
	SequenceActor->PlaybackSettings.FinishCompletionStateOverride = EMovieSceneCompletionModeOverride::ForceKeepState;
	Player->SetCompletionModeOverride(EMovieSceneCompletionModeOverride::ForceKeepState);
	Player->OnNativeFinished.BindUObject(this, &AMPMiniGame0Butterfly::BeginSearch);
	Player->Play();
}

void AMPMiniGame0Butterfly::BeginSearch()
{
	bSearching = true;
}

void AMPMiniGame0Butterfly::HandleButterflyFound()
{
	bSearching = false;
	if (EyeWidget)
	{
		EyeWidget->ForceRelease();
		EyeWidget->SetGrabBlocked(true);	//대사 중 잡기 막음. GoToNextMove에서 풂
	}
	UE_LOG(LogMPMiniGame0, Log, TEXT("[MiniGame0] 나비 찾음 (Move %d)"), MoveIndex + 1);

	const FName BlockID = Moves[MoveIndex].FoundDialogueBlockID;
	if (BlockID.IsNone())
	{
		GoToNextMove();
		return;
	}

	UMPDialogueSubsystem* Dialogue = GetWorld()->GetSubsystem<UMPDialogueSubsystem>();
	bPlayingFoundDialogue = Dialogue && Dialogue->PlayDialogueBlock(BlockID,
		FMPOnExecutionFinished::CreateWeakLambda(this, [this](EMPFinishResult)
		{
			bPlayingFoundDialogue = false;
			GoToNextMove();
		}));

	if (!bPlayingFoundDialogue)
	{
		UE_LOG(LogMPMiniGame0, Warning, TEXT("찾음 대사 재생 실패 - BlockID: %s"), *BlockID.ToString());
		GoToNextMove();
	}
}

void AMPMiniGame0Butterfly::GoToNextMove()
{
	if (!IsMiniGameRunning())
	{
		return;		//StopDialogue로 온 콜백
	}

	if (EyeWidget)
	{
		EyeWidget->SetGrabBlocked(false);
	}

	if (Moves.IsValidIndex(MoveIndex + 1))
	{
		PlayMove(MoveIndex + 1);
	}
	else
	{
		if (UMPChapterSubsystem* Chapter = GetWorld()->GetSubsystem<UMPChapterSubsystem>())
		{
			Chapter->StopBackgroundSound();		//마지막 나비를 찾는 순간 (예전과 같은 시점)
		}
		FinishMiniGame(EMPFinishResult::Completed);
	}
}

void AMPMiniGame0Butterfly::StopButterflySequence()
{
	if (ButterflySequenceActor)
	{
		ButterflySequenceActor->GetSequencePlayer()->Stop();
		ButterflySequenceActor->Destroy();
		ButterflySequenceActor = nullptr;
	}
}

void AMPMiniGame0Butterfly::BeginLookMode()
{
	APlayerController* PlayerController = GetWorld()->GetFirstPlayerController();
	if (!PlayerController)
	{
		return;
	}

	//마우스 축 시점 이동은 끄고, 회전은 ApplyEyeDrag가 ControlRotation을 직접 바꿈
	PlayerController->ResetIgnoreLookInput();
	PlayerController->SetIgnoreLookInput(true);

	if (PlayerController->GetPawn())
	{
		PlayerController->SetViewTargetWithBlend(PlayerController->GetPawn(), 0.f);
	}

	if (AAMPPlayerCharacter* PlayerCharacter = Cast<AAMPPlayerCharacter>(PlayerController->GetPawn()))
	{
		PlayerCharacter->SetMiniGameLookCameraEnabled(true);	//시작 위치에서 제자리 회전
	}

	BaseRotation = PlayerController->GetControlRotation();

	//빨콩을 마우스로 잡으려면 커서와 UI 입력이 필요
	FInputModeGameAndUI InputMode;
	InputMode.SetHideCursorDuringCapture(false);
	InputMode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
	PlayerController->SetInputMode(InputMode);
	PlayerController->SetShowMouseCursor(true);
}

void AMPMiniGame0Butterfly::ApplyEyeDrag(float DeltaSeconds) const
{
	APlayerController* PlayerController = GetWorld()->GetFirstPlayerController();
	const FVector2D Dir = EyeWidget ? EyeWidget->GetDragDirection() : FVector2D::ZeroVector;
	if (!PlayerController || Dir.IsZero())
	{
		return;
	}

	//일정한 속도로 회전. 화면 Y는 아래가 +이므로 위로 끌면(-Y) Pitch가 올라감 = 위를 봄
	const FRotator Rotation = PlayerController->GetControlRotation();
	const float Yaw = FMath::Clamp(FRotator::NormalizeAxis(Rotation.Yaw + Dir.X * LookSpeed * DeltaSeconds - BaseRotation.Yaw), -MaxYaw, MaxYaw);
	const float Pitch = FMath::Clamp(FRotator::NormalizeAxis(Rotation.Pitch - Dir.Y * LookSpeed * DeltaSeconds - BaseRotation.Pitch), -MaxPitch, MaxPitch);
	PlayerController->SetControlRotation(FRotator(BaseRotation.Pitch + Pitch, BaseRotation.Yaw + Yaw, 0.f));
}

void AMPMiniGame0Butterfly::SetArmInputEnabled(bool bEnabled) const
{
	APlayerController* PlayerController = GetWorld()->GetFirstPlayerController();
	APawn* Pawn = PlayerController ? PlayerController->GetPawn() : nullptr;
	if (UArmControlComponent* ArmControl = Pawn ? Pawn->FindComponentByClass<UArmControlComponent>() : nullptr)
	{
		ArmControl->SetArmInputEnabled(bEnabled);
	}
}

bool AMPMiniGame0Butterfly::IsButterflyActor(const AActor* Actor) const
{
	if (!Actor)
	{
		return false;
	}

	if (Actor->GetName().Contains(TEXT("Butterfly"), ESearchCase::IgnoreCase))
	{
		return true;
	}

	const USkeletalMeshComponent* Mesh = Actor->FindComponentByClass<USkeletalMeshComponent>();
	return Mesh && Mesh->GetSkeletalMeshAsset()
		&& Mesh->GetSkeletalMeshAsset()->GetName().Contains(TEXT("Butterfly"), ESearchCase::IgnoreCase);
}

bool AMPMiniGame0Butterfly::IsButterflyAtReticle() const
{
	APlayerController* PlayerController = GetWorld()->GetFirstPlayerController();
	if (!PlayerController)
	{
		return false;
	}

	FVector CameraLocation;
	FRotator CameraRotation;
	PlayerController->GetPlayerViewPoint(CameraLocation, CameraRotation);
	const FVector CameraForward = CameraRotation.Vector();

	//충돌 검사가 아니라 기하 검사: 화면 중앙 광선과 나비 바운드 중심 사이 거리
	for (TActorIterator<AActor> It(GetWorld()); It; ++It)
	{
		if (!IsButterflyActor(*It))
		{
			continue;
		}

		const FVector ButterflyCenter = It->GetComponentsBoundingBox(true).GetCenter();
		const float Depth = FVector::DotProduct(ButterflyCenter - CameraLocation, CameraForward);
		if (Depth > 0.f && FVector::Dist(ButterflyCenter, CameraLocation + CameraForward * Depth) <= ReticleTolerance)
		{
			return true;
		}
	}

	return false;
}
