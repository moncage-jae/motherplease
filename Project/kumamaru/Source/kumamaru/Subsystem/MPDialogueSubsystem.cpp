#include "MPDialogueSubsystem.h"
#include "Input/MPInputContextSubsystem.h"
#include "Input/MPInputSettings.h"
#include "InputMappingContext.h"
#include "Data/MPSpeakerData.h"
#include "Subsystem/MPGameSettings.h"
#include "Engine/World.h"
#include "Components/AudioComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"
#include "UI/MPDialogueWidget.h"
#include "GameFramework/PlayerController.h"

DEFINE_LOG_CATEGORY_STATIC(LogMPDialogue, Log, All);

bool UMPDialogueSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

void UMPDialogueSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);

	InputContextSubsystem = Collection.InitializeDependency<UMPInputContextSubsystem>();
	if (!IsValid(InputContextSubsystem))
	{
		UE_LOG(LogMPDialogue, Warning, TEXT("InputContext 서브시스템 의존성 초기화 실패"));
	}
}

void UMPDialogueSubsystem::Deinitialize()
{
	PendingFinishCallback.Unbind();		//월드 정리 중에는 다른 서브시스템의 콜백을 부르지 않음
	ResetPlaybackState();				//타이머 Clear, IMC Pop 포함
	InputContextSubsystem = nullptr;

	Super::Deinitialize();
}

void UMPDialogueSubsystem::AdvanceDialogue()
{
	if (!bIsPlaying)
	{
		return;
	}

	const FMPDialogueLine* Line = GetCurrentLine();
	if (!Line)
	{
		return;
	}

	if (Line->AdvanceMode == EMPDialogueAdvanceMode::Auto)
	{
		RequestRevealAll();		//타이핑 중일 때만 전체 표시. 이미 표시됐으면 RequestRevealAll이 무시하고 타이머대로 진행
		return;
	}

	if (Line->AdvanceMode != EMPDialogueAdvanceMode::WaitForInput)
	{
		UE_LOG(LogMPDialogue, Verbose, TEXT("입력 무시 - WaitForInput 줄이 아님 (LineIndex: %d)"), CurrentLineIndex);
		return;
	}

	if (!bLineDisplayed)
	{
		RequestRevealAll();		//타이핑 중 → 전체 표시
		return;
	}

	GoToNextLine();				//표시 완료 → 다음 줄
}

void UMPDialogueSubsystem::ReceiveSignal(FName Signal)
{
	const FMPDialogueLine* Line = bIsPlaying ? GetCurrentLine() : nullptr;
	if (!Line || Line->AdvanceMode != EMPDialogueAdvanceMode::WaitForEvent || Line->EventSignal != Signal)
	{
		return;
	}

	if (!bLineDisplayed)
	{
		bEventSignalReceived = true;		//타이핑이 끝나면 NotifyLineDisplayed에서 넘어감
		return;
	}

	GoToNextLine();
}

void UMPDialogueSubsystem::StopDialogue()
{
	if (bIsPlaying)
	{
		FinishBlock(EMPFinishResult::Skipped);		//IMC Pop, 위젯 숨김까지 기존 종료 경로 그대로
	}
}

void UMPDialogueSubsystem::RequestRevealAll()
{
	if (!bIsPlaying || bLineDisplayed)
	{
		return;
	}

	if (OnRevealAllRequested.IsBound())
	{
		OnRevealAllRequested.Broadcast(CurrentLineIndex);
	}
	else
	{
		NotifyLineDisplayed(CurrentLineIndex);		//위젯이 없어도 진행이 멈추지 않게
	}
}

void UMPDialogueSubsystem::PushDialogueContext()
{
	if (!IsValid(InputContextSubsystem))
	{
		UE_LOG(LogMPDialogue, Warning, TEXT("InputContext 서브시스템이 없어 대사 IMC를 Push하지 못함"));
		return;
	}

	const UMPInputSettings* Settings = GetDefault<UMPInputSettings>();
	UInputMappingContext* Context = Settings->DialogueContext.LoadSynchronous();
	if (!Context)
	{
		UE_LOG(LogMPDialogue, Warning, TEXT("MP Input 설정의 DialogueContext가 비어있음 - 입력 없이 재생"));
		return;
	}

	InputContextSubsystem->PushContext(this, Context, Settings->DialogueContextPriority, true);
}

