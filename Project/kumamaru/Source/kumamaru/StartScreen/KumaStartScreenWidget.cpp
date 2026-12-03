// Fill out your copyright notice in the Description page of Project Settings.

#include "KumaStartScreenWidget.h"

#include "Subsystem/MPGameProgressSubsystem.h"
#include "Subsystem/MPOptionSubsystem.h"
#include "Engine/GameInstance.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/ComboBoxString.h"
#include "Components/Image.h"
#include "Components/Slider.h"
#include "Components/TextBlock.h"
#include "Components/Widget.h"
#include "Kismet/KismetSystemLibrary.h"
#include "MediaPlayer.h"
#include "MediaSource.h"

namespace
{
template <typename WidgetType>
WidgetType* FindNamedWidget(UWidgetTree* WidgetTree, const FString& WidgetName)
{
	return WidgetTree ? Cast<WidgetType>(WidgetTree->FindWidget(FName(*WidgetName))) : nullptr;
}

FString BuildChapterWidgetName(int32 ChapterIndex, const TCHAR* Suffix)
{
	return FString::Printf(TEXT("Chapter%d%s"), ChapterIndex + 1, Suffix);
}

const TCHAR* EnglishOption = TEXT("English");
const TCHAR* KoreanOption = TEXT("한국어");

//shortcut: 시작화면 글자만 담은 표. 게임 전체 번역을 시작하면 언리얼 번역 데이터로 옮김
struct FKumaLocalText
{
	const TCHAR* WidgetName;
	const TCHAR* English;
	const TCHAR* Korean;
};

const FKumaLocalText PopupTexts[] =
{
	{ TEXT("StartPopupTitleText"), TEXT("START GAME"), TEXT("게임 시작") },
	{ TEXT("StartCancelButtonText"), TEXT("RETURN"), TEXT("취소") },
	{ TEXT("StartConfirmButtonText"), TEXT("START"), TEXT("시작") },
	{ TEXT("ExitPopupTitleText"), TEXT("EXIT GAME"), TEXT("게임 종료") },
	{ TEXT("ExitPopupDescription1Text"), TEXT("Do you want to quit game?"), TEXT("게임을 종료할까요?") },
	{ TEXT("ExitPopupDescription2Text"), TEXT(""), TEXT("") },		//WBP에 남은 "Text Block" 임시 글자를 비움
	{ TEXT("ExitCancelButtonText"), TEXT("RETURN"), TEXT("취소") },
	{ TEXT("ExitConfirmButtonText"), TEXT("EXIT"), TEXT("종료") },
	{ TEXT("ChapterTitleText"), TEXT("Select Chapter"), TEXT("챕터 선택") },
	{ TEXT("ChapterDescriptionText"), TEXT("Cleared chapters can be replayed"), TEXT("클리어한 챕터는 다시 플레이할 수 있습니다") },
	{ TEXT("OptionTitleText"), TEXT("OPTION"), TEXT("옵션") },
	{ TEXT("SoundLabelText"), TEXT("Sound"), TEXT("사운드") },
	{ TEXT("LanguageLabelText"), TEXT("Language"), TEXT("언어") },
	{ TEXT("OptionResetLabelText"), TEXT("Reset Options"), TEXT("옵션 초기화") },
	{ TEXT("SaveResetLabelText"), TEXT("Reset Save File"), TEXT("세이브 파일 초기화") },
	{ TEXT("BrightnessLabelText"), TEXT("Brightness"), TEXT("화면 밝기") },
	{ TEXT("OptionResetButtonText"), TEXT("Reset"), TEXT("초기화") },
	{ TEXT("SaveResetRequestButtonText"), TEXT("Reset"), TEXT("초기화") },
	{ TEXT("OptionCloseButtonText"), TEXT("Close"), TEXT("닫기") },
	{ TEXT("SaveResetWarningTitleText"), TEXT("WARNING"), TEXT("경고") },
	{ TEXT("SaveResetWarningDescription1Text"), TEXT("All save files will be permanently deleted."), TEXT("모든 세이브 파일이 영구적으로 삭제됩니다.") },
	{ TEXT("SaveResetWarningDescription2Text"), TEXT("Deleted progress cannot be recovered."), TEXT("삭제된 진행 상황은 되돌릴 수 없습니다.") },
	{ TEXT("SaveResetWarningDescription3Text"), TEXT("Are you sure you want to reset?"), TEXT("정말 초기화하시겠습니까?") },
	{ TEXT("SaveResetCancelButtonText"), TEXT("Cancel"), TEXT("취소") },
	{ TEXT("SaveResetConfirmButtonText"), TEXT("Reset"), TEXT("초기화") },
};

const TCHAR* ChapterNames[][2] =
{
	{ TEXT("Red Butterfly"), TEXT("붉은 나비") },
	{ TEXT("Mother. Please"), TEXT("엄마.제발") },
	{ TEXT("Scorching Evil"), TEXT("솟구치는 악") },
	{ TEXT("Poppy and Lake"), TEXT("양귀비와 호수") },
	{ TEXT("Barbatan"), TEXT("바르바탄") },
};
}

