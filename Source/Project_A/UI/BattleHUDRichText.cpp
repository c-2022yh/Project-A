#include "BattleHUDRichText.h"
#include "BattleHUDStyle.h"
#include "Framework/Application/SlateApplication.h"
#include "Rendering/SlateRenderer.h"
#include "Fonts/FontMeasure.h"

namespace BattleHUDRichText
{
    void FLine::Append(const FString& Text,ETone Tone)
    {
        if(Text.IsEmpty())return;
        if(!Runs.IsEmpty()&&Runs.Last().Tone==Tone)Runs.Last().Text+=Text;
        else Runs.Add({Text,Tone});
    }
    FString FLine::PlainText() const
    {FString Result;for(const auto& Run:Runs)Result+=Run.Text;return Result;}

    TArray<FRun> Parse(const FString& Text)
    {
        FLine Result;TArray<ETone> Stack;Stack.Add(ETone::Normal);
        for(int32 I=0;I<Text.Len();)
        {
            if(Text[I]==TEXT('<'))
            {
                const int32 End=Text.Find(TEXT(">"),ESearchCase::CaseSensitive,ESearchDir::FromStart,I+1);
                if(End!=INDEX_NONE)
                {
                    const FString Tag=Text.Mid(I+1,End-I-1).ToLower();ETone Tone=ETone::Normal;
                    if(Tag==TEXT("/")&&Stack.Num()>1){Stack.Pop();I=End+1;continue;}
                    const bool Known=Tag==TEXT("physical")||Tag==TEXT("magic")||Tag==TEXT("heal")||Tag==TEXT("shield")||Tag==TEXT("highlight");
                    if(Known&&Text.Find(TEXT("</>"),ESearchCase::CaseSensitive,ESearchDir::FromStart,End+1)!=INDEX_NONE)
                    {
                        if(Tag==TEXT("physical"))Tone=ETone::Physical;
                        else if(Tag==TEXT("magic"))Tone=ETone::Magic;
                        else if(Tag==TEXT("heal"))Tone=ETone::Heal;
                        else if(Tag==TEXT("shield"))Tone=ETone::Shield;
                        else Tone=ETone::Highlight;
                        Stack.Add(Tone);I=End+1;continue;
                    }
                }
            }
            Result.Append(FString::Chr(Text[I++]),Stack.Last());
        }
        return Result.Runs;
    }
    TArray<FLine> Wrap(const FString& Text,float Width,const FSlateFontInfo& Font)
    {
        TArray<FLine> Lines;FLine Line;FString Visible;
        for(const auto& Run:Parse(Text))for(TCHAR C:Run.Text)
        {
            if(C==TEXT('\r'))continue;
            if(C==TEXT('\n')){Lines.Add(MoveTemp(Line));Line=FLine();Visible.Reset();continue;}
            const FString Character=FString::Chr(C),Candidate=Visible+Character;
            const float Length=FSlateApplication::IsInitialized()
                ? FSlateApplication::Get().GetRenderer()->GetFontMeasureService()->Measure(Candidate,Font).X
                : Candidate.Len()*Font.Size;
            if(!Visible.IsEmpty()&&Length>Width){Lines.Add(MoveTemp(Line));Line=FLine();Visible.Reset();}
            Line.Append(Character,Run.Tone);Visible+=Character;
        }
        if(!Visible.IsEmpty())Lines.Add(MoveTemp(Line));
        return Lines;
    }
    FLinearColor Color(ETone Tone,const UBattleHUDStyle& Style)
    {
        switch(Tone)
        {
        case ETone::Physical:return Style.TooltipPhysicalColor;
        case ETone::Magic:return Style.TooltipMagicColor;
        case ETone::Heal:return Style.TooltipHealColor;
        case ETone::Shield:return Style.TooltipShieldColor;
        case ETone::Highlight:return Style.TooltipHighlightColor;
        default:return FLinearColor::White;
        }
    }
}
