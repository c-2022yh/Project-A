#pragma once
#include "CoreMinimal.h"
#include "Fonts/SlateFontInfo.h"

class UBattleHUDStyle;

namespace BattleHUDRichText
{
    enum class ETone : uint8 { Normal, Physical, Magic, Heal, Shield, Highlight };
    struct FRun { FString Text; ETone Tone=ETone::Normal; };
    struct FLine
    {
        TArray<FRun> Runs;
        void Append(const FString& Text,ETone Tone);
        FString PlainText() const;
    };
    TArray<FRun> Parse(const FString& Text);
    TArray<FLine> Wrap(const FString& Text,float Width,const FSlateFontInfo& Font);
    FLinearColor Color(ETone Tone,const UBattleHUDStyle& Style);
}
