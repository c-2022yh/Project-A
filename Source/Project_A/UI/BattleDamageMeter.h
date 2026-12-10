#pragma once
#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "../UnitTypes.h"
#include "UObject/ObjectKey.h"
#include "BattleDamageMeter.generated.h"

class ABattleUnitBase;

USTRUCT(BlueprintType)
struct PROJECT_A_API FBattleDamageEntry
{
    GENERATED_BODY()
    UPROPERTY(BlueprintReadOnly) int32 EntryId = 0;
    UPROPERTY(BlueprintReadOnly) FName UnitId;
    UPROPERTY(BlueprintReadOnly) FText Label;
    UPROPERTY(BlueprintReadOnly) int32 Stars = 1;
    UPROPERTY(BlueprintReadOnly) EBattleTeam Team = EBattleTeam::Player;
    UPROPERTY(BlueprintReadOnly) TObjectPtr<UTexture2D> Portrait = nullptr;
    UPROPERTY(BlueprintReadOnly) TWeakObjectPtr<ABattleUnitBase> Unit;
    UPROPERTY(BlueprintReadOnly) float Physical = 0.f;
    UPROPERTY(BlueprintReadOnly) float Magical = 0.f;
    UPROPERTY(BlueprintReadOnly) float TrueDamage = 0.f;
    float Total() const { return Physical + Magical + TrueDamage; }
    // 현재 HUD는 물리·마법 두 종류만 표시한다. 내부 전투 기록의 전체 합계와 분리한다.
    float PhysicalAndMagicTotal() const { return Physical + Magical; }
};

// Actor 파괴 후에도 마지막 전투의 표시용 스냅샷을 유지한다. 경제 로스터를 소유하지 않는다.
UCLASS()
class PROJECT_A_API UBattleDamageMeter : public UWorldSubsystem
{
    GENERATED_BODY()
public:
    void BeginUnit(ABattleUnitBase* Unit);
    void EndUnit(ABattleUnitBase* Unit);
    void Record(ABattleUnitBase* Victim, const FUnitDamageRequest& Request, const FUnitDamageResult& Result);
    UFUNCTION(BlueprintPure, Category="Battle UI") TArray<FBattleDamageEntry> GetEntries(EBattleTeam Team = EBattleTeam::Player) const;
    UFUNCTION(BlueprintPure, Category="Battle UI") float GetTotal(EBattleTeam Team = EBattleTeam::Player) const;
    void Reset();
private:
    UPROPERTY(Transient) TArray<FBattleDamageEntry> Entries;
    TMap<FObjectKey, int32> Indices;
    TSet<FObjectKey> Participants;
    int32 EnsureEntry(ABattleUnitBase* Unit);
};
