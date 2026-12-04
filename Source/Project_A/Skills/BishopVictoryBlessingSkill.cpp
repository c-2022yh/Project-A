#include "BishopVictoryBlessingSkill.h"
#include "../BattleUnitBase.h"
#include "../BoardManager.h"

namespace
{
    const FName VictoryBlessingId(TEXT("BishopVictoryBlessing"));
    float NonNegative(float Value)
    {
        return FMath::IsFinite(Value) ? FMath::Max(0.f, Value) : 0.f;
    }
}

FUnitSkillDefinition UBishopVictoryBlessingSkill::BuildSettings() const
{
    FUnitSkillDefinition Config;
    Config.SkillId = VictoryBlessingId;
    Config.Target = EUnitSkillTarget::Self;
    Config.CastSeconds = FMath::IsFinite(CastSeconds) ? FMath::Max(0.01f, CastSeconds) : 0.35f;
    Config.CastMontage = CastMontage;
    Config.bUseAnimNotify = bUseAnimNotify;
    return Config;
}

void UBishopVictoryBlessingSkill::Execute_Implementation(ABattleUnitBase* Target, int32 ActionId)
{
    ABattleUnitBase* Caster = OwnerUnit;
    if (!IsValid(Caster) || !Caster->bInCombat || !Caster->IsAlive() || Caster->ActiveActionId != ActionId) return;
    const float Duration = NonNegative(DurationSeconds);
    if (Duration <= 0.f) return;
    PresentRelease(ActionId);

    // 발동 시점의 목록을 복사한다. 사망자/대기석/다른 팀은 제외하고 자신은 포함한다.
    TArray<TWeakObjectPtr<ABattleUnitBase>> Allies;
    const auto AddAlly = [&](ABattleUnitBase* Unit)
    {
        if (IsValid(Unit) && Unit->GetWorld() == Caster->GetWorld() && Unit->TeamType == Caster->TeamType
            && Unit->bInCombat && Unit->IsAlive() && Unit->Placement == EUnitPlacement::Board) Allies.AddUnique(Unit);
    };
    AddAlly(Caster);
    if (IsValid(Caster->BoardManager))
        for (ABattleUnitBase* Unit : Caster->BoardManager->GetUnitsOnBoard()) AddAlly(Unit);
    else
        for (ABattleUnitBase* Unit : Caster->GetCombatRoster()) AddAlly(Unit);

    FUnitStatModifier Modifier;
    Modifier.AttackDamagePercent = NonNegative(AttackDamageBonus);
    Modifier.AbilityPowerPercent = NonNegative(AbilityPowerBonus);
    Modifier.AttackSpeedBonus = NonNegative(AttackSpeedBonus);
    Modifier.bRemoveOnDeath = true;
    // 마나 획득은 막지 않는다. 시전자 참조 없이 대상에 보관하므로 시전자 사망 뒤에도 유지된다.
    TArray<TWeakObjectPtr<ABattleUnitBase>> Applied;
    for (const auto& Ally : Allies)
    {
        if (!IsValid(Caster) || !Caster->bInCombat || Caster->ActiveActionId != ActionId) break;
        if (ABattleUnitBase* Unit = Ally.Get())
            if (Unit->AddModifier(VictoryBlessingId, Modifier, Duration)) Applied.Add(Unit);
    }
    // 연출 콜백이 전투 상태를 변경해도 전체 버프 적용 순서를 바꾸지 않는다.
    for (const auto& Ally : Applied)
        if (ABattleUnitBase* Unit = Ally.Get())
        {
            PresentState(Unit, VictoryBlessingId, ESkillVisualState::Modifier, ActionId);
            OnBlessingApplied(Unit, Duration);
        }
}
