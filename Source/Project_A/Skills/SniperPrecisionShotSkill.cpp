#include "SniperPrecisionShotSkill.h"
#include "../BattleUnitBase.h"
#include "../Presentation/SkillPresentationComponent.h"

FUnitSkillDefinition USniperPrecisionShotSkill::BuildSettings() const
{
    FUnitSkillDefinition Config;
    Config.SkillId = TEXT("SniperPrecisionShot");
    Config.Trigger = EUnitTrigger::BasicAttackHit;
    return Config;
}

void USniperPrecisionShotSkill::ModifyBasicAttackRelease(float AttackDamage, float CriticalMultiplier, FUnitDamageRequest& Damage) const
{
    if (!IsBasicAttackPresentationReady()) return;
    Damage.RawDamage = AttackDamage * (FMath::IsFinite(AttackDamageRatio) ? FMath::Max(0.f, AttackDamageRatio) : 0.f);
    Damage.SkillId = Settings.SkillId;
    if (!Damage.bCritical)
    {
        Damage.bCritical = true;
        Damage.OffenseMultiplier *= CriticalMultiplier;
    }
}

void USniperPrecisionShotSkill::OnBasicAttackReleased()
{
    Counter = Counter >= FMath::Max(1, ShotInterval) - 1 ? 0 : Counter + 1;
    RefreshReadyPresentation();
}

bool USniperPrecisionShotSkill::IsBasicAttackPresentationReady() const
{
    return Counter >= FMath::Max(1, ShotInterval) - 1;
}

bool USniperPrecisionShotSkill::OverridesBasicAttackSwingSound() const
{
    return IsBasicAttackPresentationReady() && Presentation.Release.Sound != nullptr;
}

void USniperPrecisionShotSkill::ModifyBasicAttackPresentation(const FUnitDamageRequest& Damage, FUnitProjectileVisualDefinition& Visual,
    FSkillPresentationCue& Release, FSkillPresentationCue& Impact) const
{
    if (Damage.SkillId != Settings.SkillId || !IsBasicAttackPresentationReady()) return;
    if (ProjectileMesh) { Visual.Mesh = ProjectileMesh; Visual.Material = ProjectileMaterial; }
    else if (ProjectileMaterial) Visual.Material = ProjectileMaterial;
    const FVector Multiplier = ProjectileScaleMultiplier.ContainsNaN() ? FVector::OneVector
        : ProjectileScaleMultiplier.ComponentMax(FVector::ZeroVector);
    Visual.Scale *= Multiplier;
    if (!ProjectileRotationOffset.ContainsNaN())
        Visual.Rotation = (Visual.Rotation.Quaternion() * ProjectileRotationOffset.Quaternion()).Rotator();
    if (ProjectileTrailSystem) Visual.TrailSystem = ProjectileTrailSystem;
    Release = Presentation.Release;
    Impact = Presentation.Impact;
}

void USniperPrecisionShotSkill::RefreshReadyPresentation()
{
    if (!IsValid(OwnerUnit) || !OwnerUnit->SkillPresentation) return;
    if (IsBasicAttackPresentationReady() && OwnerUnit->bInCombat && OwnerUnit->IsAlive())
        OwnerUnit->SkillPresentation->Track(Settings.SkillId, ESkillVisualState::BasicAttackReady, this, Presentation.State);
    OwnerUnit->SkillPresentation->RefreshStates();
}

void USniperPrecisionShotSkill::ResetRuntime()
{
    Super::ResetRuntime();
    RefreshReadyPresentation();
}

void USniperPrecisionShotSkill::TickRuntime(float DeltaSeconds)
{
    RefreshReadyPresentation();
}