FKumaStartChapterCardData::FKumaStartChapterCardData()
	: ChapterNumber(1)
	, ChapterNumberText(FText::GetEmpty())
{
}

UKumaStartScreenWidget::UKumaStartScreenWidget(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
	, bAutoplayBackgroundMedia(true)
	, LogoSpriteFrameInterval(0.12f)
	, LogoPulseSpeed(3.0f)
	, LogoPulseScaleAmount(0.025f)
	, ChapterNumberPrefixText(FText::FromString(TEXT("CHAPTER")))
	, ActivePopup(EKumaStartScreenPopup::None)
	, SelectedChapterIndex(INDEX_NONE)
	, CurrentLogoFrameIndex(0)
	, LogoFrameAccumulator(0.0f)
	, LogoPulseTime(0.0f)
{
	for (int32 Index = 0; Index < 5; ++Index)
	{
		FKumaStartChapterCardData CardData;
		CardData.ChapterNumber = Index + 1;
		ChapterCards.Add(CardData);
	}
}

void UKumaStartScreenWidget::NativeConstruct()
{
	Super::NativeConstruct();

	Progress = UGameInstance::GetSubsystem<UMPGameProgressSubsystem>(GetGameInstance());
	Options = UGameInstance::GetSubsystem<UMPOptionSubsystem>(GetGameInstance());
	if (!Progress || !Options)
	{
		UE_LOG(LogTemp, Error, TEXT("[KumaStartScreen] Progress/Option subsystem is missing. Buttons stay unbound."));
		return;
	}

	SelectedChapterIndex = INDEX_NONE;

	CacheChapterCardWidgets();
	BindWidgetEvents();
	ApplyConfiguredBrushes();
	RefreshOptionControls();
	RefreshTexts();
	ClosePopup();

	SetWidgetVisibility(MainMenuPanel, ESlateVisibility::Visible);
	SetText(PlayTimeText, FText::FromString(TEXT("00:00:00")));
	SetWidgetVisibility(BrightnessOverlay, ESlateVisibility::Collapsed);		//밝기 막은 UMPOptionSubsystem이 게임 전체에 깖
	StartBackgroundMedia();

	if (!MainStartButton || !StartPopupPanel)
	{
		UE_LOG(LogTemp, Warning, TEXT("[KumaStartScreen] Required UMG widgets are not bound. Check widget names in the Widget Blueprint."));
	}
}

void UKumaStartScreenWidget::NativeDestruct()
{
	if (ActivePopup == EKumaStartScreenPopup::Option)
	{
		Options->SaveConfig();		//옵션을 연 채로 게임을 끈 경우
	}

	StopBackgroundMedia();
	Super::NativeDestruct();
}

void UKumaStartScreenWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);

	LogoPulseTime += InDeltaTime;
	const float PulseScale = 1.0f + FMath::Sin(LogoPulseTime * LogoPulseSpeed) * LogoPulseScaleAmount;

	if (MainLogoImage)
	{
		MainLogoImage->SetRenderScale(FVector2D(PulseScale, PulseScale));
	}

	if (StartPopupLogoImage)
	{
		StartPopupLogoImage->SetRenderScale(FVector2D(PulseScale, PulseScale));
	}

	if (ExitPopupLogoImage)
	{
		ExitPopupLogoImage->SetRenderScale(FVector2D(PulseScale, PulseScale));
	}

	if (LogoSpriteFrames.IsEmpty())
	{
		return;
	}

	LogoFrameAccumulator += InDeltaTime;
	const float FrameInterval = FMath::Max(LogoSpriteFrameInterval, KINDA_SMALL_NUMBER);
	if (LogoFrameAccumulator < FrameInterval)
	{
		return;
	}

	LogoFrameAccumulator = 0.0f;
	CurrentLogoFrameIndex = (CurrentLogoFrameIndex + 1) % LogoSpriteFrames.Num();

	const FSlateBrush& CurrentBrush = LogoSpriteFrames[CurrentLogoFrameIndex];
	if (HasBrushResource(CurrentBrush))
	{
		ApplyLogoBrushToBoundImages(CurrentBrush);
	}
}

