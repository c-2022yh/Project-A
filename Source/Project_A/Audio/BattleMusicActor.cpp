#include "BattleMusicActor.h"
#include "BattleAudioSubsystem.h"
#include "Components/AudioComponent.h"
#include "Sound/SoundBase.h"

ABattleMusicActor::ABattleMusicActor()
{
    PrimaryActorTick.bCanEverTick=false;
    MusicAudio=CreateDefaultSubobject<UAudioComponent>(TEXT("MusicAudio"));
    SetRootComponent(MusicAudio);
    MusicAudio->bAutoActivate=false;
    MusicAudio->bAutoDestroy=false;
    MusicAudio->bAllowSpatialization=false;
    MusicAudio->bOverrideAttenuation=true;
    MusicAudio->AttenuationOverrides.bAttenuate=false;
    MusicAudio->AttenuationOverrides.bSpatialize=false;
    MusicAudio->bIsUISound=true;
    MusicAudio->bStopWhenOwnerDestroyed=true;
}

void ABattleMusicActor::BeginPlay()
{
    Super::BeginPlay();
    MusicAudio->OnAudioFinished.AddUniqueDynamic(this,&ABattleMusicActor::OnMusicFinished);
    if(bAutoPlay)PlayMusic();
}

void ABattleMusicActor::PlayMusic()
{
    // 중지 페이드 도중 재시작해도 이전 종료 콜백이 반복 재생을 만들지 않게 한다.
    bMusicRequested=false;
    // BP에서 컴포넌트의 Sound에 지정한 음악도 허용한다. 빈 Music 값으로 지우지 않는다.
    if (!Music) Music = MusicAudio->Sound;
    MusicAudio->Stop();
    MusicAudio->SetSound(Music);
    if(!Music)return;
    if(auto* Audio=UBattleAudioSubsystem::Find(this))Audio->ConfigureMusic(MusicAudio);
    bMusicRequested=true;
    const float Level=FMath::Clamp(Volume,0.f,1.f);
    MusicAudio->SetVolumeMultiplier(Level);
    if(FadeInSeconds>0.f)MusicAudio->FadeIn(FadeInSeconds,1.f);
    else MusicAudio->Play();
}

void ABattleMusicActor::StopMusic()
{
    bMusicRequested=false;
    if(FadeOutSeconds>0.f&&MusicAudio->IsPlaying())MusicAudio->FadeOut(FadeOutSeconds,0.f);
    else MusicAudio->Stop();
}

void ABattleMusicActor::OnMusicFinished()
{
    if(!bMusicRequested)return;
    if(bLoop&&Music)
    {
        MusicAudio->SetVolumeMultiplier(FMath::Clamp(Volume,0.f,1.f));
        MusicAudio->Play();
    }
    else bMusicRequested=false;
}

void ABattleMusicActor::EndPlay(const EEndPlayReason::Type Reason)
{
    bMusicRequested=false;
    MusicAudio->OnAudioFinished.RemoveDynamic(this,&ABattleMusicActor::OnMusicFinished);
    MusicAudio->Stop();
    Super::EndPlay(Reason);
}
