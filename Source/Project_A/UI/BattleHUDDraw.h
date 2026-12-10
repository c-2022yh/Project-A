#pragma once
#include "BattleHUDStyle.h"
#include "BattleHUDRichText.h"
#include "Rendering/DrawElements.h"
#include "Styling/CoreStyle.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "Engine/Texture2D.h"
#include "Framework/Application/SlateApplication.h"
#include "Fonts/FontMeasure.h"
#include "Rendering/SlateRenderer.h"

namespace BattleHUDDraw
{
    // 라운드 패널과 피해량 패널을 분리하고 여섯 유닛의 표시 높이를 확보한다.
    struct FMeterLayout
    {
        float RoundHeight,BodyTop,RowTop,RowStep,BodyHeight;
        explicit FMeterLayout(const UBattleHUDStyle& Style)
        {
            const auto& F=Style.DamageFonts;
            RoundHeight=FMath::Max(100.f,46.f+F.Round+F.Deployment);
            BodyTop=RoundHeight+FMath::Clamp(Style.RoundMeterGap,0.f,64.f);
            RowTop=48.f+F.Heading+F.Legend;
            RowStep=FMath::Max(65.f,FMath::Max(F.UnitName,F.DamageValue)+47.f);
            BodyHeight=FMath::Max(Style.MeterSize.Y,RowTop+6.f*RowStep+16.f);
        }
        int32 VisibleRows() const {return FMath::Max(6,FMath::FloorToInt((BodyHeight-RowTop-16.f)/RowStep));}
    };
    inline const FLinearColor Muted(0.62f, 0.7f, 0.79f, 1.f);
    inline const FLinearColor Green(0.35f, 0.94f, 0.58f, 1.f);
    inline const FLinearColor Red(1.f, 0.3f, 0.25f, 1.f);
    inline FSlateRect PanelRect(float X, float Y, float W, float H) { return FSlateRect(X, Y, X+W, Y+H); }
    inline FString Number(float V) { return FText::AsNumber(FMath::RoundToInt(V)).ToString(); }
    inline FSlateFontInfo Font(const UBattleHUDStyle& Style, float Size)
    {
        FSlateFontInfo Result = Style.Font.FontObject ? Style.Font : FCoreStyle::GetDefaultFontStyle("Regular", 16);
        // Size는 화면 배율까지 적용된 값이다. 작은 창에서도 에디터 설정 비율을 유지한다.
        Result.Size = FMath::Max(1, FMath::RoundToInt(FMath::IsFinite(Size)?Size:16.f)); return Result;
    }
    inline TArray<FString> Wrap(const FString& Text, float Width, const FSlateFontInfo& FontInfo)
    {
        TArray<FString> Lines; FString Line;
        for (TCHAR C : Text)
        {
            if (C == '\r') continue;
            if (C == '\n') { Lines.Add(Line); Line.Reset(); continue; }
            const FString Candidate = Line + FString::Chr(C);
            const float Length = FSlateApplication::IsInitialized()
                ? FSlateApplication::Get().GetRenderer()->GetFontMeasureService()->Measure(Candidate, FontInfo).X
                : Candidate.Len() * FontInfo.Size;
            if (!Line.IsEmpty() && Length > Width) { Lines.Add(Line); Line.Reset(); }
            Line.AppendChar(C);
        }
        if (!Line.IsEmpty()) Lines.Add(Line);
        return Lines;
    }
    struct FPainter
    {
        const FGeometry& G; FSlateWindowElementList& E; int32 Layer; float S; const UBattleHUDStyle& Style;
        void Box(FSlateRect R, FLinearColor Color, float Radius = 6.f, FLinearColor Border = FLinearColor::Transparent, float BorderWidth = 1.5f)
        {
            const FVector2D P(R.Left*S, R.Top*S), Size((R.Right-R.Left)*S, (R.Bottom-R.Top)*S);
            if (Border.A > 0.f)
            {
                const float Inset=FMath::Clamp(BorderWidth,0.f,FMath::Max(0.f,FMath::Min(R.Right-R.Left,R.Bottom-R.Top)*.5f));
                FSlateRoundedBoxBrush Outer(Border, Radius*S);
                FSlateDrawElement::MakeBox(E, Layer++, G.ToPaintGeometry(Size, FSlateLayoutTransform(P)), &Outer, ESlateDrawEffect::None, Border);
                FSlateRoundedBoxBrush Inner(Color, FMath::Max(0.f, Radius-Inset)*S);
                FSlateDrawElement::MakeBox(E, Layer++, G.ToPaintGeometry(Size-FVector2D(2*Inset*S), FSlateLayoutTransform(P+FVector2D(Inset*S))), &Inner, ESlateDrawEffect::None, Color);
            }
            else
            {
                FSlateRoundedBoxBrush Brush(Color, Radius*S);
                FSlateDrawElement::MakeBox(E, Layer++, G.ToPaintGeometry(Size, FSlateLayoutTransform(P)), &Brush, ESlateDrawEffect::None, Color);
            }
        }
        void Text(const FString& Value, float X, float Y, float Size = 18.f, FLinearColor Color = FLinearColor::White)
        {
            const auto FontInfo=Font(Style,Size*S);
            const FVector2D Extent=FSlateApplication::Get().GetRenderer()->GetFontMeasureService()->Measure(Value,FontInfo);
            FSlateDrawElement::MakeText(E, Layer++, G.ToPaintGeometry(Extent.ComponentMax(FVector2D(1,1)),
                FSlateLayoutTransform(FVector2D(X*S,Y*S))), Value, FontInfo, ESlateDrawEffect::None, Color);
        }
        void RichLine(const BattleHUDRichText::FLine& Line,float X,float Y,float Size)
        {
            const auto FontInfo=Font(Style,Size*S);
            for(const auto& Run:Line.Runs)
            {
                Text(Run.Text,X,Y,Size,BattleHUDRichText::Color(Run.Tone,Style));
                X+=FSlateApplication::Get().GetRenderer()->GetFontMeasureService()->Measure(Run.Text,FontInfo).X/S;
            }
        }
        void Gold(int32 Amount, float X, float Y, float Size = 18.f)
        {
            if (!Style.GoldIcon)
            {
                Text(FString::Printf(TEXT("%d 골드"),Amount),X,Y,Size,Style.Accent);
                return;
            }
            const float Side=Size*1.25f;
            FSlateBrush Brush; Brush.SetResourceObject(Style.GoldIcon); Brush.DrawAs=ESlateBrushDrawType::Image;
            FSlateDrawElement::MakeBox(E,Layer++,G.ToPaintGeometry(FVector2D(Side*S,Side*S),
                FSlateLayoutTransform(FVector2D(X*S,Y*S))),&Brush);
            Text(FString::FromInt(Amount),X+Side+6.f,Y,Size,Style.Accent);
        }
        void Icon(UTexture2D* Texture, FSlateRect R, const FString& Fallback, FLinearColor Tint)
        {
            Box(R, FLinearColor(Tint.R*.22f, Tint.G*.22f, Tint.B*.22f,1), 7.f, Tint.CopyWithNewOpacity(.75f));
            if (Texture)
            {
                FSlateBrush Brush; Brush.SetResourceObject(Texture); Brush.DrawAs = ESlateBrushDrawType::Image;
                FSlateDrawElement::MakeBox(E, Layer++, G.ToPaintGeometry(
                    FVector2D((R.Right-R.Left-6)*S,(R.Bottom-R.Top-6)*S),
                    FSlateLayoutTransform(FVector2D((R.Left+3)*S,(R.Top+3)*S))), &Brush);
            }
            else
            {
                const float Side = FMath::Min(R.Right-R.Left,R.Bottom-R.Top);
                const FString Label=Fallback.Left(2);const float PointSize=Side*.26f;
                const FVector2D Extent=FSlateApplication::Get().GetRenderer()->GetFontMeasureService()->Measure(Label,Font(Style,PointSize*S));
                Text(Label,(R.Left+R.Right)*.5f-Extent.X/(2*S),(R.Top+R.Bottom)*.5f-Extent.Y/(2*S),PointSize,Tint);
            }
        }
    };
}
