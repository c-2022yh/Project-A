#pragma once

#include "UnitSkill.h"
#include "RaiderAmbushSkill.generated.h"

// 현재 체력이 가장 낮고 착지할 수 있는 적에게 급습해 물리 피해를 준다.
UCLASS(Blueprintable, HideCategories=(Skill))
class PROJECT_A_API URaiderAmbushSkill : public UUnitActiveSkill
{
    GENERATED_BODY()

public:
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Ambush|Damage", meta=(ClampMin="0"))
    float AttackDamageRatio = 2.5f;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Ambush|Cast", meta=(ClampMin="0.01", Units="s"))
    float CastSeconds = 0.01f;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Ambush|Cast")
    TObjectPtr<UAnimMontage> CastMontage = nullptr;
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Ambush|Vanish", meta=(ClampMin="0", Units="s", ToolTip="출발 이펙트 이후 몸과 무기를 숨기는 시간. 이 시간이 끝나면 착지·도착 이펙트·찌르기를 처리한다. 0이면 즉시 이동한다."))
    float VanishSeconds = 0.25f;
    // 0이면 기존 즉시 타격을 유지한다. 필요할 때 도착 후 찌르기 모션의 적중 시점을 지정한다.
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Ambush|Arrival", meta=(ClampMin="0", Units="s"))
    float ArrivalAttackSeconds = 0.f;
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Ambush|Arrival")
    TObjectPtr<UAnimMontage> ArrivalAttackMontage = nullptr;

    virtual FUnitSkillDefinition BuildSettings() const override;
    virtual ABattleUnitBase* SelectTarget_Implementation() const override;
    virtual void Execute_Implementation(ABattleUnitBase* Target, int32 ActionId) override;
    virtual void TickRuntime(float DeltaSeconds) override;
    virtual void ClearExecution() override;
protected:
    virtual ABattleUnitBase* ResolveArrivalTarget(ABattleUnitBase* Target) const;
private:
    enum class EPendingAmbush : uint8 { None, Vanish, Hit };
    EPendingAmbush PendingPhase = EPendingAmbush::None;
    FVector DeparturePosition = FVector::ZeroVector;
    TWeakObjectPtr<ABattleUnitBase> PendingTarget;
    int32 PendingActionId = 0;
    int32 LastArrivalActionId = 0;
    float PendingSeconds = 0.f;
    void Arrive(ABattleUnitBase* Target, int32 ActionId, float ElapsedAdvance);
    void ApplyArrivalHit(ABattleUnitBase* Target, int32 ActionId);
};
