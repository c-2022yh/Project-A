#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimNotifies/AnimNotify.h"
#include "AnimNotify_UnitSwingSound.generated.h"

class USoundBase;

// 몽타주는 타이밍만 공유하고, 소리는 각 유닛의 BasicAttack 설정에서 선택한다.
UCLASS(const, meta=(DisplayName="Unit Swing Sound"))
class PROJECT_A_API UAnimNotify_UnitSwingSound : public UAnimNotify
{
    GENERATED_BODY()
public:
    // 유닛별 소리를 비워두면 몽타주 Notify에 지정한 기본 소리를 사용한다.
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AnimNotify", meta=(ToolTip="유닛의 Swing Sound가 비어 있을 때 재생할 기본 소리. 기존 Play Sound의 사운드를 여기에 옮긴다."))
    TObjectPtr<USoundBase> DefaultSound = nullptr;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AnimNotify", meta=(ClampMin="0"))
    float VolumeMultiplier = 0.5f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AnimNotify", meta=(ClampMin="0.01"))
    float PitchMultiplier = 1.f;

    virtual FString GetNotifyName_Implementation() const override;
    virtual void Notify(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation,
        const FAnimNotifyEventReference& EventReference) override;
};
