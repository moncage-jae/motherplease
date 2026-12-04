#include "MPGameProgressSubsystem.h"
#include "MPGameSettings.h"
#include "MPChapterSubsystem.h"
#include "MPSaveGame.h"
#include "Data/MPGameFlowData.h"
#include "Data/MPChapterData.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetInternationalizationLibrary.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "TimerManager.h"
#include "UObject/UObjectGlobals.h"

DEFINE_LOG_CATEGORY_STATIC(LogMPGameProgress, Log, All);

namespace
{
	const TCHAR* MPSaveSlot = TEXT("MPSave");

	const UMPSaveGame* LoadSave()
	{
		return Cast<UMPSaveGame>(UGameplayStatics::LoadGameFromSlot(MPSaveSlot, 0));
	}
}

void UMPGameProgressSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);

	//SaveProgress가 세이브를 통째로 다시 쓰므로 이전 기록을 먼저 읽어 둠
	if (const UMPSaveGame* Save = LoadSave())
	{
		Flags = Save->Flags;
		ClearedChapterCount = Save->ClearedChapterCount;
		PlayTimeSeconds = Save->PlayTimeSeconds;
	}
	else if (HasSaveGame())
	{
		bSaveUnreadable = true;
		UE_LOG(LogMPGameProgress, Error, TEXT("세이브 파일을 읽을 수 없음 - 세이브 초기화 전까지 챕터를 열지 않음"));
	}

	FCoreUObjectDelegates::PreLoadMap.AddUObject(this, &UMPGameProgressSubsystem::HandlePreLoadMap);
	FCoreUObjectDelegates::PostLoadMapWithWorld.AddUObject(this, &UMPGameProgressSubsystem::HandlePostLoadMap);
}

void UMPGameProgressSubsystem::Deinitialize()
{
	StopPlayTime();		//챕터 도중에 게임을 끈 경우
	FCoreUObjectDelegates::PreLoadMap.RemoveAll(this);
	FCoreUObjectDelegates::PostLoadMapWithWorld.RemoveAll(this);

	Super::Deinitialize();
}

void UMPGameProgressSubsystem::StartGame()
{
	Flags.Reset();		//새 게임
	StartChapterAt(0);
}

void UMPGameProgressSubsystem::StartChapterAt(int32 Index)
{
	OpenChapter(Index, NAME_None);
}

bool UMPGameProgressSubsystem::ContinueGame()
{
	const UMPSaveGame* Save = LoadSave();
	if (!Save)
	{
		UE_LOG(LogMPGameProgress, Warning, TEXT("ContinueGame 실패 - 저장이 없거나 읽을 수 없음"));
		return false;
	}

	Flags = Save->Flags;
	return OpenChapter(Save->ChapterIndex, Save->StepID);
}

bool UMPGameProgressSubsystem::HasSaveGame() const
{
	return UGameplayStatics::DoesSaveGameExist(MPSaveSlot, 0);
}

bool UMPGameProgressSubsystem::DeleteSaveGame()
{
	if (HasSaveGame() && !UGameplayStatics::DeleteGameInSlot(MPSaveSlot, 0))
	{
		UE_LOG(LogMPGameProgress, Error, TEXT("[Progress] 세이브 삭제 실패"));
		return false;
	}

	Flags.Reset();
	ClearedChapterCount = 0;
	PlayTimeSeconds = 0.0;
	PlayStartTime = 0.0;
	bSaveUnreadable = false;
	UE_LOG(LogMPGameProgress, Log, TEXT("[Progress] 세이브 삭제"));
	return true;
}

int32 UMPGameProgressSubsystem::GetSavedChapterIndex() const
{
	const UMPSaveGame* Save = LoadSave();
	return Save ? Save->ChapterIndex : INDEX_NONE;
}

double UMPGameProgressSubsystem::GetPlayTimeSeconds() const
{
	return PlayTimeSeconds + (PlayStartTime > 0.0 ? FPlatformTime::Seconds() - PlayStartTime : 0.0);
}

FString UMPGameProgressSubsystem::FormatPlayTime(double Seconds)
{
	const int32 Total = FMath::FloorToInt32(Seconds);
	return FString::Printf(TEXT("%02d:%02d:%02d"), Total / 3600, Total / 60 % 60, Total % 60);
}

