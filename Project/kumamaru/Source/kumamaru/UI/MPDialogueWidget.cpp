#include "MPDialogueWidget.h"
#include "../Subsystem/MPDialogueSubsystem.h"
#include "Components/TextBlock.h"
#include "Engine/World.h"

void UMPDialogueWidget::NativeOnInitialized()
{
    Super::NativeOnInitialized();


}

void UMPDialogueWidget::NativeConstruct()
{
    Super::NativeConstruct();

    UWorld* World = GetWorld();
    if (!IsValid(World))
    {
        return;
    }
    
    UMPDialogueSubsystem* Subsystem = World->GetSubsystem<UMPDialogueSubsystem>();
    if (!Subsystem)
    {
        return;
    }

    SetVisibility(ESlateVisibility::Collapsed);
    Subsystem->OnLineStarted.AddUniqueDynamic(this, &UMPDialogueWidget::HandleLineStarted);
    Subsystem->OnBlockFinished.AddUniqueDynamic(this, &UMPDialogueWidget::HandleBlockFinished);
    Subsystem->OnRevealAllRequested.AddUniqueDynamic(this, &UMPDialogueWidget::HandleRevealAllRequested);
}

void UMPDialogueWidget::NativeDestruct()
{
    UWorld* World = GetWorld();
    if (IsValid(World))
    {
        World->GetTimerManager().ClearTimer(TypingTimerHandle);
        if (UMPDialogueSubsystem* Subsystem = World->GetSubsystem<UMPDialogueSubsystem>())
        {
            Subsystem->OnLineStarted.RemoveDynamic(this, &UMPDialogueWidget::HandleLineStarted);
            Subsystem->OnBlockFinished.RemoveDynamic(this, &UMPDialogueWidget::HandleBlockFinished);
            Subsystem->OnRevealAllRequested.RemoveDynamic(this, &UMPDialogueWidget::HandleRevealAllRequested);
        }
    }

    Super::NativeDestruct();
}

void UMPDialogueWidget::RevealNextCharacter()
{
    VisibleCharacterCount = FMath::Min(
        VisibleCharacterCount + 1, 
        FullDialogueString.Len()
    );

    DialogueTextBlock->SetText(FText::FromString(FullDialogueString.Left(VisibleCharacterCount)));

    if (VisibleCharacterCount == FullDialogueString.Len())
    {
        FinishTyping();
    }
}

void UMPDialogueWidget::FinishTyping()
{
    if (bIsTypingFinished)
    {
        return;
    }

    bIsTypingFinished = true;
    
    UWorld* World = GetWorld();
    if (IsValid(World))
    {
        World->GetTimerManager().ClearTimer(TypingTimerHandle);
    }

    DialogueTextBlock->SetText(FullDialogueText);

    if (IsValid(World))
    {
        if (UMPDialogueSubsystem* DialogueSubsystem = World->GetSubsystem<UMPDialogueSubsystem>())
        {
            DialogueSubsystem->NotifyLineDisplayed(DisplayedLineIndex);
        }
    }

}

void UMPDialogueWidget::HandleLineStarted(FText SpeakerName, FText DialogueText, int32 LineIndex)
{
    UWorld* World = GetWorld();
    if (!IsValid(World))
    {
        return;
    }

    if (!SpeakerNameTextBlock || !DialogueTextBlock)
    {
        return;
    }

    //초기화
    World->GetTimerManager().ClearTimer(TypingTimerHandle);


    FullDialogueText = DialogueText;
    FullDialogueString = DialogueText.ToString();
    VisibleCharacterCount = 0;

    DisplayedLineIndex = LineIndex;
    bIsTypingFinished = false;

    SpeakerNameTextBlock->SetText(SpeakerName);
    DialogueTextBlock->SetText(FText::GetEmpty());

    if (FullDialogueString.IsEmpty())
    {
        FinishTyping();
        return;
    }

    SetVisibility(ESlateVisibility::Visible);

    World->GetTimerManager().SetTimer(
        TypingTimerHandle,
        this,
        &UMPDialogueWidget::RevealNextCharacter,
        CharacterInterval,
        true
    );

}

void UMPDialogueWidget::HandleRevealAllRequested(int32 LineIndex)
{
    if (LineIndex != DisplayedLineIndex || bIsTypingFinished)
    {
        return;
    }

    FinishTyping();     //기존대로 NotifyLineDisplayed 호출
}

void UMPDialogueWidget::HandleBlockFinished(FName BlockID, EMPFinishResult Result)
{
    UWorld* World = GetWorld();
    if (!IsValid(World))
    {
        return;
    }

    if (UMPDialogueSubsystem* Subsystem = World->GetSubsystem<UMPDialogueSubsystem>())
    {
        if (Subsystem->IsDialoguePlaying())
        {
            return;
        }
    }

    World->GetTimerManager().ClearTimer(TypingTimerHandle);
    SetVisibility(ESlateVisibility::Collapsed);
}