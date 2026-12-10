#include "../BattleUnitBase.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/BillboardComponent.h"
#include "NiagaraComponent.h"
#include "Kismet/GameplayStatics.h"
#include "GameFramework/PlayerController.h"

namespace UnitStatusPresentation
{
    void LoopSections(UAnimInstance* Anim, UAnimMontage* Montage)
    {
        const int32 Count = Montage->GetNumSections();
        for (int32 Index = 0; Index < Count; ++Index)
            Anim->Montage_SetNextSection(Montage->GetSectionName(Index),
                Montage->GetSectionName((Index + 1) % Count), Montage);
    }
}

bool ABattleUnitBase::HasArmorBreak() const
{
    return bInCombat && IsAlive() && ActiveModifiers.ContainsByPredicate([](const FUnitTimedModifier& E)
        { return E.RemainingSeconds > 0.f && E.Modifier.ArmorReduction > 0.f; });
}

bool ABattleUnitBase::HasMagicResistBreak() const
{
    if (!bInCombat || !IsAlive()) return false;
    if (ActiveModifiers.ContainsByPredicate([](const FUnitTimedModifier& E)
        { return E.RemainingSeconds > 0.f && E.Modifier.MagicResistanceReduction > 0.f; })) return true;
    for (const auto& Entry : PeriodicEffects)
        if (Entry.Value.RemainingSeconds > 0.0 && Entry.Value.MagicResistanceReduction > 0.f) return true;
    return false;
}

void ABattleUnitBase::RefreshStatusPresentation()
{
    if (StatusVisualRoot)
    {
        // 위치·크기는 BP 설정을 유지하고, 아이콘의 좌우 축만 유닛 회전에서 분리한다.
        FVector ScreenRight = FVector::ForwardVector;
        if (const APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0))
        {
            FVector ViewLocation; FRotator ViewRotation;
            PC->GetPlayerViewPoint(ViewLocation, ViewRotation);
            ScreenRight = FRotationMatrix(ViewRotation).GetUnitAxis(EAxis::Y);
            ScreenRight.Z = 0.f;
            if (!ScreenRight.Normalize()) ScreenRight = FVector::ForwardVector;
        }
        StatusVisualRoot->SetAbsolute(false, true, false);
        StatusVisualRoot->SetWorldRotation(FRotationMatrix::MakeFromXZ(ScreenRight, FVector::UpVector).Rotator());
    }
    if (ArmorBreakIcon) ArmorBreakIcon->SetHiddenInGame(!HasArmorBreak());
    if (MagicResistBreakIcon) MagicResistBreakIcon->SetHiddenInGame(!HasMagicResistBreak());
    const bool bStunned = bInCombat && IsAlive() && IsStunned();
    if (StunEffect)
    {
        if (bStunned && !bStunEffectRequested && StunEffect->GetAsset()) StunEffect->Activate(true);
        else if (!bStunned && bStunEffectRequested) StunEffect->DeactivateImmediate();
        StunEffect->SetHiddenInGame(!bStunned);
    }
    bStunEffectRequested = bStunned;

    UAnimInstance* Anim = Body ? Body->GetAnimInstance() : nullptr;
    // 기절 중단 방지 시전은 유지한다. 표시만 켜고 시전 모션을 덮어쓰지 않는다.
    const bool bPlayStun = bStunned && ActionState == EUnitActionState::Idle;
    UAnimMontage* Montage = Definition.Animations.StunMontage;
    if (ActiveStunMontage && (!bPlayStun || Montage != ActiveStunMontage))
    {
        if (Anim) Anim->Montage_Stop(0.1f, ActiveStunMontage);
        ActiveStunMontage = nullptr;
    }
    if (bPlayStun && Anim && Montage && (!ActiveStunMontage || !Anim->Montage_IsActive(ActiveStunMontage)))
    {
        if (Anim->Montage_Play(Montage) > 0.f)
        {
            ActiveStunMontage = Montage;
            if (Definition.Animations.bHoldStunLastFrame)
            {
                // 원본 에셋 대신 이 유닛의 인스턴스만 끝 자세를 유지한다.
                if (FAnimMontageInstance* Instance = Anim->GetActiveInstanceForMontage(Montage))
                    Instance->bEnableAutoBlendOut = false;
                const int32 Count = Montage->GetNumSections();
                for (int32 Index = 0; Index < Count; ++Index)
                    Anim->Montage_SetNextSection(Montage->GetSectionName(Index),
                        Index + 1 < Count ? Montage->GetSectionName(Index + 1) : NAME_None, Montage);
            }
            else UnitStatusPresentation::LoopSections(Anim, Montage);
        }
    }
}

float ABattleUnitBase::PlayVictoryAnimation(float DurationSeconds, bool bLoopUntilStopped)
{
    UAnimMontage* Montage = Definition.Animations.VictoryMontage;
    UAnimInstance* Anim = Body ? Body->GetAnimInstance() : nullptr;
    if (!IsAlive() || bInCombat || ActionState != EUnitActionState::Idle || !Montage || !Anim) return 0.f;
    if (ActiveVictoryMontage == Montage && IsVictoryAnimationActive())
    {
        bLoopVictoryPresentation |= bLoopUntilStopped;
        return 0.f;
    }
    StopVictoryPresentation();
    const float Played = Anim->Montage_Play(Montage);
    if (Played <= 0.f) return 0.f;
    ActiveVictoryMontage = Montage;
    bLoopVictoryPresentation = bLoopUntilStopped;
    VictoryPresentationRemaining = FMath::IsFinite(DurationSeconds) && DurationSeconds > 0.f ? DurationSeconds : Played;
    UnitStatusPresentation::LoopSections(Anim, Montage);
    return Played;
}

void ABattleUnitBase::StopVictoryPresentation()
{
    if (ActiveVictoryMontage && Body)
        if (UAnimInstance* Anim = Body->GetAnimInstance()) Anim->Montage_Stop(0.1f, ActiveVictoryMontage);
    ActiveVictoryMontage = nullptr;
    VictoryPresentationRemaining = 0.f;
    bLoopVictoryPresentation = false;
}

void ABattleUnitBase::TickStatusPresentation(float Delta)
{
    RefreshStatusPresentation();
    if (!IsVictoryAnimationActive()) return;
    if (!bLoopVictoryPresentation) VictoryPresentationRemaining -= Delta;
    if ((!bLoopVictoryPresentation && VictoryPresentationRemaining <= 0.f) || !IsAlive() || bInCombat || ActionState != EUnitActionState::Idle)
    { StopVictoryPresentation(); return; }
    if (Body)
        if (UAnimInstance* Anim = Body->GetAnimInstance())
            if (ActiveVictoryMontage && !Anim->Montage_IsActive(ActiveVictoryMontage))
                if (Anim->Montage_Play(ActiveVictoryMontage) > 0.f)
                    UnitStatusPresentation::LoopSections(Anim, ActiveVictoryMontage);
}
