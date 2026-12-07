#include "HeroStrikeSkill.h"
#include "../BattleUnitBase.h"
#include "../BoardTile.h"
#include "HeroGrowthPassiveSkill.h"
#include "../Presentation/SkillPresentationComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"

UHeroStrikeSkill::UHeroStrikeSkill()
{
    Settings.SkillId = TEXT("HeroStrike");
    Settings.Target = EUnitSkillTarget::CurrentEnemy;
    Settings.CastSeconds = 0.2f;
}

FUnitSkillDefinition UHeroStrikeSkill::BuildSettings() const
{
    FUnitSkillDefinition Config;
    Config.SkillId = TEXT("HeroStrike");
    Config.Trigger = EUnitTrigger::ManaFull;
    Config.Target = EUnitSkillTarget::CurrentEnemy;
    Config.CastRange = 1;
    Config.bInterruptibleByStun = true;
    Config.CastSeconds = FMath::IsFinite(CastSeconds) ? FMath::Max(0.01f, CastSeconds) : 0.2f;
    Config.CastMontage = CastMontage;
    Config.bUseAnimNotify = bUseAnimNotify;
    return Config;
}

bool UHeroStrikeSkill::CanUse_Implementation(ABattleUnitBase* Target) const
{
    if (!Super::CanUse_Implementation(Target) || !OwnerUnit->IsEnemyAttackTarget(Target)
        || ABattleUnitBase::HexDistance(OwnerUnit->CurrentTile, Target->CurrentTile) > 1) return false;
    const float Ratio = IsOwnerEvolved() ? EvolvedAttackDamageRatio : AttackDamageRatio;
    return (FMath::IsFinite(Ratio) && Ratio > 0.f)
        || (FMath::IsFinite(GetAbilityPowerRatio()) && GetAbilityPowerRatio() > 0.f);
}

bool UHeroStrikeSkill::IsOwnerEvolved() const
{
    if (!IsValid(OwnerUnit)) return false;
    for (const UUnitSkillBase* Skill : OwnerUnit->GetEquippedSkills())
        if (const auto* Growth = Cast<UHeroGrowthPassiveSkill>(Skill)) return Growth->bEvolved;
    return false;
}

void UHeroStrikeSkill::BeginCast(int32 ActionId)
{
    Super::BeginCast(ActionId);
    StrikeActionId = ActionId;
    bStrikeExecuted = bImpactProcessed = false;
    bStrikeEvolved = IsOwnerEvolved();
    StrikeDamageRatio = bStrikeEvolved ? EvolvedAttackDamageRatio : AttackDamageRatio;
    StrikeAbilityPowerRatio = FMath::IsFinite(GetAbilityPowerRatio()) ? FMath::Max(0.f, GetAbilityPowerRatio()) : 0.f;
    StrikeHealRatio = FMath::IsFinite(HealthDamageHealRatio) ? FMath::Clamp(HealthDamageHealRatio, 0.f, 1.f) : 0.f;
    StrikeKillCredit = FMath::Max(1, SkillKillParticipationCredit);
    StrikeSplashRatio = FMath::IsFinite(GetSplashDamageRatio()) ? FMath::Clamp(GetSplashDamageRatio(), 0.f, 1.f) : 0.f;
    StrikeSplashRadius = FMath::Max(0, GetSplashRadius());
    PresentState(OwnerUnit, Settings.SkillId, ESkillVisualState::CastingUntilImpact, ActionId);
}

void UHeroStrikeSkill::ClearExecution()
{
    StrikeActionId = 0;
    StrikeKillCredit = 1;
    bStrikeExecuted = bImpactProcessed = false;
    Super::ClearExecution();
    if (IsValid(OwnerUnit) && OwnerUnit->SkillPresentation) OwnerUnit->SkillPresentation->RefreshStates();
}

void UHeroStrikeSkill::Execute_Implementation(ABattleUnitBase* Target, int32 ActionId)
{
    if (!IsValid(OwnerUnit) || !OwnerUnit->IsAlive() || !OwnerUnit->bInCombat
        || OwnerUnit->ActionState != EUnitActionState::Casting || OwnerUnit->ActiveActionId != ActionId
        || ActionId != StrikeActionId || bStrikeExecuted) return;
    bStrikeExecuted = true;
    // 내려찍기 자체가 스킬 피해다. 다음 평타에는 강화나 흡혈을 남기지 않는다.
    Super::Execute_Implementation(Target, ActionId);
}

