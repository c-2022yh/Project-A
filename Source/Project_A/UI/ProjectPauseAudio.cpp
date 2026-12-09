#include "ProjectMenus.h"
#include "../Audio/BattleAudioSubsystem.h"
#include "Components/Slider.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"

void UPauseMenu::ResetMenu()
{
    if (bShowingAudio) SaveAudioSettings();
    bConfirmingQuit = bShowingAudio = false;
    if (Buttons) Buttons->SetVisibility(ESlateVisibility::Visible);
    if (AudioPanel) AudioPanel->SetVisibility(ESlateVisibility::Collapsed);
    if (QuitConfirmation) QuitConfirmation->SetVisibility(ESlateVisibility::Collapsed);
    if (auto* Player = GetOwningPlayer(); Player && IsInViewport()) SetUserFocus(Player);
}

void UPauseMenu::GoBack()
{
    if (bConfirmingQuit || bShowingAudio) ResetMenu();
    else Resume.ExecuteIfBound();
}

void UPauseMenu::RequestQuit()
{
    TakeWidget();
    ResetMenu();
    bConfirmingQuit = true;
    Buttons->SetVisibility(ESlateVisibility::Collapsed);
    QuitConfirmation->SetVisibility(ESlateVisibility::Visible);
}

void UPauseMenu::ShowAudioSettings()
{
    TakeWidget();
    ResetMenu();
    bShowingAudio = true;
    Buttons->SetVisibility(ESlateVisibility::Collapsed);
    AudioPanel->SetVisibility(ESlateVisibility::Visible);
    const auto* Audio = UBattleAudioSubsystem::Find(this);
    const FBattleAudioVolumes Volumes = Audio ? Audio->GetVolumes() : FBattleAudioVolumes();
    const float Values[] = {Volumes.Master, Volumes.Music, Volumes.Effects, Volumes.UI};
    TGuardValue<bool> Guard(bUpdatingAudio, true);
    for (int32 Index = 0; Index < VolumeSliders.Num(); ++Index)
    {
        VolumeSliders[Index]->SetValue(Values[Index]);
        VolumeLabels[Index]->SetText(FText::FromString(FString::Printf(TEXT("%d%%"), FMath::RoundToInt(Values[Index] * 100.f))));
    }
}

void UPauseMenu::ConfirmQuit()
{
    if (bConfirmingQuit) Actions.Quit.ExecuteIfBound();
}

void UPauseMenu::SetVolume(int32 Channel, float Value)
{
    if (bUpdatingAudio || !VolumeLabels.IsValidIndex(Channel)) return;
    Value = FMath::Clamp(Value, 0.f, 1.f);
    VolumeLabels[Channel]->SetText(FText::FromString(FString::Printf(TEXT("%d%%"), FMath::RoundToInt(Value * 100.f))));
    if (auto* Audio = UBattleAudioSubsystem::Find(this))
    {
        FBattleAudioVolumes Volumes = Audio->GetVolumes();
        switch (Channel)
        {
            case 0: Volumes.Master = Value; break;
            case 1: Volumes.Music = Value; break;
            case 2: Volumes.Effects = Value; break;
            case 3: Volumes.UI = Value; break;
            default: return;
        }
        Audio->SetVolumes(Volumes, false);
    }
}

void UPauseMenu::SetMasterVolume(float Value) { SetVolume(0, Value); }
void UPauseMenu::SetMusicVolume(float Value) { SetVolume(1, Value); }
void UPauseMenu::SetEffectsVolume(float Value) { SetVolume(2, Value); }
void UPauseMenu::SetUIVolume(float Value) { SetVolume(3, Value); }
void UPauseMenu::SaveAudioSettings()
{
    if (auto* Audio = UBattleAudioSubsystem::Find(this)) Audio->SavePreferences();
}
