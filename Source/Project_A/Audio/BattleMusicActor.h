#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "BattleMusicActor.generated.h"

class UAudioComponent;
class USoundBase;

// 각 맵에 한 개 배치하고 음악을 지정한다. 맵 종료 시 함께 정지한다.
UCLASS(Blueprintable)
class PROJECT_A_API ABattleMusicActor : public AActor
{
    GENERATED_BODY()
public:
    ABattleMusicActor();
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Music") TObjectPtr<UAudioComponent> MusicAudio;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Music") TObjectPtr<USoundBase> Music = nullptr;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Music", meta=(ClampMin="0",ClampMax="1")) float Volume = .35f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Music") bool bAutoPlay = true;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Music") bool bLoop = true;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Music", meta=(ClampMin="0")) float FadeInSeconds = .5f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Music", meta=(ClampMin="0")) float FadeOutSeconds = .3f;
    UFUNCTION(BlueprintCallable, Category="Music") void PlayMusic();
    UFUNCTION(BlueprintCallable, Category="Music") void StopMusic();
    UFUNCTION(BlueprintPure, Category="Music") bool IsMusicRequested() const { return bMusicRequested; }
protected:
    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type Reason) override;
private:
    bool bMusicRequested = false;
    UFUNCTION() void OnMusicFinished();
};
