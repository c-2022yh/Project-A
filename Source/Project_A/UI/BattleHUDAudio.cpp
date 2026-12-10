#include "BattleHUDWidget.h"
#include "BattleHUDDraw.h"
#include "../Audio/BattleAudioSubsystem.h"

int32 UBattleHUDWidget::PaintAudioSettings(const FGeometry& G,FSlateWindowElementList& E,int32 L) const
{
    using namespace BattleHUDDraw;
    FPainter P{G,E,L,DesignScale,*Style};const float W=520.f;
    P.Box(PanelRect(0,0,W,380),Style->Background,12,Style->Outline);
    P.Text(TEXT("사운드 설정"),24,20,Style->AudioFonts.Title);
    P.Text(TEXT("×"),W-40,16,Style->AudioFonts.Close,Muted);
    FBattleHUDHit Close;Close.Region=EBattleHUDRegion::Settings;Close.Action=EBattleHUDAction::CloseAudioSettings;Close.Key=TEXT("Audio.Close");Close.Rect=PanelRect(W-52,8,44,44);AddHit(Close);
    const auto* Audio=UBattleAudioSubsystem::Find(this);
    const auto V=Audio?Audio->GetVolumes():FBattleAudioVolumes();
    const float Values[]={V.Master,V.Music,V.Effects,V.UI};
    const TCHAR* Labels[]={TEXT("전체"),TEXT("BGM"),TEXT("전투 효과음"),TEXT("UI")};
    for(int32 I=0;I<4;++I)
    {
        const float Y=88+I*54;
        P.Text(Labels[I],24,Y,Style->AudioFonts.Label);P.Box(PanelRect(170,Y+3,230,22),Style->Card,6);
        if(Values[I]>0)P.Box(PanelRect(170,Y+3,230*Values[I],22),Style->Hover,6);
        P.Text(FString::Printf(TEXT("%d%%"),FMath::RoundToInt(Values[I]*100)),W-85,Y,Style->AudioFonts.Value);
        FBattleHUDHit Hit;Hit.Region=EBattleHUDRegion::Settings;Hit.Action=EBattleHUDAction::AudioVolume;Hit.Key=FString::Printf(TEXT("Audio.Volume.%d"),I);Hit.Index=I;Hit.Rect=PanelRect(170,Y-3,230,34);AddHit(MoveTemp(Hit));
    }
    P.Box(PanelRect(24,315,150,40),Style->Card,6,Style->Outline);P.Text(TEXT("기본값 복원"),40,324,Style->AudioFonts.Button);
    FBattleHUDHit Reset;Reset.Region=EBattleHUDRegion::Settings;Reset.Action=EBattleHUDAction::ResetAudio;Reset.Key=TEXT("Audio.Reset");Reset.Rect=PanelRect(24,315,150,40);AddHit(Reset);
    P.Text(TEXT("변경한 볼륨은 자동 저장됩니다."),197,326,Style->AudioFonts.Hint,Muted);
    return P.Layer;
}