void UMPDialogueSubsystem::SetDialogueData(const UMPDialogueData* NewData)
{
	if (bIsPlaying)
	{
		UE_LOG(LogMPDialogue, Warning, TEXT("대사 재생 중에는 대사 데이터를 바꿀 수 없음"));
		return;
	}

	DialogueData = NewData;
}

bool UMPDialogueSubsystem::PlayDialogueBlock(FName BlockID, FMPOnExecutionFinished OnFinished)
{
	if (bIsPlaying)
	{
		UE_LOG(LogMPDialogue, Warning, TEXT("현재 진행중인 Block이 있음"));
		return false;
	}

	if (BlockID.IsNone())
	{
		UE_LOG(LogMPDialogue, Warning, TEXT("BlockID가 비어있음"));
		return false;
	}

	if (!IsValid(DialogueData))
	{
		UE_LOG(LogMPDialogue, Warning, TEXT("대사 데이터가 등록되지 않음"));
		return false;
	}

	const FMPDialogueBlock* Block = DialogueData->FindBlock(BlockID);
	if (!Block || Block->Lines.IsEmpty())
	{
		UE_LOG(LogMPDialogue, Warning, TEXT("현재 Block의 데이터가 비어있음"));
		return false;
	}

	EnsureDialogueWidget();		//재생 상태가 되기 전에 만들어야 위젯이 첫 줄을 두 번 받지 않음

	CurrentBlockID = BlockID;
	CurrentLineIndex = 0;
	bIsPlaying = true;
	PendingFinishCallback = MoveTemp(OnFinished);	//재생 시작에 성공했을 때만 보관

	PushDialogueContext();		//대사 중에는 IMC_Dialogue를 Exclusive로

	StartCurrentLine();

	return true;
}

void UMPDialogueSubsystem::NotifyLineDisplayed(int32 LineIndex)
{
	const FMPDialogueLine* Line = GetCurrentLine();

	if (!Line || CurrentLineIndex != LineIndex)
	{
		return;
	}

	if (bLineDisplayed)
	{
		return;
	}

	bLineDisplayed = true;

	switch (Line->AdvanceMode)
	{
	case EMPDialogueAdvanceMode::WaitForInput:
		//입력이 올때까지 대기
		break;

	case EMPDialogueAdvanceMode::Auto:
		GetWorld()->GetTimerManager().SetTimer(
			AutoAdvanceTimerHandle,
			this,
			&UMPDialogueSubsystem::GoToNextLine,
			Line->DelaySeconds,
			false
		);

		break;

	case EMPDialogueAdvanceMode::WaitForEvent:
		if (bEventSignalReceived)
		{
			GoToNextLine();		//타이핑 중에 신호가 먼저 옴
		}
		break;
	}

}

const FMPDialogueLine* UMPDialogueSubsystem::GetCurrentLine() const
{
	if (CurrentBlockID.IsNone() || !IsValid(DialogueData))
	{
		return nullptr;
	}

	const FMPDialogueBlock* Block = DialogueData->FindBlock(CurrentBlockID);

	if (Block == nullptr || !Block->Lines.IsValidIndex(CurrentLineIndex))
	{
		return nullptr;
	}

	return &Block->Lines[CurrentLineIndex];

}

FText UMPDialogueSubsystem::GetSpeakerDisplayName(FName SpeakerID)
{
	if (SpeakerID.IsNone())
	{
		return FText::GetEmpty();
	}

	if (!SpeakerData)
	{
		SpeakerData = GetDefault<UMPGameSettings>()->SpeakerData.LoadSynchronous();
	}

	if (const FText* DisplayName = SpeakerData ? SpeakerData->FindDisplayName(SpeakerID) : nullptr)
	{
		return *DisplayName;
	}

	UE_LOG(LogMPDialogue, Warning, TEXT("SpeakerData에 없는 SpeakerID: %s - ID를 그대로 표시"), *SpeakerID.ToString());
	return FText::FromName(SpeakerID);
}

