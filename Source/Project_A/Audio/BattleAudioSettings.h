#pragma once
#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "GameFramework/SaveGame.h"
#include "BattleAudioSettings.generated.h"

class USoundBase;
class USoundClass;
class USoundMix;

UENUM(BlueprintType)
enum class EBattleAudioEvent:uint8 { Purchase, Sale, Equip, Reroll, Reward, Victory, Defeat };

USTRUCT(BlueprintType)
struct FBattleAudioVolumes
{
    GENERATED_BODY()
    UPROPERTY(EditAnywhere,BlueprintReadWrite,SaveGame,meta=(ClampMin="0",ClampMax="1")) float Master=1.f;
    UPROPERTY(EditAnywhere,BlueprintReadWrite,SaveGame,meta=(ClampMin="0",ClampMax="1")) float Music=1.f;
    UPROPERTY(EditAnywhere,BlueprintReadWrite,SaveGame,meta=(ClampMin="0",ClampMax="1")) float Effects=1.f;
    UPROPERTY(EditAnywhere,BlueprintReadWrite,SaveGame,meta=(ClampMin="0",ClampMax="1")) float UI=1.f;
};

UCLASS(BlueprintType)
class PROJECT_A_API UBattleAudioSettings:public UDataAsset
{
    GENERATED_BODY()
public:
    UPROPERTY(EditAnywhere,BlueprintReadOnly,Category="Sounds") TObjectPtr<USoundBase> PurchaseSound;
    UPROPERTY(EditAnywhere,BlueprintReadOnly,Category="Sounds") TObjectPtr<USoundBase> SaleSound;
    UPROPERTY(EditAnywhere,BlueprintReadOnly,Category="Sounds") TObjectPtr<USoundBase> EquipSound;
    UPROPERTY(EditAnywhere,BlueprintReadOnly,Category="Sounds") TObjectPtr<USoundBase> RerollSound;
    UPROPERTY(EditAnywhere,BlueprintReadOnly,Category="Sounds") TObjectPtr<USoundBase> RewardSound;
    UPROPERTY(EditAnywhere,BlueprintReadOnly,Category="Sounds") TObjectPtr<USoundBase> VictorySound;
    UPROPERTY(EditAnywhere,BlueprintReadOnly,Category="Sounds") TObjectPtr<USoundBase> DefeatSound;
    UPROPERTY(EditAnywhere,BlueprintReadOnly,Category="Sounds",meta=(ClampMin="0",ClampMax="1")) float CueVolume=.8f;
    UPROPERTY(EditAnywhere,BlueprintReadOnly,Category="Defaults") FBattleAudioVolumes DefaultVolumes;
    // 자동 생성/연결한다. 기존 전투 효과음은 엔진 Master 및 그 자식 클래스를 사용한다.
    UPROPERTY(EditAnywhere,BlueprintReadOnly,Category="Routing") TObjectPtr<USoundClass> EffectsClass;
    UPROPERTY(EditAnywhere,BlueprintReadOnly,Category="Routing") TObjectPtr<USoundClass> MusicClass;
    UPROPERTY(EditAnywhere,BlueprintReadOnly,Category="Routing") TObjectPtr<USoundClass> UIClass;
    UPROPERTY(EditAnywhere,BlueprintReadOnly,Category="Routing") TObjectPtr<USoundMix> VolumeMix;
};

UCLASS()
class PROJECT_A_API UBattleAudioSaveGame:public USaveGame
{
    GENERATED_BODY()
public:
    UPROPERTY(SaveGame) FBattleAudioVolumes Volumes;
};
