#pragma once

#include "Blueprint/UserWidget.h"
#include "ProjectGameGuide.generated.h"

class UBasicButton;
class UProjectUITheme;
class UTextBlock;

UCLASS()
class UProjectGameGuide : public UUserWidget
{
    GENERATED_BODY()

public:
    void Configure(UProjectUITheme& InTheme, FSimpleDelegate InClose);

protected:
    virtual TSharedRef<SWidget> RebuildWidget() override;
    virtual FReply NativeOnPreviewKeyDown(const FGeometry& Geometry, const FKeyEvent& Event) override;

private:
    UPROPERTY(Transient) TObjectPtr<UProjectUITheme> Theme;
    UPROPERTY(Transient) TObjectPtr<UTextBlock> RoundDetails;
    UPROPERTY(Transient) TArray<TObjectPtr<UBasicButton>> RoundButtons;
    TArray<FText> RoundDescriptions;
    FSimpleDelegate Close;

    void SelectRound(int32 Index);
};