void UKumaStartScreenWidget::ShowStartPopup()
{
	const bool bHasSave = Progress->HasSaveGame();
	SetText(FindNamedWidget<UTextBlock>(WidgetTree, TEXT("StartPopupDescription1Text")), bHasSave
		? PickText(TEXT("Continue game from saved file"), TEXT("저장된 지점부터 이어합니다"))
		: PickText(TEXT("Start a new game"), TEXT("새 게임을 시작합니다")));
	SetText(FindNamedWidget<UTextBlock>(WidgetTree, TEXT("StartPopupDescription2Text")), bHasSave
		? GetChapterName(Progress->GetSavedChapterIndex())
		: FText::FromString(TEXT("CHAPTER 01")));

	ShowPopupPanel(EKumaStartScreenPopup::Start, StartPopupPanel);
}

void UKumaStartScreenWidget::ShowChapterPopup()
{
	ShowPopupPanel(EKumaStartScreenPopup::Chapter, ChapterPopupPanel);
}

void UKumaStartScreenWidget::ShowOptionPopup()
{
	ShowPopupPanel(EKumaStartScreenPopup::Option, OptionPopupPanel);
	RefreshOptionControls();
}

void UKumaStartScreenWidget::ShowExitPopup()
{
	ShowPopupPanel(EKumaStartScreenPopup::Exit, ExitPopupPanel);
}

void UKumaStartScreenWidget::ClosePopup()
{
	if (ActivePopup == EKumaStartScreenPopup::Option)
	{
		Options->SaveConfig();
	}

	ActivePopup = EKumaStartScreenPopup::None;

	SetWidgetVisibility(PopupDimPanel, ESlateVisibility::Collapsed);
	SetWidgetVisibility(StartPopupPanel, ESlateVisibility::Collapsed);
	SetWidgetVisibility(ChapterPopupPanel, ESlateVisibility::Collapsed);
	SetWidgetVisibility(OptionPopupPanel, ESlateVisibility::Collapsed);
	SetWidgetVisibility(SaveResetWarningPopupPanel, ESlateVisibility::Collapsed);
	SetWidgetVisibility(ExitPopupPanel, ESlateVisibility::Collapsed);
}

