#pragma once

#include "CoreMinimal.h"
#include "Internationalization/Internationalization.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "MPOptionSubsystem.generated.h"

class SWidget;
struct FActorsInitializedParams;
struct FSlateColor;

//사운드, 밝기, 언어. GameUserSettings.ini에 저장하므로 세이브를 지워도 남음
UCLASS(Config = GameUserSettings)
class KUMAMARU_API UMPOptionSubsystem : public UGameInstanceSubsystem
{
    GENERATED_BODY()

public:
    virtual void Initialize(FSubsystemCollectionBase& Collection) override;
    virtual void Deinitialize() override;

    float GetSoundVolume() const { return SoundVolume; }    //0~100
    float GetBrightness() const { return Brightness; }      //0~100
    bool IsKorean() const { return Language == TEXT("ko"); }

    //바로 적용만 함. 파일 저장은 시작화면이 옵션을 닫을 때 SaveConfig()로 함
    void SetSoundVolume(float InVolume);
    void SetBrightness(float InBrightness);
    void SetLanguage(const FString& Culture);               //"ko", "en"
    void ResetToDefaults();

private:
    UPROPERTY(Config)
    float SoundVolume = 100.0f;

    UPROPERTY(Config)
    float Brightness = 100.0f;

    UPROPERTY(Config)
    FString Language = TEXT("en");

    TSharedPtr<SWidget> BrightnessFilm;     //화면 맨 위의 검은 막

#if WITH_EDITOR
    FInternationalization::FCultureStateSnapshot EditorCulture;     //PIE가 끝나면 에디터 언어를 되돌림
#endif

    void HandleWorldInitialized(const FActorsInitializedParams& Params);
    void ApplySoundVolume(UWorld* World, float InVolume) const;
    FSlateColor GetFilmColor() const;
};
