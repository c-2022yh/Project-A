#pragma once
#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "AudioDeviceHandle.h"
#include "BattleAudioSettings.h"
#include "BattleAudioSubsystem.generated.h"

class UAudioComponent;

UCLASS()
class PROJECT_A_API UBattleAudioSubsystem:public UGameInstanceSubsystem
{
    GENERATED_BODY()
public:
    virtual void Initialize(FSubsystemCollectionBase& Collection) override;
    virtual void Deinitialize() override;
    static UBattleAudioSubsystem* Find(const UObject* Context);
    UFUNCTION(BlueprintPure,Category="Audio") FBattleAudioVolumes GetVolumes() const {return Volumes;}
    UFUNCTION(BlueprintCallable,Category="Audio") void SetVolumes(FBattleAudioVolumes Values,bool bSave=true);
    UFUNCTION(BlueprintCallable,Category="Audio") bool SavePreferences();
    UFUNCTION(BlueprintCallable,Category="Audio") void ResetVolumes();
    void EnsureWorld(UWorld* World);
    void ConfigureMusic(UAudioComponent* Component);
    void PlayUI(USoundBase* Sound,float Volume=1.f);
    void PlayInterfaceFeedback(bool bClick);
    void PlayEvent(EBattleAudioEvent Event);
    static FBattleAudioVolumes Normalize(FBattleAudioVolumes Values);
private:
    UPROPERTY(Transient) TObjectPtr<UBattleAudioSettings> Settings;
    FBattleAudioVolumes Volumes;
    TWeakObjectPtr<UWorld> AppliedWorld;
    FAudioDeviceHandle RoutingDevice;
    bool bMixPushed=false;
    void ReleaseMix();
    void ApplyVolumes(UWorld* World);
};
