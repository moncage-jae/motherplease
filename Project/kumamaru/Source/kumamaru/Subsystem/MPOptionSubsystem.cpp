#include "MPOptionSubsystem.h"
#include "MPGameProgressSubsystem.h"
#include "AudioDevice.h"
#include "Engine/GameInstance.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "Sound/SoundSubmix.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Images/SImage.h"

namespace
{
	constexpr float MaxDimAlpha = 0.7f;			//밝기 0일 때 막의 진하기
	constexpr int32 FilmZOrder = 10000;			//화면 스텝(1000)보다 위
}

void UMPOptionSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	Collection.InitializeDependency<UMPGameProgressSubsystem>();

#if WITH_EDITOR
	FInternationalization::Get().BackupCultureState(EditorCulture);
#endif

	//ini는 손으로 고칠 수 있으므로 범위를 다시 맞춤
	SetSoundVolume(SoundVolume);
	SetBrightness(Brightness);
	SetLanguage(Language);

	//PostLoadMap은 PIE 첫 맵에서 오지 않아서 이 이벤트를 씀
	FWorldDelegates::OnWorldInitializedActors.AddUObject(this, &UMPOptionSubsystem::HandleWorldInitialized);
}

void UMPOptionSubsystem::Deinitialize()
{
	FWorldDelegates::OnWorldInitializedActors.RemoveAll(this);

#if WITH_EDITOR
	if (GIsEditor)
	{
		ApplySoundVolume(GetWorld(), 100.0f);		//에디터와 오디오 장치를 같이 쓰는 설정일 수 있음
		FInternationalization::Get().RestoreCultureState(EditorCulture);
	}
#endif

	Super::Deinitialize();
}

void UMPOptionSubsystem::SetSoundVolume(float InVolume)
{
	SoundVolume = FMath::Clamp(InVolume, 0.0f, 100.0f);
	ApplySoundVolume(GetWorld(), SoundVolume);
}

void UMPOptionSubsystem::SetBrightness(float InBrightness)
{
	Brightness = FMath::Clamp(InBrightness, 0.0f, 100.0f);		//막이 매 프레임 GetFilmColor로 읽어 감
}

void UMPOptionSubsystem::SetLanguage(const FString& Culture)
{
	Language = Culture == TEXT("ko") ? TEXT("ko") : TEXT("en");
	GetGameInstance()->GetSubsystem<UMPGameProgressSubsystem>()->SetLanguage(Language);
}

void UMPOptionSubsystem::ResetToDefaults()
{
	SetSoundVolume(100.0f);
	SetBrightness(100.0f);
	SetLanguage(TEXT("en"));
}

void UMPOptionSubsystem::HandleWorldInitialized(const FActorsInitializedParams& Params)
{
	if (!Params.World || Params.World->GetGameInstance() != GetGameInstance())
	{
		return;		//에디터 월드나 PIE 다른 창의 월드
	}

	ApplySoundVolume(Params.World, SoundVolume);

	UGameViewportClient* Viewport = GetGameInstance()->GetGameViewportClient();
	if (!Viewport)
	{
		return;
	}

	if (BrightnessFilm)
	{
		Viewport->RemoveViewportWidgetContent(BrightnessFilm.ToSharedRef());
	}
	else
	{
		BrightnessFilm = SNew(SImage)
			.Image(FCoreStyle::Get().GetBrush("WhiteBrush"))
			.ColorAndOpacity_UObject(this, &UMPOptionSubsystem::GetFilmColor)
			.Visibility(EVisibility::HitTestInvisible);
	}
	Viewport->AddViewportWidgetContent(BrightnessFilm.ToSharedRef(), FilmZOrder);
}

void UMPOptionSubsystem::ApplySoundVolume(UWorld* World, float InVolume) const
{
	//모든 소리가 지나는 메인 서브믹스. 사운드 클래스와 달리 에셋이 필요 없고, 0이어도 재생은 계속됨
	if (FAudioDevice* AudioDevice = World ? World->GetAudioDeviceRaw() : nullptr)
	{
		AudioDevice->SetSubmixOutputVolume(&AudioDevice->GetMainSubmixObject(), InVolume / 100.0f);
	}
}

FSlateColor UMPOptionSubsystem::GetFilmColor() const
{
	return FLinearColor(0.0f, 0.0f, 0.0f, FMath::Lerp(MaxDimAlpha, 0.0f, Brightness / 100.0f));
}