void UMPGameProgressSubsystem::StopPlayTime()
{
	if (PlayStartTime <= 0.0)
	{
		return;
	}

	PlayTimeSeconds = GetPlayTimeSeconds();
	PlayStartTime = 0.0;

	//이어하기 지점은 그대로 두고 시간만 바꿈
	UMPSaveGame* Save = Cast<UMPSaveGame>(UGameplayStatics::LoadGameFromSlot(MPSaveSlot, 0));
	if (!Save)
	{
		UE_LOG(LogMPGameProgress, Warning, TEXT("[Progress] 플레이 시간 저장 실패 - 세이브를 읽을 수 없음"));
		return;
	}

	Save->PlayTimeSeconds = PlayTimeSeconds;
	if (UGameplayStatics::SaveGameToSlot(Save, MPSaveSlot, 0))
	{
		UE_LOG(LogMPGameProgress, Log, TEXT("[Progress] 플레이 시간 저장 - %s"), *FormatPlayTime(PlayTimeSeconds));
	}
	else
	{
		UE_LOG(LogMPGameProgress, Error, TEXT("[Progress] 플레이 시간 저장 실패"));
	}
}

bool UMPGameProgressSubsystem::IsChapterUnlocked(int32 Index)
{
	const UMPGameFlowData* Flow = LoadGameFlowData();
	return Flow && !bSaveUnreadable && CanOpenChapter(Index, ClearedChapterCount, Flow->GetChapters().Num());
}

bool UMPGameProgressSubsystem::SetLanguage(const FString& Culture)
{
	//저장(GameUserSettings.ini)과 다음 실행 때 다시 적용은 엔진이 처리
	if (!UKismetInternationalizationLibrary::SetCurrentCulture(Culture, true))
	{
		UE_LOG(LogMPGameProgress, Warning, TEXT("SetLanguage 실패 - 알 수 없는 Culture: %s"), *Culture);
		return false;
	}

	UE_LOG(LogMPGameProgress, Log, TEXT("[Progress] 언어 변경: %s"), *Culture);
	return true;
}

const UMPGameFlowData* UMPGameProgressSubsystem::LoadGameFlowData()
{
	if (!GameFlowData)
	{
		GameFlowData = GetDefault<UMPGameSettings>()->GameFlowData.LoadSynchronous();
	}

	return GameFlowData;
}

bool UMPGameProgressSubsystem::OpenChapter(int32 Index, FName StartStepID)
{
	if (bSaveUnreadable)
	{
		UE_LOG(LogMPGameProgress, Warning, TEXT("챕터 열기 실패 - 읽을 수 없는 세이브가 있음. 세이브 초기화 필요"));
		return false;
	}

	const UMPGameFlowData* Flow = LoadGameFlowData();
	if (!Flow)
	{
		UE_LOG(LogMPGameProgress, Warning, TEXT("챕터 열기 실패 - MP Game 설정의 GameFlowData가 비어 있음"));
		return false;
	}

	if (!Flow->GetChapters().IsValidIndex(Index))
	{
		UE_LOG(LogMPGameProgress, Warning, TEXT("챕터 열기 실패 - 잘못된 Index: %d (챕터 수: %d)"), Index, Flow->GetChapters().Num());
		return false;
	}

	const FMPGameFlowEntry& Entry = Flow->GetChapters()[Index];
	if (Entry.Map.IsNull())
	{
		UE_LOG(LogMPGameProgress, Warning, TEXT("챕터 열기 실패 - Chapter %d의 Map이 비어 있음"), Index);
		return false;
	}

	UE_LOG(LogMPGameProgress, Log, TEXT("[Progress] Chapter %d 맵 열기: %s (시작 Step: %s)"),
		Index, *Entry.Map.GetLongPackageName(), *StartStepID.ToString());

	PendingChapterIndex = Index;
	PendingStartStepID = StartStepID;
	UGameplayStatics::OpenLevelBySoftObjectPtr(GetGameInstance(), Entry.Map);
	return true;
}

void UMPGameProgressSubsystem::HandlePostLoadMap(UWorld* LoadedWorld)
{
	if (PendingChapterIndex == INDEX_NONE || !IsValid(LoadedWorld) || LoadedWorld->GetGameInstance() != GetGameInstance())
	{
		return;		//기다리는 챕터가 없거나, 다른 GameInstance(PIE 다른 창)의 월드
	}

	const int32 Index = PendingChapterIndex;
	PendingChapterIndex = INDEX_NONE;
	const FName StartStepID = PendingStartStepID;
	PendingStartStepID = NAME_None;

	const FMPGameFlowEntry& Entry = GameFlowData->GetChapters()[Index];
	const FString LoadedPackage = UWorld::RemovePIEPrefix(LoadedWorld->GetOutermost()->GetName());

	if (LoadedPackage != Entry.Map.GetLongPackageName())
	{
		UE_LOG(LogMPGameProgress, Warning, TEXT("기다리던 맵이 아님 - 기다림: %s, 로드됨: %s (Chapter %d 시작 취소)"),
			*Entry.Map.GetLongPackageName(), *LoadedPackage, Index);
		return;
	}

	//Pawn/위젯/LocalPlayer가 준비된 다음 틱에 시작
	LoadedWorld->GetTimerManager().SetTimerForNextTick(FTimerDelegate::CreateUObject(
		this, &UMPGameProgressSubsystem::StartPendingChapter, TWeakObjectPtr<UWorld>(LoadedWorld), Index, StartStepID));
}

