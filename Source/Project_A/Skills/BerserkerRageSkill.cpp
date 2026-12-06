#include "BerserkerRageSkill.h"
#include "../BattleUnitBase.h"
#include "../Presentation/SkillPresentationComponent.h"
#include "NiagaraComponent.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"

float UBerserkerRageSkill::GetRageAuraIntensity() const
{
    if (!IsValid(OwnerUnit) || !OwnerUnit->bInCombat || !OwnerUnit->IsAlive()
        || !FMath::IsFinite(MaxAttackSpeedBonus) || MaxAttackSpeedBonus <= 0.f) return 0.f;
    const float HealthRatio = OwnerUnit->CurrentHP / FMath::Max(1.f, OwnerUnit->FinalStats.MaxHealth);
    return FMath::Clamp(GetHealthBasedAttackSpeedBonus(HealthRatio) / MaxAttackSpeedBonus, 0.f, 1.f);
}

void UBerserkerRageSkill::ClearRageAura()
{
    if (UNiagaraComponent* Effect = RageAura.Get()) Effect->DestroyComponent();
    RageAura.Reset(); LastAuraIntensity = -1.f;
}

void UBerserkerRageSkill::ClearExecution()
{
    ClearRageAura();
    Super::ClearExecution();
}

void UBerserkerRageSkill::TickRuntime(float DeltaSeconds)
{
    const float Intensity = GetRageAuraIntensity();
    const FSkillPresentationCue& Cue = Presentation.State.Loop;
    USceneComponent* Anchor = USkillPresentationComponent::ResolveAnchor(OwnerUnit, Cue.Anchor);
    if (Intensity <= UE_SMALL_NUMBER || !IsValid(Cue.Effect) || !IsValid(Anchor))
    {
        ClearRageAura(); return;
    }
    UNiagaraComponent* Effect = RageAura.Get();
    if (Effect && (Effect->GetAsset() != Cue.Effect || Effect->GetAttachParent() != Anchor))
    { ClearRageAura(); Effect = nullptr; }
    bool bCreated = false;
    if (!Effect)
    {
        // 처음부터 올바른 강도로 시작하도록 자동 활성화 전에 User 값을 설정한다.
        Effect = UNiagaraFunctionLibrary::SpawnSystemAttached(Cue.Effect, Anchor, NAME_None, Cue.Offset,
            Cue.Rotation, EAttachLocation::KeepRelativeOffset, false, false);
        if (!Effect) return;
        Effect->SetRelativeScale3D(Cue.Scale); RageAura = Effect; bCreated = true;
    }
    if (bCreated || Intensity != LastAuraIntensity)
    {
        Effect->SetVariableFloat(TEXT("User.RageIntensity"), Intensity);
        LastAuraIntensity = Intensity;
    }
    if (bCreated) Effect->Activate(true);
    // 체력 변화마다 새 오라를 만들거나 소리를 재생하지 않는다.
}

FUnitSkillDefinition UBerserkerRageSkill::BuildSettings() const
{
    FUnitSkillDefinition Config;
    Config.SkillId = TEXT("BerserkerRage");
    Config.Trigger = EUnitTrigger::CombatStart;
    Config.Target = EUnitSkillTarget::Self;
    return Config;
}

float UBerserkerRageSkill::GetHealthBasedAttackSpeedBonus(float HealthRatio) const
{
    if (!FMath::IsFinite(AttackSpeedPerMissingHealth) || !FMath::IsFinite(MaxAttackSpeedBonus)) return 0.f;
    const float MissingHealth = 1.f - FMath::Clamp(HealthRatio, 0.f, 1.f);
    return FMath::Min(MissingHealth * FMath::Max(0.f, AttackSpeedPerMissingHealth),
        FMath::Max(0.f, MaxAttackSpeedBonus));
}

bool UBerserkerRageSkill::ShouldActivate_Implementation(EUnitTrigger Event, const FUnitDamageRequest& Context, const FUnitDamageResult& Result)
{
    // 공속 계산과 평타 명중 콜백에서 처리한다.
    return false;
}

void UBerserkerRageSkill::OnBasicAttackLanded(const FUnitDamageResult& Result)
{
    if (!IsValid(OwnerUnit) || Result.HealthDamage <= 0.f || !FMath::IsFinite(BasicAttackLifestealRatio)) return;
    const float HealRatio = FMath::Clamp(BasicAttackLifestealRatio, 0.f, 1.f);
    OwnerUnit->ReceiveHealing(Result.HealthDamage * HealRatio, OwnerUnit);
}
