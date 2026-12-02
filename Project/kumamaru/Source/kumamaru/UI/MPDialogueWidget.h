#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "TimerManager.h"
#include "Subsystem/MPFlowTypes.h"
#include "MPDialogueWidget.generated.h"

class UBorder;
class UVerticalBox;
class UTextBlock;

UCLASS(BlueprintType, Blueprintable)
class KUMAMARU_API UMPDialogueWidget : public UUserWidget
{
    GENERATED_BODY()

protected:

    virtual void NativeOnInitialized() override;
    virtual void NativeConstruct() override;
    virtual void NativeDestruct() override;

public:

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UBorder> DialoguePanel;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UVerticalBox> VerticalBox;

    UPROPERTY(meta = (BindWidget))
    TObjectPtr<UTextBlock> SpeakerNameTextBlock;

    UPROPERTY(meta = (BindWidget))
    TObjectPtr<UTextBlock> DialogueTextBlock;

private:

    int32 DisplayedLineIndex = INDEX_NONE;
    FText FullDialogueText;
    FString FullDialogueString;
    int32 VisibleCharacterCount = 0;
    UPROPERTY(EditAnywhere, Category = "Dialogue", meta = (ClampMin = "0.001", Units = "s"))
    float CharacterInterval = 0.1f;
    bool bIsTypingFinished = false;

    FTimerHandle TypingTimerHandle;

    void RevealNextCharacter();
    void FinishTyping();

    UFUNCTION()
    void HandleLineStarted(FText SpeakerName, FText DialogueText, int32 LineIndex);
    UFUNCTION()
    void HandleBlockFinished(FName BlockID, EMPFinishResult Result);
    UFUNCTION()
    void HandleRevealAllRequested(int32 LineIndex);
   
};
