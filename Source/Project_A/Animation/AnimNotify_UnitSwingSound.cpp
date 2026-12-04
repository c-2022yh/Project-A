#include "AnimNotify_UnitSwingSound.h"
#include "../BattleUnitBase.h"
#include "Components/SkeletalMeshComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"

FString UAnimNotify_UnitSwingSound::GetNotifyName_Implementation() const
{
    return TEXT("Unit Swing Sound");
}

void UAnimNotify_UnitSwingSound::Notify(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation,
    const FAnimNotifyEventReference& EventReference)
{
    Super::Notify(MeshComp, Animation, EventReference);
    if (!IsValid(MeshComp)) return;

    ABattleUnitBase* Unit = Cast<ABattleUnitBase>(MeshComp->GetOwner());
    // 에디터 프리뷰나 사망/전투 종료 후 남은 모션에서는 재생하지 않는다.
    // Notify 객체는 공유되므로 유닛별 런타임 상태를 여기에 저장하지 않는다.
    if (!IsValid(Unit) || MeshComp != Unit->Body || !Unit->bInCombat || !Unit->IsAlive()
        || Unit->ActionState != EUnitActionState::BasicAttack) return;

    if (Unit->ShouldSuppressBasicAttackSwingSound()) return;
    USoundBase* Sound = Unit->Definition.BasicAttack.SwingSound;
    if (!IsValid(Sound)) Sound = DefaultSound;
    if (!IsValid(Sound) || !FMath::IsFinite(VolumeMultiplier) || VolumeMultiplier <= 0.f
        || !FMath::IsFinite(PitchMultiplier) || PitchMultiplier <= 0.f) return;

    // 적중 여부와 무관한 휘두름 소리다. 피해/투사체 발사/명중음은 기존 경로에서 처리한다.
    UGameplayStatics::PlaySoundAtLocation(Unit, Sound, Unit->GetActorLocation(),
        VolumeMultiplier, PitchMultiplier);
}