void UKumaStartScreenWidget::SelectChapterCard(int32 ChapterIndex)
{
	if (!BoundChapterCards.IsValidIndex(ChapterIndex))
	{
		return;
	}

	SelectedChapterIndex = ChapterIndex;
	OnKumaStartScreenChapterSelected(ChapterIndex);

	for (int32 Index = 0; Index < BoundChapterCards.Num(); ++Index)
	{
		SetWidgetVisibility(
			BoundChapterCards[Index].SelectImage,
			Index == SelectedChapterIndex ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	}
}

FString UKumaStartScreenWidget::GetCurrentLanguage() const
{
	return Options && Options->IsKorean() ? KoreanOption : EnglishOption;
}

void UKumaStartScreenWidget::BindWidgetEvents()
{
	if (MainStartButton)
	{
		MainStartButton->OnClicked.RemoveAll(this);
		MainStartButton->OnClicked.AddDynamic(this, &UKumaStartScreenWidget::HandleMainStartClicked);
	}

	if (MainChapterButton)
	{
		MainChapterButton->OnClicked.RemoveAll(this);
		MainChapterButton->OnClicked.AddDynamic(this, &UKumaStartScreenWidget::HandleMainChapterClicked);
	}

	if (MainOptionButton)
	{
		MainOptionButton->OnClicked.RemoveAll(this);
		MainOptionButton->OnClicked.AddDynamic(this, &UKumaStartScreenWidget::HandleMainOptionClicked);
	}

	if (MainExitButton)
	{
		MainExitButton->OnClicked.RemoveAll(this);
		MainExitButton->OnClicked.AddDynamic(this, &UKumaStartScreenWidget::HandleMainExitClicked);
	}

	if (StartConfirmButton)
	{
		StartConfirmButton->OnClicked.RemoveAll(this);
		StartConfirmButton->OnClicked.AddDynamic(this, &UKumaStartScreenWidget::HandleConfirmStartClicked);
	}

	if (StartCancelButton)
	{
		StartCancelButton->OnClicked.RemoveAll(this);
		StartCancelButton->OnClicked.AddDynamic(this, &UKumaStartScreenWidget::HandleCancelClicked);
	}

	if (ChapterCloseButton)
	{
		ChapterCloseButton->OnClicked.RemoveAll(this);
		ChapterCloseButton->OnClicked.AddDynamic(this, &UKumaStartScreenWidget::HandleCancelClicked);
	}

	if (OptionCloseButton)
	{
		OptionCloseButton->OnClicked.RemoveAll(this);
		OptionCloseButton->OnClicked.AddDynamic(this, &UKumaStartScreenWidget::HandleCancelClicked);
	}

	if (OptionResetButton)
	{
		OptionResetButton->OnClicked.RemoveAll(this);
		OptionResetButton->OnClicked.AddDynamic(this, &UKumaStartScreenWidget::HandleOptionResetClicked);
	}

	if (SaveResetRequestButton)
	{
		SaveResetRequestButton->OnClicked.RemoveAll(this);
		SaveResetRequestButton->OnClicked.AddDynamic(this, &UKumaStartScreenWidget::HandleSaveResetRequestedClicked);
	}

	if (SaveResetConfirmButton)
	{
		SaveResetConfirmButton->OnClicked.RemoveAll(this);
		SaveResetConfirmButton->OnClicked.AddDynamic(this, &UKumaStartScreenWidget::HandleSaveResetConfirmClicked);
	}

	if (SaveResetCancelButton)
	{
		SaveResetCancelButton->OnClicked.RemoveAll(this);
		SaveResetCancelButton->OnClicked.AddDynamic(this, &UKumaStartScreenWidget::HandleSaveResetCancelClicked);
	}

	if (ExitConfirmButton)
	{
		ExitConfirmButton->OnClicked.RemoveAll(this);
		ExitConfirmButton->OnClicked.AddDynamic(this, &UKumaStartScreenWidget::HandleConfirmExitClicked);
	}

	if (ExitCancelButton)
	{
		ExitCancelButton->OnClicked.RemoveAll(this);
		ExitCancelButton->OnClicked.AddDynamic(this, &UKumaStartScreenWidget::HandleCancelClicked);
	}

	if (SoundSlider)
	{
		SoundSlider->OnValueChanged.RemoveAll(this);
		SoundSlider->OnValueChanged.AddDynamic(this, &UKumaStartScreenWidget::HandleSoundSliderChanged);
	}

	if (BrightnessSlider)
	{
		BrightnessSlider->OnValueChanged.RemoveAll(this);
		BrightnessSlider->OnValueChanged.AddDynamic(this, &UKumaStartScreenWidget::HandleBrightnessSliderChanged);
	}

	if (LanguageComboBox)
	{
		LanguageComboBox->OnSelectionChanged.RemoveAll(this);
		LanguageComboBox->ClearOptions();
		LanguageComboBox->AddOption(EnglishOption);
		LanguageComboBox->AddOption(KoreanOption);
		LanguageComboBox->OnSelectionChanged.AddDynamic(this, &UKumaStartScreenWidget::HandleLanguageChanged);
	}

	if (BoundChapterCards.Num() > 0 && BoundChapterCards[0].Button)
	{
		BoundChapterCards[0].Button->OnHovered.RemoveAll(this);
		BoundChapterCards[0].Button->OnClicked.RemoveAll(this);
		BoundChapterCards[0].Button->OnHovered.AddDynamic(this, &UKumaStartScreenWidget::HandleChapterCard1Hovered);
		BoundChapterCards[0].Button->OnClicked.AddDynamic(this, &UKumaStartScreenWidget::HandleChapterCard1Clicked);
	}

	if (BoundChapterCards.Num() > 1 && BoundChapterCards[1].Button)
	{
		BoundChapterCards[1].Button->OnHovered.RemoveAll(this);
		BoundChapterCards[1].Button->OnClicked.RemoveAll(this);
		BoundChapterCards[1].Button->OnHovered.AddDynamic(this, &UKumaStartScreenWidget::HandleChapterCard2Hovered);
		BoundChapterCards[1].Button->OnClicked.AddDynamic(this, &UKumaStartScreenWidget::HandleChapterCard2Clicked);
	}

	if (BoundChapterCards.Num() > 2 && BoundChapterCards[2].Button)
	{
		BoundChapterCards[2].Button->OnHovered.RemoveAll(this);
		BoundChapterCards[2].Button->OnClicked.RemoveAll(this);
		BoundChapterCards[2].Button->OnHovered.AddDynamic(this, &UKumaStartScreenWidget::HandleChapterCard3Hovered);
		BoundChapterCards[2].Button->OnClicked.AddDynamic(this, &UKumaStartScreenWidget::HandleChapterCard3Clicked);
	}

	if (BoundChapterCards.Num() > 3 && BoundChapterCards[3].Button)
	{
		BoundChapterCards[3].Button->OnHovered.RemoveAll(this);
		BoundChapterCards[3].Button->OnClicked.RemoveAll(this);
		BoundChapterCards[3].Button->OnHovered.AddDynamic(this, &UKumaStartScreenWidget::HandleChapterCard4Hovered);
		BoundChapterCards[3].Button->OnClicked.AddDynamic(this, &UKumaStartScreenWidget::HandleChapterCard4Clicked);
	}

	if (BoundChapterCards.Num() > 4 && BoundChapterCards[4].Button)
	{
		BoundChapterCards[4].Button->OnHovered.RemoveAll(this);
		BoundChapterCards[4].Button->OnClicked.RemoveAll(this);
		BoundChapterCards[4].Button->OnHovered.AddDynamic(this, &UKumaStartScreenWidget::HandleChapterCard5Hovered);
		BoundChapterCards[4].Button->OnClicked.AddDynamic(this, &UKumaStartScreenWidget::HandleChapterCard5Clicked);
	}
}

void UKumaStartScreenWidget::CacheChapterCardWidgets()
{
	BoundChapterCards.Empty();

	const int32 CardCount = FMath::Min(ChapterCards.Num(), 5);
	for (int32 Index = 0; Index < CardCount; ++Index)
	{
		FKumaStartBoundChapterCardWidgets CardWidgets;
		CardWidgets.Button = FindNamedWidget<UButton>(WidgetTree, BuildChapterWidgetName(Index, TEXT("Button")));
		CardWidgets.CardBackgroundImage = FindNamedWidget<UImage>(WidgetTree, BuildChapterWidgetName(Index, TEXT("CardBackgroundImage")));
		CardWidgets.ChapterImage = FindNamedWidget<UImage>(WidgetTree, BuildChapterWidgetName(Index, TEXT("Image")));
		CardWidgets.NumberText = FindNamedWidget<UTextBlock>(WidgetTree, BuildChapterWidgetName(Index, TEXT("NumberText")));
		CardWidgets.NameText = FindNamedWidget<UTextBlock>(WidgetTree, BuildChapterWidgetName(Index, TEXT("NameText")));
		CardWidgets.ClearImage = FindNamedWidget<UImage>(WidgetTree, BuildChapterWidgetName(Index, TEXT("ClearImage")));
		CardWidgets.SelectImage = FindNamedWidget<UImage>(WidgetTree, BuildChapterWidgetName(Index, TEXT("SelectImage")));
		BoundChapterCards.Add(CardWidgets);
	}
}

void UKumaStartScreenWidget::RefreshOptionControls()
{
	if (SoundSlider)
	{
		SoundSlider->SetValue(Options->GetSoundVolume() / 100.0f);
	}

	if (BrightnessSlider)
	{
		BrightnessSlider->SetValue(Options->GetBrightness() / 100.0f);
	}

	if (LanguageComboBox)
	{
		LanguageComboBox->SetSelectedOption(GetCurrentLanguage());
	}

	RefreshSliderValueText();
}

void UKumaStartScreenWidget::RefreshChapterCards()
{
	for (int32 Index = 0; Index < BoundChapterCards.Num(); ++Index)
	{
		if (!ChapterCards.IsValidIndex(Index))
		{
			continue;
		}

		const FKumaStartChapterCardData& CardData = ChapterCards[Index];
		FKumaStartBoundChapterCardWidgets& CardWidgets = BoundChapterCards[Index];

		SetImageBrushIfConfigured(CardWidgets.CardBackgroundImage, CardData.CardBackgroundBrush);
		SetImageBrushIfConfigured(CardWidgets.ChapterImage, CardData.ChapterImageBrush);
		SetImageBrushIfConfigured(CardWidgets.ClearImage, ClearMarkBrush);
		SetImageBrushIfConfigured(CardWidgets.SelectImage, ChapterSelectBrush);

		SetText(CardWidgets.NumberText, BuildChapterNumberText(CardData));
		const bool bUnlocked = Progress->IsChapterUnlocked(Index);
		if (CardWidgets.Button)
		{
			CardWidgets.Button->SetIsEnabled(bUnlocked);
		}
		SetText(CardWidgets.NameText, bUnlocked ? GetChapterName(Index) : PickText(TEXT("Locked"), TEXT("잠김")));
		SetWidgetVisibility(CardWidgets.ClearImage, bUnlocked && Progress->IsChapterCleared(Index) ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
		SetWidgetVisibility(CardWidgets.SelectImage, Index == SelectedChapterIndex ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	}
}

void UKumaStartScreenWidget::ApplyConfiguredBrushes()
{
	SetImageBrushIfConfigured(BackgroundVideoImage, BackgroundVideoBrush);
	SetImageBrushIfConfigured(StartPopupBackgroundImage, StartPopupBackgroundBrush, PopupBackgroundBrush);
	SetImageBrushIfConfigured(ChapterPopupBackgroundImage, ChapterPopupBackgroundBrush, PopupBackgroundBrush);
	SetImageBrushIfConfigured(OptionPopupBackgroundImage, OptionPopupBackgroundBrush, PopupBackgroundBrush);
	SetImageBrushIfConfigured(SaveResetWarningPopupBackgroundImage, SaveResetWarningPopupBackgroundBrush, PopupBackgroundBrush);
	SetImageBrushIfConfigured(ExitPopupBackgroundImage, ExitPopupBackgroundBrush, PopupBackgroundBrush);
	SetImageBrushIfConfigured(SaveResetWarningLogoImage, WarningLogoBrush);

	if (const FSlateBrush* InitialLogoBrush = GetInitialLogoBrush())
	{
		ApplyLogoBrushToBoundImages(*InitialLogoBrush);
	}
}

void UKumaStartScreenWidget::ApplyLogoBrushToBoundImages(const FSlateBrush& Brush)
{
	SetImageBrushIfConfigured(MainLogoImage, Brush);
	SetImageBrushIfConfigured(StartPopupLogoImage, Brush);
	SetImageBrushIfConfigured(ExitPopupLogoImage, Brush);
}

void UKumaStartScreenWidget::ShowPopupPanel(EKumaStartScreenPopup PopupType, UWidget* PopupPanel)
{
	ClosePopup();
	ActivePopup = PopupType;
	SetWidgetVisibility(PopupDimPanel, ESlateVisibility::Visible);
	SetWidgetVisibility(PopupPanel, ESlateVisibility::Visible);
}

void UKumaStartScreenWidget::ShowSaveResetWarningPopup()
{
	ShowPopupPanel(EKumaStartScreenPopup::SaveResetWarning, SaveResetWarningPopupPanel);
}

void UKumaStartScreenWidget::OpenChapterLevelIfAllowed(int32 ChapterIndex)
{
	if (Progress->IsChapterUnlocked(ChapterIndex))
	{
		Progress->StartChapterAt(ChapterIndex);		//카드 번호 = MP GameFlowData의 챕터 순서
	}
}

void UKumaStartScreenWidget::RefreshTexts()
{
	for (const FKumaLocalText& Text : PopupTexts)
	{
		SetText(FindNamedWidget<UTextBlock>(WidgetTree, Text.WidgetName), PickText(Text.English, Text.Korean));
	}

	//제목의 Copperplate에는 한글이 없어서 한국어일 때만 챕터 제목의 SB_Aggro로 바꿈
	const UTextBlock* FontSource = FindNamedWidget<UTextBlock>(WidgetTree, Options->IsKorean() ? TEXT("ChapterTitleText") : TEXT("MainStartButtonText"));
	for (const TCHAR* TitleName : { TEXT("StartPopupTitleText"), TEXT("ExitPopupTitleText"), TEXT("SaveResetWarningTitleText") })
	{
		UTextBlock* Title = FindNamedWidget<UTextBlock>(WidgetTree, TitleName);
		if (Title && FontSource)
		{
			FSlateFontInfo Font = Title->GetFont();
			Font.FontObject = FontSource->GetFont().FontObject;
			Title->SetFont(Font);
		}
	}

	RefreshChapterCards();
}

FText UKumaStartScreenWidget::PickText(const TCHAR* English, const TCHAR* Korean) const
{
	return FText::FromString(Options->IsKorean() ? Korean : English);
}

FText UKumaStartScreenWidget::GetChapterName(int32 ChapterIndex) const
{
	return ChapterIndex >= 0 && ChapterIndex < UE_ARRAY_COUNT(ChapterNames)
		? PickText(ChapterNames[ChapterIndex][0], ChapterNames[ChapterIndex][1])
		: FText::GetEmpty();
}

void UKumaStartScreenWidget::StartBackgroundMedia()
{
	if (!BackgroundMediaPlayer)
	{
		return;
	}

	BackgroundMediaPlayer->OnEndReached.RemoveDynamic(this, &UKumaStartScreenWidget::HandleBackgroundMediaEnded);
	BackgroundMediaPlayer->OnEndReached.AddDynamic(this, &UKumaStartScreenWidget::HandleBackgroundMediaEnded);
	BackgroundMediaPlayer->SetLooping(true);

	if (bAutoplayBackgroundMedia && BackgroundMediaSource)
	{
		BackgroundMediaPlayer->OpenSource(BackgroundMediaSource);
		BackgroundMediaPlayer->Play();
	}
}

void UKumaStartScreenWidget::StopBackgroundMedia()
{
	if (!BackgroundMediaPlayer)
	{
		return;
	}

	BackgroundMediaPlayer->OnEndReached.RemoveDynamic(this, &UKumaStartScreenWidget::HandleBackgroundMediaEnded);
	BackgroundMediaPlayer->Pause();
}

void UKumaStartScreenWidget::RefreshSliderValueText()
{
	SetText(SoundValueText, FText::AsNumber(FMath::RoundToInt(Options->GetSoundVolume())));
	SetText(BrightnessValueText, FText::AsNumber(FMath::RoundToInt(Options->GetBrightness())));
}

void UKumaStartScreenWidget::SetWidgetVisibility(UWidget* Widget, ESlateVisibility InVisibility) const
{
	if (Widget)
	{
		Widget->SetVisibility(InVisibility);
	}
}

void UKumaStartScreenWidget::SetText(UTextBlock* TextBlock, const FText& Text) const
{
	if (TextBlock)
	{
		TextBlock->SetText(Text);
	}
}

void UKumaStartScreenWidget::SetImageBrushIfConfigured(UImage* Image, const FSlateBrush& Brush) const
{
	if (Image && HasBrushResource(Brush))
	{
		Image->SetBrush(Brush);
	}
}

void UKumaStartScreenWidget::SetImageBrushIfConfigured(UImage* Image, const FSlateBrush& Brush, const FSlateBrush& FallbackBrush) const
{
	SetImageBrushIfConfigured(Image, HasBrushResource(Brush) ? Brush : FallbackBrush);
}

FText UKumaStartScreenWidget::BuildChapterNumberText(const FKumaStartChapterCardData& CardData) const
{
	if (!CardData.ChapterNumberText.IsEmpty())
	{
		return CardData.ChapterNumberText;
	}

	const FString Prefix = ChapterNumberPrefixText.IsEmpty() ? TEXT("CHAPTER") : ChapterNumberPrefixText.ToString();
	return FText::FromString(FString::Printf(TEXT("%s %02d"), *Prefix, CardData.ChapterNumber));
}

bool UKumaStartScreenWidget::HasBrushResource(const FSlateBrush& Brush) const
{
	return Brush.GetResourceObject() != nullptr;
}

const FSlateBrush* UKumaStartScreenWidget::GetInitialLogoBrush() const
{
	if (HasBrushResource(LogoBrush))
	{
		return &LogoBrush;
	}

	for (const FSlateBrush& FrameBrush : LogoSpriteFrames)
	{
		if (HasBrushResource(FrameBrush))
		{
			return &FrameBrush;
		}
	}

	return nullptr;
}

void UKumaStartScreenWidget::HandleMainStartClicked()
{
	ShowStartPopup();
}

void UKumaStartScreenWidget::HandleMainChapterClicked()
{
	ShowChapterPopup();
}

void UKumaStartScreenWidget::HandleMainOptionClicked()
{
	ShowOptionPopup();
}

void UKumaStartScreenWidget::HandleMainExitClicked()
{
	ShowExitPopup();
}

void UKumaStartScreenWidget::HandleConfirmStartClicked()
{
	if (!Progress->HasSaveGame())
	{
		Progress->StartGame();
	}
	else if (!Progress->ContinueGame())
	{
		ClosePopup();		//못 읽는 세이브를 새 게임으로 덮어쓰지 않고 시작화면에 머묾
	}
}

void UKumaStartScreenWidget::HandleCancelClicked()
{
	ClosePopup();
}

void UKumaStartScreenWidget::HandleConfirmExitClicked()
{
	UKismetSystemLibrary::QuitGame(this, GetOwningPlayer(), EQuitPreference::Quit, false);
}

void UKumaStartScreenWidget::HandleOptionResetClicked()
{
	Options->ResetToDefaults();
	RefreshOptionControls();
	RefreshTexts();
	OnKumaStartScreenLanguageChanged(GetCurrentLanguage());
}

void UKumaStartScreenWidget::HandleSaveResetRequestedClicked()
{
	ShowSaveResetWarningPopup();
}

void UKumaStartScreenWidget::HandleSaveResetConfirmClicked()
{
	if (Progress->DeleteSaveGame())
	{
		SelectedChapterIndex = INDEX_NONE;
		RefreshChapterCards();
	}
	ShowOptionPopup();
}

void UKumaStartScreenWidget::HandleSaveResetCancelClicked()
{
	ShowOptionPopup();
}

void UKumaStartScreenWidget::HandleSoundSliderChanged(float Value)
{
	Options->SetSoundVolume(Value * 100.0f);
	RefreshSliderValueText();
}

void UKumaStartScreenWidget::HandleBrightnessSliderChanged(float Value)
{
	Options->SetBrightness(Value * 100.0f);
	RefreshSliderValueText();
}

void UKumaStartScreenWidget::HandleLanguageChanged(FString SelectedItem, ESelectInfo::Type SelectionType)
{
	if (SelectedItem.IsEmpty() || SelectionType == ESelectInfo::Direct)		//Direct = 코드가 바꾼 것
	{
		return;
	}

	Options->SetLanguage(SelectedItem == KoreanOption ? TEXT("ko") : TEXT("en"));
	RefreshTexts();
	OnKumaStartScreenLanguageChanged(SelectedItem);
}

void UKumaStartScreenWidget::HandleBackgroundMediaEnded()
{
	if (BackgroundMediaPlayer)
	{
		BackgroundMediaPlayer->Rewind();
		BackgroundMediaPlayer->Play();
	}
}

void UKumaStartScreenWidget::HandleChapterCard1Hovered()
{
	SelectChapterCard(0);
}

void UKumaStartScreenWidget::HandleChapterCard2Hovered()
{
	SelectChapterCard(1);
}

void UKumaStartScreenWidget::HandleChapterCard3Hovered()
{
	SelectChapterCard(2);
}

void UKumaStartScreenWidget::HandleChapterCard4Hovered()
{
	SelectChapterCard(3);
}

void UKumaStartScreenWidget::HandleChapterCard5Hovered()
{
	SelectChapterCard(4);
}

void UKumaStartScreenWidget::HandleChapterCard1Clicked()
{
	SelectChapterCard(0);
	OpenChapterLevelIfAllowed(0);
}

void UKumaStartScreenWidget::HandleChapterCard2Clicked()
{
	SelectChapterCard(1);
	OpenChapterLevelIfAllowed(1);
}

void UKumaStartScreenWidget::HandleChapterCard3Clicked()
{
	SelectChapterCard(2);
	OpenChapterLevelIfAllowed(2);
}

void UKumaStartScreenWidget::HandleChapterCard4Clicked()
{
	SelectChapterCard(3);
	OpenChapterLevelIfAllowed(3);
}

void UKumaStartScreenWidget::HandleChapterCard5Clicked()
{
	SelectChapterCard(4);
	OpenChapterLevelIfAllowed(4);
}
