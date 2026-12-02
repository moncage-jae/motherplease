#include "MPDialogueData.h"

#if WITH_EDITOR
#include "Misc/DataValidation.h"
#include "MPSpeakerData.h"
#include "Subsystem/MPGameSettings.h"
#include "Internationalization/StringTable.h"
#include "Internationalization/StringTableCore.h"
#include "Misc/MessageDialog.h"
#include "Sound/SoundBase.h"

#define LOCTEXT_NAMESPACE "MPDialogueData"

EDataValidationResult UMPDialogueData::IsDataValid(FDataValidationContext& Context) const
{
	EDataValidationResult Result = CombineDataValidationResults(Super::IsDataValid(Context), EDataValidationResult::Valid);

	auto AddError = [&Context, &Result](const FText& Message)
	{
		Context.AddError(Message);
		Result = EDataValidationResult::Invalid;
	};

	if (Blocks.IsEmpty())
	{
		Context.AddWarning(LOCTEXT("BlocksEmpty", "Blocks가 비어 있습니다."));
		return Result;
	}

	const UMPSpeakerData* SpeakerData = GetDefault<UMPGameSettings>()->SpeakerData.LoadSynchronous();

	//어떤 Step에서도 참조하지 않는 블록은 미니게임용일 수 있으므로 검사하지 않는다
	for (const TPair<FName, FMPDialogueBlock>& Pair : Blocks)
	{
		const FText BlockIDText = FText::FromName(Pair.Key);
		const TArray<FMPDialogueLine>& Lines = Pair.Value.Lines;

		if (Pair.Key.IsNone())
		{
			AddError(LOCTEXT("BlockIDNone", "BlockID가 None인 블록이 있습니다."));
		}

		if (Lines.IsEmpty())
		{
			AddError(FText::Format(LOCTEXT("LinesEmpty", "블록 '{0}': Lines가 비어 있습니다."), BlockIDText));
			continue;
		}

		TMap<FName, int32> FirstIndexByLineID;

		for (int32 LineIndex = 0; LineIndex < Lines.Num(); ++LineIndex)
		{
			const FMPDialogueLine& Line = Lines[LineIndex];
			const FText LineIDText = FText::FromName(Line.LineID);

			if (!Line.DialogueText.IsFromStringTable())
			{
				AddError(FText::Format(
					LOCTEXT("DialogueTextNotStringTable", "블록 '{0}' 줄 {1} (LineID: {2}): DialogueText가 String Table을 가리키지 않습니다."),
					BlockIDText, LineIndex, LineIDText));
			}

			if (!Line.SpeakerID.IsNone() && (!SpeakerData || !SpeakerData->FindDisplayName(Line.SpeakerID)))
			{
				AddError(FText::Format(
					LOCTEXT("SpeakerIDNotFound", "블록 '{0}' 줄 {1} (LineID: {2}): SpeakerID '{3}'가 SpeakerData에 없습니다. (MP Game 설정의 SpeakerData: {4})"),
					BlockIDText, LineIndex, LineIDText, FText::FromName(Line.SpeakerID),
					FText::FromString(GetNameSafe(SpeakerData))));
			}

			if (Line.AdvanceMode == EMPDialogueAdvanceMode::WaitForEvent && Line.EventSignal.IsNone())
			{
				AddError(FText::Format(
					LOCTEXT("EventSignalNone", "블록 '{0}' 줄 {1} (LineID: {2}): AdvanceMode가 WaitForEvent인데 EventSignal이 None입니다."),
					BlockIDText, LineIndex, LineIDText));
			}

			if (Line.LineID.IsNone())
			{
				continue;
			}

			if (const int32* FirstIndex = FirstIndexByLineID.Find(Line.LineID))
			{
				Context.AddWarning(FText::Format(
					LOCTEXT("LineIDDuplicate", "블록 '{0}' 줄 {1}: LineID '{2}'가 줄 {3}과 중복됩니다."),
					BlockIDText, LineIndex, LineIDText, *FirstIndex));
			}
			else
			{
				FirstIndexByLineID.Add(Line.LineID, LineIndex);
			}
		}
	}

	return Result;
}

void UMPDialogueData::RebuildFromSourceTable()
{
	if (!SourceTable)
	{
		FMessageDialog::Open(EAppMsgType::Ok, LOCTEXT("NoSourceTable", "SourceTable이 비어 있습니다."));
		return;
	}

	const FName TableId = SourceTable->GetStringTableId();
	const FStringTableConstRef Table = SourceTable->GetStringTable();
	const UEnum* ModeEnum = StaticEnum<EMPDialogueAdvanceMode>();

	TMap<FName, FMPDialogueBlock> NewBlocks;
	TArray<FString> Errors;
	int32 LineCount = 0;

	//shortcut: 줄 순서는 String Table에 들어간 순서(=CSV 행 순서)를 믿음, 순서가 섞이면 Order 열 추가
	Table->EnumerateSourceStrings([&](const FString& Key, const FString&)
	{
		auto Meta = [&](const TCHAR* Column) { return Table->GetMetaData(FTextKey(Key), Column); };

		const FName BlockID(*Meta(TEXT("BlockID")));
		if (BlockID.IsNone())
		{
			Errors.Add(FString::Printf(TEXT("%s: BlockID가 비어 있음"), *Key));
			return true;
		}

		const FString Mode = Meta(TEXT("AdvanceMode"));
		const int64 ModeValue = Mode.IsEmpty() ? (int64)EMPDialogueAdvanceMode::WaitForInput : ModeEnum->GetValueByNameString(Mode);
		if (ModeValue == INDEX_NONE)
		{
			Errors.Add(FString::Printf(TEXT("%s: AdvanceMode '%s'를 모름"), *Key, *Mode));
			return true;
		}

		FMPDialogueLine Line;
		Line.LineID = FName(*Key);
		Line.SpeakerID = FName(*Meta(TEXT("SpeakerID")));
		Line.DialogueText = FText::FromStringTable(TableId, Key);
		Line.AdvanceMode = (EMPDialogueAdvanceMode)ModeValue;
		Line.DelaySeconds = FMath::Max(0.1f, FCString::Atof(*Meta(TEXT("DelaySeconds"))));
		Line.EventSignal = FName(*Meta(TEXT("EventSignal")));
		Line.VoiceAudio = TSoftObjectPtr<USoundBase>(FSoftObjectPath(Meta(TEXT("VoiceAudio"))));

		NewBlocks.FindOrAdd(BlockID).Lines.Add(MoveTemp(Line));
		++LineCount;
		return true;
	});

	if (!Errors.IsEmpty())		//하나라도 틀리면 기존 데이터를 건드리지 않음
	{
		FMessageDialog::Open(EAppMsgType::Ok, FText::FromString(TEXT("가져오기 취소:\n") + FString::Join(Errors, TEXT("\n"))));
		return;
	}

	Modify();
	Blocks = MoveTemp(NewBlocks);
	FMessageDialog::Open(EAppMsgType::Ok, FText::Format(
		LOCTEXT("RebuildDone", "블록 {0}개, 줄 {1}개를 만들었습니다. 저장 후 Validate로 확인하세요."), Blocks.Num(), LineCount));
}

#undef LOCTEXT_NAMESPACE

#endif
