#pragma once
#include "Blueprint/UserWidget.h"
#include "HeroEvolutionChoiceWidget.generated.h"

class UHeroEvolutionComponent;
class UProjectUITheme;
UCLASS()
class PROJECT_A_API UHeroEvolutionChoiceWidget : public UUserWidget
{
    GENERATED_BODY()
public:
    void Configure(UHeroEvolutionComponent& Evolution) { Source = &Evolution; SetIsFocusable(true); }
    TFunction<bool(int32)> Choose;
protected:
    virtual TSharedRef<SWidget> RebuildWidget() override;
    virtual FReply NativeOnKeyDown(const FGeometry&, const FKeyEvent&) override;
private:
    UPROPERTY() TWeakObjectPtr<UHeroEvolutionComponent> Source;
    UPROPERTY() TObjectPtr<UProjectUITheme> Theme;
    bool bCommitted = false;
};
