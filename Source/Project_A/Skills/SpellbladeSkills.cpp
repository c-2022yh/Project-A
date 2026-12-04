#include "SpellbladeSkills.h"
#include "../BattleUnitBase.h"
#include "../Presentation/SkillPresentationComponent.h"

namespace
{
    float Nonnegative(float Value)
    {
        return FMath::IsFinite(Value) ? FMath::Max(0.f, Value) : 0.f;
    }
}

FUnitSkillDefinition USpellbladeDualWieldSkill::BuildSettings() const
{
    FUnitSkillDefinition Config;
    Config.SkillId = TEXT("SpellbladeDualWield");
    Config.Trigger = EUnitTrigger::BasicAttackHit;
    return Config;
}

void USpellbladeDualWieldSkill::ConfigureMeleeCombo(float AttackDamage, float AbilityPower, float& FirstRawDamage,
    float& FollowupRawDamage, float& OutFollowupTimeRatio, bool& bFollowupUsesNotify) const
{
    FirstRawDamage = Nonnegative(AttackDamage * PhysicalAttackDamageRatio);
    FollowupRawDamage = Nonnegative(AbilityPower * MagicalAbilityPowerRatio);
    OutFollowupTimeRatio = FMath::IsFinite(FollowupTimeRatio) ? FMath::Clamp(FollowupTimeRatio, 0.f, 1.f) : 0.8f;
    // 평타 Notify 모드에서는 두 AttackHit으로 타격한다. 타이머와 중복 발동하지 않는다.
    bFollowupUsesNotify = bUseFollowupAnimNotify || (IsValid(OwnerUnit) && OwnerUnit->Definition.BasicAttack.bUseAnimNotify);
}

FUnitSkillDefinition USpellbladeCrossSlashSkill::BuildSettings() const
{
    FUnitSkillDefinition Config;
    Config.SkillId = TEXT("SpellbladeCrossSlash");
    Config.CastRange = 1;
    Config.CastSeconds = FMath::IsFinite(CastSeconds) ? FMath::Max(0.01f, CastSeconds) : 0.01f;
    Config.CastMontage = CastMontage;
    Config.bUseAnimNotify = bUseAnimNotify;

    FUnitSkillEffect& Physical = Config.Effects.AddDefaulted_GetRef();
    Physical.Kind = EUnitEffectKind::Damage;
    Physical.DamageType = EUnitDamageType::Physical;
    Physical.AttackDamageRatio = Nonnegative(PhysicalAttackDamageRatio);
    FUnitSkillEffect& Magical = Config.Effects.AddDefaulted_GetRef();
    Magical.Kind = EUnitEffectKind::Damage;
    Magical.DamageType = EUnitDamageType::Magical;
    Magical.AbilityPowerRatio = Nonnegative(MagicalAbilityPowerRatio);
    return Config;
}

void USpellbladeCrossSlashSkill::BeginCast(int32 ActionId)
{
    Super::BeginCast(ActionId);
    if (!IsValid(OwnerUnit) || !OwnerUnit->SkillPresentation
        || OwnerUnit->ActiveActionId != ActionId
        || !OwnerUnit->HasSkillPresentationState(Settings.SkillId, ESkillVisualState::CastingUntilImpact, this)) return;

    // 머티리얼의 기본 발광은 건드리지 않고 기존 재질을 복원하는 공통 발광 수명을 사용한다.
    FSkillStatePresentation MainState = Presentation.State;
    MainState.Glow.Anchor = ESkillVisualAnchor::MainHand;
    OwnerUnit->SkillPresentation->Track(Settings.SkillId, ESkillVisualState::CastingUntilImpact, this, MainState);
    FSkillStatePresentation OffState;
    OffState.Glow = Presentation.State.Glow;
    OffState.Glow.Anchor = ESkillVisualAnchor::OffHand;
    const FName OffId(*(Settings.SkillId.ToString() + TEXT(".OffHand")));
    OwnerUnit->SkillPresentation->Track(OffId, ESkillVisualState::CastingUntilImpact, this, OffState);
}
