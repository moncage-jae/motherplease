#include "MPDialogueData.h"

#if WITH_EDITOR
#include "Misc/DataValidation.h"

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

			if (Line.DialogueText.IsEmpty())
			{
				Context.AddWarning(FText::Format(
					LOCTEXT("DialogueTextEmpty", "블록 '{0}' 줄 {1} (LineID: {2}): DialogueText가 비어 있습니다."),
					BlockIDText, LineIndex, LineIDText));
			}

			if (Line.AdvanceMode == EMPDialogueAdvanceMode::WaitForEvent)
			{
				AddError(FText::Format(
					LOCTEXT("WaitForEventUsed", "블록 '{0}' 줄 {1} (LineID: {2}): AdvanceMode가 WaitForEvent입니다. 해제 수단이 아직 없어 대사가 멈춥니다."),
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

#undef LOCTEXT_NAMESPACE

#endif
