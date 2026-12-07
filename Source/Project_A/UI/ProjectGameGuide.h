#pragma once

#include "Blueprint/UserWidget.h"
#include "ProjectGameGuide.generated.h"

class UBasicButton;
class UProjectUITheme;
class UDataTable;
class UUnitPreviewInfo;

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
    UPROPERTY(Transient) TObjectPtr<UDataTable> Units;
    UPROPERTY(Transient) TObjectPtr<UUnitPreviewInfo> UnitInfo;
    UPROPERTY(Transient) TArray<TObjectPtr<UBasicButton>> StarButtons;
    FName SelectedUnit;
    int32 SelectedStars = 1;
    int32 PartyStars = 1;
    FSimpleDelegate Close;

    void SelectUnit(FName Id);
    void SelectStars(int32 Stars);
    void RefreshDetails();
};
