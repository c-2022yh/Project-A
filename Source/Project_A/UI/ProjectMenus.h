#pragma once

#include "Blueprint/UserWidget.h"
#include "ProjectMenus.generated.h"

class UBorder;
class UProjectUITheme;
class UTextBlock;
class UVerticalBox;
class USlider;

UENUM(BlueprintType)
enum class EProjectGameResult : uint8
{
    RoundClear,
    RoundDefeat,
    Victory,
    Defeat
};

struct FProjectMenuActions
{
    FSimpleDelegate Restart;
    FSimpleDelegate ReturnToTitle;
    FSimpleDelegate Quit;
};

UCLASS(Blueprintable)
class UGameResultScreen : public UUserWidget
{
    GENERATED_BODY()

public:
    void Configure(UProjectUITheme& InTheme, const FProjectMenuActions& InActions);
    UFUNCTION(BlueprintCallable, Category="UI|Result")
    void Present(EProjectGameResult Result, int32 Round, int32 ClearedRounds, int32 TotalRounds);

protected:
    virtual TSharedRef<SWidget> RebuildWidget() override;

private:
    UPROPERTY(Transient) TObjectPtr<UProjectUITheme> Theme;
    UPROPERTY(Transient) TObjectPtr<UBorder> Backdrop;
    UPROPERTY(Transient) TObjectPtr<UTextBlock> Heading;
    UPROPERTY(Transient) TObjectPtr<UTextBlock> Summary;
    UPROPERTY(Transient) TObjectPtr<UVerticalBox> Buttons;

    FProjectMenuActions Actions;
};

UCLASS(Blueprintable)
class UPauseMenu : public UUserWidget
{
    GENERATED_BODY()

public:
    void Configure(UProjectUITheme& InTheme, const FProjectMenuActions& InActions, FSimpleDelegate InResume);
    void GoBack();
    void ResetMenu();
    void ShowAudioSettings();
    void RequestQuit();
    void ConfirmQuit();
    bool IsConfirmingQuit() const { return bConfirmingQuit; }
    bool IsShowingAudioSettings() const { return bShowingAudio; }

protected:
    virtual TSharedRef<SWidget> RebuildWidget() override;
    virtual FReply NativeOnPreviewKeyDown(const FGeometry& Geometry, const FKeyEvent& Event) override;

private:
    UPROPERTY(Transient) TObjectPtr<UProjectUITheme> Theme;
    UPROPERTY(Transient) TObjectPtr<UVerticalBox> Buttons;
    UPROPERTY(Transient) TObjectPtr<UVerticalBox> AudioPanel;
    UPROPERTY(Transient) TObjectPtr<UVerticalBox> QuitConfirmation;
    UPROPERTY(Transient) TArray<TObjectPtr<USlider>> VolumeSliders;
    UPROPERTY(Transient) TArray<TObjectPtr<UTextBlock>> VolumeLabels;
    bool bConfirmingQuit = false;
    bool bShowingAudio = false;
    bool bUpdatingAudio = false;
    void SetVolume(int32 Channel, float Value);
    UFUNCTION() void SetMasterVolume(float Value);
    UFUNCTION() void SetMusicVolume(float Value);
    UFUNCTION() void SetEffectsVolume(float Value);
    UFUNCTION() void SetUIVolume(float Value);
    UFUNCTION() void SaveAudioSettings();
    FProjectMenuActions Actions;
    FSimpleDelegate Resume;
};
