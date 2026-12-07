#pragma once
#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Engine/DataTable.h"
#include "HeroEvolutionComponent.generated.h"

class ABattleUnitBase;
class UHeroGrowthPassiveSkill;
class UNiagaraSystem;
class USoundBase;
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FHeroEvolutionFinished, ABattleUnitBase*, Unit, bool, bSuccess);

// 액터가 유지되는 동안 진화 단계 사이의 성장 기록과 연출 진행을 보존한다.
UCLASS(ClassGroup=(Unit), meta=(BlueprintSpawnableComponent))
class PROJECT_A_API UHeroEvolutionComponent : public UActorComponent
{
    GENERATED_BODY()
public:
    UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category="Hero Evolution") int32 TotalParticipations = 0;
    UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category="Hero Evolution") bool bEvolving = false;
    UPROPERTY(BlueprintAssignable, Category="Hero Evolution") FHeroEvolutionFinished OnEvolutionFinished;
    UHeroGrowthPassiveSkill* GetReadyGrowth() const;
    TArray<FDataTableRowHandle> GetEvolutionOptions() const;
    bool BeginEvolution(int32 OptionIndex);
    void RecordParticipation(int32 SkillTotal);
    bool IsEvolutionPending() const { return bEvolving || GetReadyGrowth() != nullptr; }
protected:
    virtual void EndPlay(const EEndPlayReason::Type Reason) override;
private:
    UPROPERTY() FDataTableRowHandle PendingRow;
    UPROPERTY() TObjectPtr<UNiagaraSystem> PendingEffect;
    UPROPERTY() TObjectPtr<USoundBase> PendingSound;
    float EffectScale = 1.f;
    float MinimumExitSeconds = 0.f;
    FTimerHandle EvolutionTimer;
    void ChangeForm();
    void FinishEvolution(bool bSuccess);
};