bool UMPDialogueSubsystem::GetCurrentLineView(FText& OutSpeaker, FText& OutText, int32& OutLineIndex, bool& bOutDisplayed)
{
	const FMPDialogueLine* Line = bIsPlaying ? GetCurrentLine() : nullptr;
	if (!Line)
	{
		return false;
	}

	OutSpeaker = GetSpeakerDisplayName(Line->SpeakerID);
	OutText = Line->DialogueText;
	OutLineIndex = CurrentLineIndex;
	bOutDisplayed = bLineDisplayed;
	return true;
}

void UMPDialogueSubsystem::StartCurrentLine()
{
	const FMPDialogueLine* Line = GetCurrentLine();

	if (!Line)
	{
		FinishBlock(EMPFinishResult::Failed);		//멈춤 방지
		return;
	}

	bLineDisplayed = false;
	bEventSignalReceived = false;

	StopVoice();		//이전 줄 보이스는 줄이 바뀌면 멈춤
	if (USoundBase* Voice = Line->VoiceAudio.LoadSynchronous())
	{
		VoiceAudio = UGameplayStatics::SpawnSound2D(this, Voice);
	}

	OnLineStarted.Broadcast(GetSpeakerDisplayName(Line->SpeakerID), Line->DialogueText, CurrentLineIndex);

	if (!OnLineStarted.IsBound())
	{
		NotifyLineDisplayed(CurrentLineIndex);		//표시할 위젯이 없으면 바로 표시 완료 처리
	}
}

void UMPDialogueSubsystem::GoToNextLine()
{
	GetWorld()->GetTimerManager().ClearTimer(AutoAdvanceTimerHandle);

	++CurrentLineIndex;

	if (GetCurrentLine())
	{
		StartCurrentLine();
	}
	else
	{
		FinishBlock(EMPFinishResult::Completed);
	}

}

void UMPDialogueSubsystem::FinishBlock(EMPFinishResult Result)
{
	const FName FinishedBlockID = CurrentBlockID;

	//콜백 안에서 곧바로 다음 PlayDialogueBlock이 호출될 수 있으므로 먼저 로컬로 옮기고 비운다
	FMPOnExecutionFinished FinishCallback = MoveTemp(PendingFinishCallback);
	PendingFinishCallback.Unbind();

	ResetPlaybackState();

	//UI 표시용 알림
	OnBlockFinished.Broadcast(FinishedBlockID, Result);

	//요청자에게 완료 보고
	FinishCallback.ExecuteIfBound(Result);
}

void UMPDialogueSubsystem::EnsureDialogueWidget()
{
	if (OnLineStarted.IsBound())
	{
		return;		//레벨 BP 등에서 만든 대사창이 이미 듣고 있음
	}

	UClass* WidgetClass = GetDefault<UMPGameSettings>()->DialogueWidgetClass.LoadSynchronous();
	APlayerController* PlayerController = GetWorld()->GetFirstPlayerController();
	if (!WidgetClass || !PlayerController)
	{
		UE_LOG(LogMPDialogue, Warning, TEXT("대사창을 만들 수 없음 - MP Game 설정의 DialogueWidgetClass: %s, PlayerController: %s (대사가 화면에 안 보임)"),
			*GetNameSafe(WidgetClass), *GetNameSafe(PlayerController));
		return;
	}

	if (UMPDialogueWidget* Widget = CreateWidget<UMPDialogueWidget>(PlayerController, WidgetClass))
	{
		Widget->AddToViewport(100);		//미니게임 HUD(500), 화면 스텝(1000)보다 아래
	}
}

void UMPDialogueSubsystem::StopVoice()
{
	if (IsValid(VoiceAudio))		//다 재생되면 자동으로 사라지므로 유효성 확인
	{
		VoiceAudio->Stop();
	}
	VoiceAudio = nullptr;
}

void UMPDialogueSubsystem::ResetPlaybackState()
{
	StopVoice();
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(AutoAdvanceTimerHandle);
	}

	bIsPlaying = false;
	bLineDisplayed = false;
	bEventSignalReceived = false;
	CurrentBlockID = NAME_None;
	CurrentLineIndex = 0;

	if (IsValid(InputContextSubsystem))
	{
		InputContextSubsystem->PopContext(this);	//콜백보다 먼저 Pop → 다음 블록의 Push가 뒤에 옴
	}
}
