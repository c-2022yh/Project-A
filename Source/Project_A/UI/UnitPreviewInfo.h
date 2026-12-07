#pragma once
#include "Blueprint/UserWidget.h"
#include "Engine/DataTable.h"
#include "UnitPreviewInfo.generated.h"

class UVerticalBox;
class UScrollBox;

UCLASS()
class PROJECT_A_API UUnitPreviewInfo : public UUserWidget
{
    GENERATED_BODY()
public:
    void Configure(FDataTableRowHandle Row, int32 Stars);
protected:
    virtual TSharedRef<SWidget> RebuildWidget() override;
private:
    UPROPERTY(Transient) FDataTableRowHandle UnitData;
    UPROPERTY(Transient) TObjectPtr<UDataTable> SkillTextStyles;
    UPROPERTY(Transient) TObjectPtr<UVerticalBox> Details;
    UPROPERTY(Transient) TObjectPtr<UScrollBox> DetailsScroll;
    int32 SelectedStars = 1;
    void RefreshDetails();
};
