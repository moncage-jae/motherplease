#include "MPInputContextSubsystem.h"
#include "EnhancedInputSubsystems.h"
#include "InputMappingContext.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"

DEFINE_LOG_CATEGORY_STATIC(LogMPInput, Log, All);

bool UMPInputContextSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

void UMPInputContextSubsystem::Deinitialize()
{
	//LocalPlayer는 레벨 전환 후에도 살아 있으므로 추가한 IMC를 남기지 않는다
	RemoveAppliedContexts();
	ContextStack.Reset();
	bIsDeinitialized = true;		//정리 순서가 보장되지 않으므로 이후 호출은 전부 무시

	Super::Deinitialize();
}

void UMPInputContextSubsystem::PushContext(UObject* Owner, UInputMappingContext* Context, int32 Priority, bool bExclusive)
{
	if (bIsDeinitialized)
	{
		return;
	}

	if (!IsValid(Owner) || !IsValid(Context))
	{
		UE_LOG(LogMPInput, Warning, TEXT("PushContext 실패 - Owner 또는 Context가 유효하지 않음"));
		return;
	}

	FMPInputContextEntry& Entry = ContextStack.AddDefaulted_GetRef();
	Entry.Owner = Owner;
	Entry.Context = Context;
	Entry.Priority = Priority;
	Entry.bExclusive = bExclusive;

	UE_LOG(LogMPInput, Verbose, TEXT("Push - Owner: %s, Context: %s, Priority: %d, Exclusive: %s"),
		*GetNameSafe(Owner), *GetNameSafe(Context), Priority, bExclusive ? TEXT("true") : TEXT("false"));

	RebuildContexts();
}

void UMPInputContextSubsystem::PopContext(UObject* Owner)
{
	if (bIsDeinitialized)
	{
		return;
	}

	const int32 RemovedCount = ContextStack.RemoveAll([Owner](const FMPInputContextEntry& Entry)
	{
		return Entry.Owner.Get() == Owner;
	});

	if (RemovedCount == 0)
	{
		return;
	}

	UE_LOG(LogMPInput, Verbose, TEXT("Pop - Owner: %s, Removed: %d"), *GetNameSafe(Owner), RemovedCount);

	RebuildContexts();
}

void UMPInputContextSubsystem::RefreshContexts()
{
	if (bIsDeinitialized)
	{
		return;
	}

	RebuildContexts();
}

UEnhancedInputLocalPlayerSubsystem* UMPInputContextSubsystem::FindInputSubsystem() const
{
	UWorld* World = GetWorld();
	if (!IsValid(World))
	{
		return nullptr;
	}

	ULocalPlayer* LocalPlayer = World->GetFirstLocalPlayerFromController();
	if (!LocalPlayer)
	{
		return nullptr;
	}

	return LocalPlayer->GetSubsystem<UEnhancedInputLocalPlayerSubsystem>();
}

void UMPInputContextSubsystem::RebuildContexts()
{
	if (bIsDeinitialized)
	{
		return;
	}

	//Owner나 Context가 무효해진 항목 정리
	ContextStack.RemoveAll([](const FMPInputContextEntry& Entry)
	{
		return !Entry.Owner.IsValid() || !IsValid(Entry.Context);
	});

	//1) 이전에 추가한 IMC 전부 제거 (추가했던 대상에서)
	RemoveAppliedContexts();

	UEnhancedInputLocalPlayerSubsystem* InputSubsystem = FindInputSubsystem();
	if (!InputSubsystem)
	{
		UE_LOG(LogMPInput, Verbose, TEXT("Rebuild 보류 - LocalPlayer 없음 (Stack: %d)"), ContextStack.Num());
		return;
	}

	//2) 최근 항목부터 활성 목록에 넣고, Exclusive를 만나면 거기까지만
	TArray<const FMPInputContextEntry*> ActiveEntries;
	for (int32 Index = ContextStack.Num() - 1; Index >= 0; --Index)
	{
		const FMPInputContextEntry& Entry = ContextStack[Index];

		const bool bAlreadyActive = ActiveEntries.ContainsByPredicate([&Entry](const FMPInputContextEntry* Active)
		{
			return Active->Context == Entry.Context;		//같은 IMC는 위쪽(최근) 항목만 사용
		});

		if (!bAlreadyActive)
		{
			ActiveEntries.Add(&Entry);
		}

		if (Entry.bExclusive)
		{
			break;
		}
	}

	//3) 활성 목록을 각자의 Priority로 추가
	FString ActiveNames;
	for (const FMPInputContextEntry* Entry : ActiveEntries)
	{
		InputSubsystem->AddMappingContext(Entry->Context, Entry->Priority);
		AppliedContexts.Add(Entry->Context);

		ActiveNames += FString::Printf(TEXT("%s%s(%d%s)"),
			ActiveNames.IsEmpty() ? TEXT("") : TEXT(", "),
			*GetNameSafe(Entry->Context), Entry->Priority, Entry->bExclusive ? TEXT(",Excl") : TEXT(""));
	}

	AppliedInputSubsystem = InputSubsystem;

	UE_LOG(LogMPInput, Verbose, TEXT("Rebuild - Active: [%s] (Stack: %d)"), *ActiveNames, ContextStack.Num());
}

void UMPInputContextSubsystem::RemoveAppliedContexts()
{
	if (UEnhancedInputLocalPlayerSubsystem* InputSubsystem = AppliedInputSubsystem.Get())
	{
		for (const TObjectPtr<UInputMappingContext>& Context : AppliedContexts)
		{
			if (IsValid(Context))
			{
				InputSubsystem->RemoveMappingContext(Context);
			}
		}
	}

	AppliedContexts.Reset();
	AppliedInputSubsystem.Reset();
}
