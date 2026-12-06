#include "HeroStrikeSkill.h"
#include "../BattleUnitBase.h"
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
    return FMath::IsFinite(Ratio) && Ratio > 0.f;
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
    StrikeHealRatio = FMath::IsFinite(HealthDamageHealRatio) ? FMath::Clamp(HealthDamageHealRatio, 0.f, 1.f) : 0.f;
    PresentState(OwnerUnit, Settings.SkillId, ESkillVisualState::CastingUntilImpact, ActionId);
}

void UHeroStrikeSkill::ClearExecution()
{
    StrikeActionId = 0;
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
    FUnitDamageRequest Damage = Context;
    Damage.Victim = Target;
    Damage.Type = EUnitDamageType::Physical;
    Damage.RawDamage = OwnerUnit->FinalStats.AttackDamage * StrikeDamageRatio;
    Damage.DamageId = FGuid::NewGuid();
    // 직접 스킬로 바뀌어도 기존 치명타 확률/배율은 한 번만 적용한다.
    Damage.bCritical = FMath::FRand() < OwnerUnit->FinalStats.CriticalChance;
    if (Damage.bCritical) Damage.OffenseMultiplier *= OwnerUnit->FinalStats.CriticalMultiplier;
    const FUnitDamageResult Result = Target->ReceiveDamage(Damage);
    if (!Result.bApplied) return;
    PresentImpact(Target, Context.ActionId);
    PresentHealing(OwnerUnit, OwnerUnit->ReceiveHealing(Result.HealthDamage * HealRatio, OwnerUnit));
    if (bEvolved && IsValid(Target))
    {
        if (EvolvedImpactSound) UGameplayStatics::PlaySoundAtLocation(Target, EvolvedImpactSound, Target->GetActorLocation());
        OnEvolvedImpact(Target, Result);
    }
}