void UHeroStrikeSkill::ApplyImpact_Implementation(const FUnitSkillDefinition& Config, ABattleUnitBase* Target,
    const TArray<float>& Values, const FUnitDamageRequest& Context)
{
    if (!IsValid(OwnerUnit) || !OwnerUnit->IsAlive() || !OwnerUnit->bInCombat || !bStrikeExecuted
        || bImpactProcessed || StrikeActionId != Context.ActionId || Context.Source != EUnitDamageSource::Skill) return;
    bImpactProcessed = true;
    // 대상이 죽거나 인접 칸 밖으로 이동하면 다른 적에게 자동 이전하지 않는다.
    if (!OwnerUnit->IsEnemyTarget(Target) || ABattleUnitBase::HexDistance(OwnerUnit->CurrentTile, Target->CurrentTile) > 1) return;
    const float HealRatio = StrikeHealRatio;
    const bool bEvolved = bStrikeEvolved;
    // 주 대상 사망으로 타일이 해제되기 전에 범위 내 적과 충격 지점을 확정한다.
    const FVector ImpactPosition = Target->GetActorLocation();
    const float SplashRatio = StrikeSplashRatio;
    TArray<TWeakObjectPtr<ABattleUnitBase>> SplashTargets;
    if (SplashRatio > 0.f && StrikeSplashRadius > 0)
        for (ABattleUnitBase* Candidate : OwnerUnit->GetCombatRoster())
            if (Candidate != Target && OwnerUnit->IsEnemyTarget(Candidate)
                && ABattleUnitBase::HexDistance(Target->CurrentTile, Candidate->CurrentTile) <= StrikeSplashRadius)
                SplashTargets.AddUnique(Candidate);
    FUnitDamageRequest Damage = Context;
    Damage.Victim = Target;
    Damage.Type = EUnitDamageType::Physical;
    Damage.RawDamage = OwnerUnit->FinalStats.AttackDamage * StrikeDamageRatio;
    const float MagicDamage = OwnerUnit->FinalStats.AbilityPower * StrikeAbilityPowerRatio;
    Damage.DamageId = FGuid::NewGuid();
    // 직접 스킬로 바뀌어도 기존 치명타 확률/배율은 한 번만 적용한다.
    Damage.bCritical = FMath::FRand() < OwnerUnit->FinalStats.CriticalChance;
    if (Damage.bCritical) Damage.OffenseMultiplier *= OwnerUnit->FinalStats.CriticalMultiplier;
    // 두 피해는 각각 방어력/마법 저항력을 적용한다. 치명타는 한 번 판정하고 연출·회복은 합산한다.
    const auto ApplyHybridHit = [this, &Damage, MagicDamage, &Context](ABattleUnitBase* Victim, float Scale)
    {
        FUnitDamageResult Total;
        for (const EUnitDamageType Type : {EUnitDamageType::Physical, EUnitDamageType::Magical})
        {
            if (!IsValid(OwnerUnit) || !OwnerUnit->IsAlive() || !OwnerUnit->bInCombat
                || !OwnerUnit->IsEnemyTarget(Victim) || StrikeActionId != Context.ActionId) break;
            FUnitDamageRequest Hit = Damage;
            Hit.Victim = Victim; Hit.Type = Type;
            Hit.RawDamage = (Type == EUnitDamageType::Physical ? Damage.RawDamage : MagicDamage) * Scale;
            if (Hit.RawDamage <= 0.f) continue;
            Hit.DamageId = FGuid::NewGuid();
            const auto Part = Victim->ReceiveDamage(Hit);
            Total.bApplied |= Part.bApplied; Total.bCritical |= Part.bCritical; Total.bKilled |= Part.bKilled;
            Total.MitigatedDamage += Part.MitigatedDamage;
            Total.ShieldDamage += Part.ShieldDamage; Total.HealthDamage += Part.HealthDamage;
        }
        return Total;
    };
    const FUnitDamageResult Result = ApplyHybridHit(Target, 1.f);
    if (!Result.bApplied) return;
    PresentImpact(Target, Context.ActionId);
    PresentHealing(OwnerUnit, OwnerUnit->ReceiveHealing(Result.HealthDamage * HealRatio, OwnerUnit));
    if (bEvolved && IsValid(Target))
    {
        if (EvolvedImpactSound) UGameplayStatics::PlaySoundAtLocation(Target, EvolvedImpactSound, Target->GetActorLocation());
        OnEvolvedImpact(Target, Result);
    }
    if (!SplashTargets.IsEmpty()) PresentAreaImpact(ImpactPosition, Context.ActionId);
    for (const auto& WeakTarget : SplashTargets)
    {
        if (!IsValid(OwnerUnit) || !OwnerUnit->IsAlive() || !OwnerUnit->bInCombat || StrikeActionId != Context.ActionId) break;
        auto* Victim = WeakTarget.Get();
        if (!OwnerUnit->IsEnemyTarget(Victim)) continue;
        const auto SplashResult = ApplyHybridHit(Victim, SplashRatio);
        if (SplashResult.bApplied) PresentImpact(Victim, Context.ActionId);
        // 주변 피해에는 흡혈을 적용하지 않는다.
    }
}
int32 UHeroStrikeSkill::GetKillParticipationCredit(int32 ActionId) const
{
    return ActionId == StrikeActionId && bStrikeExecuted && bImpactProcessed ? StrikeKillCredit : 1;
}
UHeroAreaStrikeSkill::UHeroAreaStrikeSkill()
{
    Settings.SkillId = TEXT("HeroAreaStrike");
    DisplayName = FText::FromString(TEXT("충격의 내려찍기"));
    Description = FText::FromString(TEXT("현재 적에게 <physical>{PHYSICAL_DAMAGE:0} (공격력의 {AD_RATIO}%)</>의 물리 피해와 <magic>{MAGIC_DAMAGE:0} (주문력의 {AP_RATIO}%)</>의 마법 피해를 줍니다. 주변 {SPLASH_RADIUS}칸의 적에게도 각 피해의 {SPLASH_PERCENT}%를 줍니다. 주 대상에게 실제로 준 체력 피해의 {HealthDamageHealRatio:percent}를 회복합니다. 이 스킬로 적을 처치하면 처치 관여가 총 {SkillKillParticipationCredit}회 적용됩니다."));
}
FUnitSkillDefinition UHeroAreaStrikeSkill::BuildSettings() const
{
    auto Config = Super::BuildSettings(); Config.SkillId = TEXT("HeroAreaStrike"); Config.AreaRadius = FMath::Max(1, SplashRadius); return Config;
}
