#include "BattleAudioSubsystem.h"
#include "Components/AudioComponent.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Engine/Engine.h"
#include "AudioDevice.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundClass.h"
#include "Sound/SoundMix.h"
#include "../UI/BattleHUDStyle.h"

namespace {const TCHAR* AudioSlot=TEXT("ProjectA_AudioPreferences");}

FBattleAudioVolumes UBattleAudioSubsystem::Normalize(FBattleAudioVolumes Values)
{
    const auto Clamp=[](float Value){return FMath::IsFinite(Value)?FMath::Clamp(Value,0.f,1.f):1.f;};
    Values.Master=Clamp(Values.Master);Values.Music=Clamp(Values.Music);Values.Effects=Clamp(Values.Effects);Values.UI=Clamp(Values.UI);return Values;
}
UBattleAudioSubsystem* UBattleAudioSubsystem::Find(const UObject* Context)
{
    UWorld* World=Context?Context->GetWorld():nullptr;
    return World&&World->GetGameInstance()?World->GetGameInstance()->GetSubsystem<UBattleAudioSubsystem>():nullptr;
}
void UBattleAudioSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);
    Settings=LoadObject<UBattleAudioSettings>(nullptr,TEXT("/Game/Audio/DA_BattleAudioSettings.DA_BattleAudioSettings"));
    Volumes=Settings?Settings->DefaultVolumes:FBattleAudioVolumes();
    if(UGameplayStatics::DoesSaveGameExist(AudioSlot,0))
        if(const auto* Saved=Cast<UBattleAudioSaveGame>(UGameplayStatics::LoadGameFromSlot(AudioSlot,0)))Volumes=Saved->Volumes;
    Volumes=Normalize(Volumes);
}
void UBattleAudioSubsystem::EnsureWorld(UWorld* World)
{
    if(!World||World->GetNetMode()==NM_DedicatedServer)return;
    if(AppliedWorld.Get()==World&&(bMixPushed||!GEngine||!GEngine->UseSound()))return;
    ReleaseMix();
    AppliedWorld=World;
    RoutingDevice=World->GetAudioDevice();
    if(RoutingDevice.IsValid()&&GEngine&&GEngine->UseSound()&&World->bAllowAudioPlayback&&Settings&&Settings->VolumeMix)
    {RoutingDevice->PushSoundMixModifier(Settings->VolumeMix);bMixPushed=true;}
    ApplyVolumes(World);
}
void UBattleAudioSubsystem::ReleaseMix()
{
    if(bMixPushed&&RoutingDevice.IsValid()&&Settings&&Settings->VolumeMix)RoutingDevice->PopSoundMixModifier(Settings->VolumeMix);
    bMixPushed=false;RoutingDevice.Reset();
}
void UBattleAudioSubsystem::Deinitialize()
{
    ReleaseMix();AppliedWorld.Reset();Settings=nullptr;Super::Deinitialize();
}
void UBattleAudioSubsystem::ApplyVolumes(UWorld* World)
{
    if(!World||!Settings||!Settings->VolumeMix)return;
    const auto Apply=[&](USoundClass* Class,float Volume)
    {if(Class)UGameplayStatics::SetSoundMixClassOverride(World,Settings->VolumeMix,Class,Volumes.Master*Volume,1.f,.05f,true);};
    Apply(Settings->EffectsClass,Volumes.Effects);Apply(Settings->MusicClass,Volumes.Music);Apply(Settings->UIClass,Volumes.UI);
}
void UBattleAudioSubsystem::SetVolumes(FBattleAudioVolumes Values,bool bSave)
{
    Volumes=Normalize(Values);
    UWorld* World=GetGameInstance()->GetWorld();EnsureWorld(World);ApplyVolumes(World);
    if(bSave)SavePreferences();
}
bool UBattleAudioSubsystem::SavePreferences()
{
    auto* Saved=Cast<UBattleAudioSaveGame>(UGameplayStatics::CreateSaveGameObject(UBattleAudioSaveGame::StaticClass()));
    if(!Saved)return false;Saved->Volumes=Volumes;return UGameplayStatics::SaveGameToSlot(Saved,AudioSlot,0);
}
void UBattleAudioSubsystem::ResetVolumes(){SetVolumes(Settings?Settings->DefaultVolumes:FBattleAudioVolumes());}
void UBattleAudioSubsystem::ConfigureMusic(UAudioComponent* Component)
{
    if(!Component)return;EnsureWorld(Component->GetWorld());
    if(Settings)Component->SoundClassOverride=Settings->MusicClass;
}
void UBattleAudioSubsystem::PlayUI(USoundBase* Sound,float Volume)
{
    UWorld* World=GetGameInstance()->GetWorld();if(!World||!Sound||Volume<=0.f)return;EnsureWorld(World);
    if(UAudioComponent* Component=UGameplayStatics::CreateSound2D(World,Sound,FMath::Clamp(Volume,0.f,1.f)))
    {if(Settings)Component->SoundClassOverride=Settings->UIClass;Component->Play();}
}
void UBattleAudioSubsystem::PlayEvent(EBattleAudioEvent Event)
{
    if(!Settings)return;
    USoundBase* Sound=nullptr;
    switch(Event)
    {
        case EBattleAudioEvent::Purchase:Sound=Settings->PurchaseSound;break;
        case EBattleAudioEvent::Sale:Sound=Settings->SaleSound;break;
        case EBattleAudioEvent::Equip:Sound=Settings->EquipSound;break;
        case EBattleAudioEvent::Reroll:Sound=Settings->RerollSound;break;
        case EBattleAudioEvent::Reward:Sound=Settings->RewardSound;break;
        case EBattleAudioEvent::Victory:Sound=Settings->VictorySound;break;
        case EBattleAudioEvent::Defeat:Sound=Settings->DefeatSound;break;
    }
    PlayUI(Sound,Settings->CueVolume);
}
void UBattleAudioSubsystem::PlayInterfaceFeedback(bool bClick)
{
    if (const auto* Style = LoadObject<UBattleHUDStyle>(nullptr, TEXT("/Game/BluePrints/Widget/DA_BattleHUDStyle.DA_BattleHUDStyle")))
        PlayUI(bClick ? Style->ClickSound : Style->HoverSound, Style->UISoundVolume);
}
