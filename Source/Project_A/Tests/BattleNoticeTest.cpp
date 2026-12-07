#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "../UI/BattleNoticeWidget.h"
#include "../UI/BattleHUDStyle.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBattleNoticeTest, "ProjectA.UI.BattleNotice",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FBattleNoticeTest::RunTest(const FString& Parameters)
{
    auto* Notice = NewObject<UBattleNoticeWidget>();
    Notice->Style = NewObject<UBattleHUDStyle>(Notice);
    TestTrue(TEXT("Notice cannot block mouse input"), Notice->GetVisibility() == ESlateVisibility::HitTestInvisible);
    Notice->ShowNotice(TEXT("Gold"));
    Notice->AdvanceNotice(2.f);
    Notice->ShowNotice(TEXT("Hero"));
    Notice->AdvanceNotice(1.1f);
    TestEqual(TEXT("Previous notice expiry cannot hide replacement"), Notice->Message, FString(TEXT("Hero")));
    Notice->AdvanceNotice(1.f);
    Notice->ShowNotice(TEXT("Hero"));
    Notice->AdvanceNotice(2.9f);
    TestFalse(TEXT("Repeated notice refreshes its lifetime"), Notice->Message.IsEmpty());
    Notice->AdvanceNotice(.2f);
    TestTrue(TEXT("Latest notice expires"), Notice->Message.IsEmpty());
    Notice->ShowNotice(TEXT("Gold"));
    Notice->ShowNotice(TEXT(""));
    TestTrue(TEXT("Empty notice clears immediately"), Notice->Message.IsEmpty() && Notice->RemainingSeconds == 0.f);
    return true;
}
#endif