void UMPGameProgressSubsystem::StartPendingChapter(TWeakObjectPtr<UWorld> WeakWorld, int32 Index, FName StartStepID)
{
	UWorld* World = WeakWorld.Get();
	UMPChapterSubsystem* ChapterSubsystem = World ? World->GetSubsystem<UMPChapterSubsystem>() : nullptr;
	if (!ChapterSubsystem)
	{
		UE_LOG(LogMPGameProgress, Warning, TEXT("Chapter %d 시작 실패 - 챕터 서브시스템이 없음"), Index);
		return;
	}

	UMPChapterData* ChapterData = GameFlowData->GetChapters()[Index].Chapter.LoadSynchronous();
	if (!ChapterData)
	{
		UE_LOG(LogMPGameProgress, Warning, TEXT("Chapter %d 시작 실패 - Chapter 데이터가 비어 있음"), Index);
		return;
	}

	//스텝 0이 체크포인트면 StartChapter 안에서 바로 저장되므로 먼저 채워 둠
	CurrentChapterIndex = Index;
	CurrentChapterData = ChapterData;
	CurrentStepID = StartStepID;
	ChapterSubsystem->OnCheckpointReached.AddUniqueDynamic(this, &UMPGameProgressSubsystem::HandleCheckpointReached);

	//시작 화면이 UI Only로 키보드를 가져간 채 맵이 바뀌므로 게임으로 돌려줌
	if (APlayerController* PlayerController = World->GetFirstPlayerController())
	{
		PlayerController->SetInputMode(FInputModeGameOnly());
	}

	if (StartStepID.IsNone())
	{
		SaveProgress(NAME_None);		//챕터 처음도 이어하기 지점
	}

	PlayStartTime = FPlatformTime::Seconds();
	if (!ChapterSubsystem->StartChapter(ChapterData,
		FMPOnExecutionFinished::CreateUObject(this, &UMPGameProgressSubsystem::HandleChapterFinished, Index), StartStepID))
	{
		PlayStartTime = 0.0;
		CurrentChapterIndex = INDEX_NONE;
		CurrentChapterData = nullptr;
	}
}

void UMPGameProgressSubsystem::HandleCheckpointReached(UMPChapterData* ChapterData, FName StepID)
{
	if (ChapterData == CurrentChapterData)
	{
		SaveProgress(StepID);
	}
}

void UMPGameProgressSubsystem::SaveProgress(FName StepID)
{
	CurrentStepID = StepID;

	UMPSaveGame* Save = NewObject<UMPSaveGame>();
	Save->ChapterIndex = CurrentChapterIndex;
	Save->StepID = StepID;
	Save->Flags = Flags;
	Save->ClearedChapterCount = ClearedChapterCount;
	Save->PlayTimeSeconds = GetPlayTimeSeconds();

	if (UGameplayStatics::SaveGameToSlot(Save, MPSaveSlot, 0))
	{
		UE_LOG(LogMPGameProgress, Log, TEXT("[Progress] 저장 - Chapter %d, Step '%s'"), CurrentChapterIndex, *StepID.ToString());
	}
	else
	{
		UE_LOG(LogMPGameProgress, Error, TEXT("[Progress] 저장 실패 - Chapter %d, Step '%s'"), CurrentChapterIndex, *StepID.ToString());
	}
}

void UMPGameProgressSubsystem::HandleChapterFinished(EMPFinishResult Result, int32 Index)
{
	StopPlayTime();
	CurrentChapterData = nullptr;

	if (Result != EMPFinishResult::Completed)
	{
		UE_LOG(LogMPGameProgress, Warning, TEXT("[Progress] Chapter %d가 완료되지 않음 (Result: %s) - 진행 멈춤"),
			Index, *UEnum::GetValueAsString(Result));
		return;
	}

	ClearedChapterCount = FMath::Max(ClearedChapterCount, Index + 1);
	SaveProgress(CurrentStepID);		//이어하기 지점은 그대로 두고 클리어 기록만 더함

	const int32 NextIndex = Index + 1;
	if (!GameFlowData || !GameFlowData->GetChapters().IsValidIndex(NextIndex))
	{
		UE_LOG(LogMPGameProgress, Log, TEXT("[Progress] 마지막 챕터 완료 - 게임 끝"));
		return;
	}

	StartChapterAt(NextIndex);		//OpenLevel은 다음 틱에 이동하므로 콜백 안에서 불러도 안전
}
