#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "../BoardManager.h"
#include "../BoardTile.h"
#include "../BattleUnitBase.h"
#include "../Skills/BlackfeatherArrowRainSkill.h"
#include "../Skills/MeleeSplashPassiveSkill.h"
#include "../Skills/AssassinShadowStrikeSkill.h"
#include "../Skills/DirectionalMeleeSkills.h"
#include "../Skills/ElementalistSkill.h"
#include "../Skills/RaiderAmbushSkill.h"
#include "../Presentation/SkillPresentationComponent.h"
#include "Sound/SoundWave.h"
#include "NiagaraSystem.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/WidgetComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Engine/GameInstance.h"

namespace BoardMovementTests
{
    struct FFixture
    {
        UWorld* World = nullptr;
        ABoardManager* Board = nullptr;
        UDataTable* Table = nullptr;
        uint64 SavedFrame = GFrameCounter;
        int32 Sequence = 0;
        FFixture()
        {
            World = UWorld::CreateWorld(EWorldType::Game, false);
            FWorldContext& Context = GEngine->CreateNewWorldContext(EWorldType::Game); Context.SetCurrentWorld(World);
            UGameInstance* Instance = NewObject<UGameInstance>(GEngine);
            World->SetGameInstance(Instance); Context.OwningGameInstance = Instance;
            FURL URL; URL.AddOption(TEXT("game=/Script/Engine.GameModeBase")); World->SetGameMode(URL);
            Board = World->SpawnActor<ABoardManager>();
            Board->TileClass = ABoardTile::StaticClass(); Board->bAutoCalculateSpacing = false;
            Board->HorizontalSpacing = 200.f; Board->VerticalSpacing = 173.2f;
            // BeginPlay만 수동 호출하면 bActorInitialized가 설정되지 않아 EndPlay 검증이 무효가 된다.
            // 엔진의 정식 초기화/플레이 순서를 사용하고 게임 진행은 빈 GameModeBase로 격리한다.
            World->InitializeActorsForPlay(URL); World->BeginPlay();
            Table = NewObject<UDataTable>(World); Table->RowStruct = FUnitDefinition::StaticStruct();
        }
        ~FFixture()
        {
            World->BeginTearingDown(); World->EndPlay(EEndPlayReason::EndPlayInEditor);
            GEngine->DestroyWorldContext(World); World->DestroyWorld(false);
            GFrameCounter = SavedFrame;
        }
        ABattleUnitBase* Spawn(EBattleTeam Team, ABoardTile* Tile, float Damage = 10.f,
            TSubclassOf<UUnitSkillBase> Skill = nullptr, float MaxHealth = 1000.f)
        {
            FUnitDefinition Data; Data.BaseStats.MaxHealth = MaxHealth; Data.BaseStats.AttackDamage = Damage;
            Data.BaseStats.CriticalChance = 0.f; Data.BaseStats.AttackRange = 1; Data.BaseStats.MovementSpeed = 300.f;
            Data.BasicAttack.bUseAnimNotify = false; Data.BasicAttack.AnimationSecondsAtSpeedOne = 0.2f;
            if (Skill)
            {
                Data.SkillClasses.Add(Skill);
                Data.BaseStats.MaxMana = 80.f;
                Data.BaseStats.CriticalChance = 1.f;
            }
            const FName Name(*FString::Printf(TEXT("Unit%d"), ++Sequence)); Table->AddRow(Name, Data);
            FDataTableRowHandle Handle; Handle.DataTable = Table; Handle.RowName = Name;
            ABattleUnitBase* Unit = World->SpawnActor<ABattleUnitBase>();
            FString Error;
            if (!Unit->InitializeUnit(Handle, Team, 1, Error) || !Unit->PlaceOnTile(Tile)) return nullptr;
            // 기존 이동/피해 검사는 즉시 착지 모드를 유지하고, 새 사라짐 검사는 시간을 명시한다.
            for (UUnitSkillBase* Equipped : Unit->GetEquippedSkills())
                if (auto* Ambush = Cast<URaiderAmbushSkill>(Equipped)) Ambush->VanishSeconds = 0.f;
            return Unit;
        }
        ABoardTile* Reservation(ABattleUnitBase* Unit) const
        {
            for (ABoardTile* Tile : Board->Tiles) if (IsValid(Tile) && Tile->ReservedUnit == Unit) return Tile;
            return nullptr;
        }
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FUnitTauntTest, "ProjectA.Unit.Taunt.TargetLifecycle",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FUnitTauntTest::RunTest(const FString& Parameters)
{
    using namespace BoardMovementTests;
    FFixture F;
    F.Board->GetTile(2, 2)->TeamType = EBoardTileTeam::Enemy;
    F.Board->GetTile(2, 1)->TeamType = EBoardTileTeam::Player;
    F.Board->GetTile(5, 4)->TeamType = EBoardTileTeam::Player;
    auto* Victim = F.Spawn(EBattleTeam::Enemy, F.Board->GetTile(2, 2));
    auto* Near = F.Spawn(EBattleTeam::Player, F.Board->GetTile(2, 1));
    auto* Knight = F.Spawn(EBattleTeam::Player, F.Board->GetTile(5, 4));
    if (!Victim || !Near || !Knight) return false;
    for (auto* Unit : {Victim, Near, Knight}) Unit->StartCombat();
    Victim->CurrentTarget = Near;
    TestFalse(TEXT("Friendly taunt rejected"), Victim->ApplyTaunt(Victim, 3.f));
    TestFalse(TEXT("Zero duration rejected"), Victim->ApplyTaunt(Knight, 0.f));
    TestTrue(TEXT("Enemy taunt accepted"), Victim->ApplyTaunt(Knight, 3.f));
    TestTrue(TEXT("Taunt immediately overrides a nearer enemy"), Victim->CurrentTarget == Knight);
    Victim->Tick(0.01f);
    TestTrue(TEXT("Normal path comparison cannot overwrite taunt"), Victim->CurrentTarget == Knight);
    TestTrue(TEXT("Taunted enemy moves toward caster"), F.Reservation(Victim) != nullptr);
    Victim->ApplyTaunt(Near, 1.f);
    TestTrue(TEXT("Latest taunt replaces source and releases previous move reservation"),
        Victim->GetTauntSource() == Near && !F.Reservation(Victim));
    Victim->Tick(1.1f);
    TestNull(TEXT("Taunt expires"), Victim->GetTauntSource());
    TestTrue(TEXT("Expiry selects a nearby enemy rather than restoring old source"), Victim->CurrentTarget == Near);
    Victim->ApplyTaunt(Knight, 3.f);
    FUnitDamageRequest Kill; Kill.RawDamage = 100000.f; Kill.Type = EUnitDamageType::TrueDamage;
    Knight->ReceiveDamage(Kill);
    Victim->Tick(0.01f);
    TestNull(TEXT("Dead taunter is immediately invalid"), Victim->GetTauntSource());
    TestTrue(TEXT("Surviving enemy becomes target after taunter dies"), Victim->CurrentTarget == Near);
    Victim->ApplyTaunt(Near, 3.f);
    Victim->StopCombat();
    TestNull(TEXT("Combat stop clears taunt"), Victim->GetTauntSource());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FJudgmentShieldTest, "ProjectA.Unit.DirectionalMelee.JudgmentShield",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FJudgmentShieldTest::RunTest(const FString& Parameters)
{
    using namespace BoardMovementTests;
    for (const int32 Stars : {1, 2})
    {
    FFixture F;
    ABoardTile* Origin = F.Board->GetTile(2, 2);
    ABoardTile* Front = F.Board->GetTileByHex(Origin->HexQ + 1, Origin->HexR);
    Origin->TeamType = EBoardTileTeam::Player; Front->TeamType = EBoardTileTeam::Enemy;
    auto* Caster = F.Spawn(EBattleTeam::Player, Origin, 100.f, UDarkKnightJudgmentSkill::StaticClass());
    auto* Enemy = F.Spawn(EBattleTeam::Enemy, Front);
    if (!Caster || !Enemy) return false;
    Caster->SetStarLevel(Stars);
    Caster->StartCombat(); Enemy->StartCombat();
    Caster->FinalStats.AbilityPower = 175.f;
    auto* Skill = CastChecked<UDarkKnightJudgmentSkill>(Caster->GetEquippedSkills()[0]);
    Skill->OneStarShieldAt100AP = 300.f; Skill->TwoStarShieldAt100AP = 500.f; Skill->ShieldSeconds = 2.f;
    const float ExpectedShield = Stars == 2 ? 875.f : 525.f;
    Skill->ShieldPresentation.Glow.Strength = 1.f;
    Caster->CurrentTarget = Enemy; Caster->GainMana(80.f);
    if (!TestTrue(TEXT("Judgment begins"), Caster->TryCastSkill())) return false;
    TestEqual(TEXT("Shield uses current AP and per-star BP coefficient"), Caster->CurrentShield, ExpectedShield);
    FUnitDamageRequest Kill; Kill.RawDamage = 100000.f; Enemy->ReceiveDamage(Kill);
    Caster->CommitSkillEffect(Caster->ActiveActionId); Caster->FinishAction(Caster->ActiveActionId);
    TestEqual(TEXT("Shield remains even when strike has no surviving victims"), Caster->CurrentShield, ExpectedShield);
    TestEqual(TEXT("Shield visual survives end of cast"), Caster->SkillPresentation->GetActiveStateVisualCount(), 1);
    Caster->Tick(2.01f);
    TestEqual(TEXT("Shield expires at configured duration"), Caster->CurrentShield, 0.f);
    TestEqual(TEXT("Shield visual clears with shield"), Caster->SkillPresentation->GetActiveStateVisualCount(), 0);
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDirectionalMeleeSkillTest, "ProjectA.Unit.DirectionalMelee.LockedCastTiles",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FDirectionalMeleeSkillTest::RunTest(const FString& Parameters)
{
    using namespace BoardMovementTests;
    for (int32 Pattern = 0; Pattern < 3; ++Pattern)
    {
        const bool bSpear = Pattern == 1;
        const bool bDarkKnight = Pattern == 2;
        FFixture F;
        ABoardTile* Origin = F.Board->GetTile(2, 2);
        if (!TestNotNull(TEXT("Interior tile exists"), Origin)) return false;
        const int32 Q = Origin->HexQ;
        const int32 R = Origin->HexR;
        ABoardTile* Front = F.Board->GetTileByHex(Q + 1, R);
        ABoardTile* Left = F.Board->GetTileByHex(Q + 1, R - 1);
        ABoardTile* Right = F.Board->GetTileByHex(Q, R + 1);
        ABoardTile* Behind = F.Board->GetTileByHex(Q + 2, R);
        if (!Front || !Left || !Right || !Behind) { AddError(TEXT("Expected a complete test pattern")); return false; }
        Origin->TeamType = EBoardTileTeam::Player;
        for (ABoardTile* Tile : {Front, Left, Right, Behind}) Tile->TeamType = EBoardTileTeam::Enemy;
        UClass* Skill = bSpear ? USpearmanPiercingThrustSkill::StaticClass() : UBarbarianGroundSlamSkill::StaticClass();
        if (bDarkKnight) Skill = UDarkKnightJudgmentSkill::StaticClass();
        ABattleUnitBase* Caster = F.Spawn(EBattleTeam::Player, Origin, 100.f, Skill);
        ABattleUnitBase* FrontUnit = F.Spawn(EBattleTeam::Enemy, Front);
        ABattleUnitBase* LeftUnit = F.Spawn(EBattleTeam::Enemy, Left);
        ABattleUnitBase* RightUnit = F.Spawn(EBattleTeam::Enemy, Right);
        ABattleUnitBase* BackUnit = F.Spawn(EBattleTeam::Enemy, Behind);
        if (!Caster || !FrontUnit || !LeftUnit || !RightUnit || !BackUnit) { AddError(TEXT("Could not deploy test units")); return false; }
        RightUnit->CombatPolicy.StunDurationMultiplier = 0.5f;
        for (ABattleUnitBase* Unit : {Caster, FrontUnit, LeftUnit, RightUnit, BackUnit}) Unit->StartCombat();

        Caster->CurrentTarget = FrontUnit;
        Caster->GainMana(80.f);
        if (bSpear || bDarkKnight) Caster->GetEquippedSkills()[0]->Presentation.State.Glow.Strength = 1.f;
        int32 JudgmentImpacts=0,JudgmentSounds=0,JudgmentFatalImpacts=0;
        if(bDarkKnight)
        {
            auto* ImpactSound=NewObject<USoundWave>(F.World);
            Caster->GetEquippedSkills()[0]->Presentation.Impact.Sound=ImpactSound;
            for(auto* Victim:{FrontUnit,LeftUnit,RightUnit,BackUnit})
                Victim->SkillPresentation->OnCueRequested.AddLambda([&,Victim,ImpactSound](const FSkillPresentationCue& Cue,const FVector&,bool bSound)
                {if(Cue.Sound==ImpactSound){++JudgmentImpacts;if(bSound)++JudgmentSounds;if(!Victim->IsAlive())++JudgmentFatalImpacts;}});
        }
        if (!TestTrue(TEXT("Adjacent primary target starts cast"), Caster->TryCastSkill())) return false;
        if (bSpear) TestEqual(TEXT("Spear cast starts one glow state"), Caster->SkillPresentation->GetActiveStateVisualCount(), 1);
        if (bDarkKnight) TestEqual(TEXT("Judgment cast starts one weapon glow"), Caster->SkillPresentation->GetActiveStateVisualCount(), 1);
        const int32 ActionId = Caster->ActiveActionId;
        Caster->CurrentTarget = LeftUnit;
        TestTrue(TEXT("Cast resolves the original tiles despite retargeting"), Caster->CommitSkillEffect(ActionId));
        if (bSpear) TestEqual(TEXT("Spear hit attempt clears glow before recovery ends"), Caster->SkillPresentation->GetActiveStateVisualCount(), 0);
        if (bDarkKnight) TestEqual(TEXT("Judgment hit clears weapon glow before recovery ends"), Caster->SkillPresentation->GetActiveStateVisualCount(), 0);
        TestFalse(TEXT("Duplicate impact is rejected"), Caster->CommitSkillEffect(ActionId));
        Caster->FinishAction(ActionId);
        TestEqual(TEXT("Primary tile takes primary skill damage without a crit"), FrontUnit->CurrentHP,
            bDarkKnight ? 880.f : (bSpear ? 780.f : 750.f));
        const float FlankHP = bDarkKnight ? 880.f : (bSpear ? 1000.f : 920.f);
        TestEqual(TEXT("Left flank"), LeftUnit->CurrentHP, FlankHP);
        TestEqual(TEXT("Right flank"), RightUnit->CurrentHP, FlankHP);
        TestEqual(TEXT("Behind primary tile"), BackUnit->CurrentHP, bSpear ? 860.f : 1000.f);
        if (bDarkKnight)
        {
            TestEqual(TEXT("Judgment grants AP shield at cast start"), Caster->CurrentShield,
                Caster->FinalStats.AbilityPower * 2.f);
            TestTrue(TEXT("All surviving judgment victims are taunted, outside tile is not"),
                FrontUnit->GetTauntSource() == Caster && LeftUnit->GetTauntSource() == Caster
                && RightUnit->GetTauntSource() == Caster && !BackUnit->GetTauntSource());
            TestEqual(TEXT("Each judgment victim gets exactly one impact, duplicate notify ignored"),JudgmentImpacts,3);
            TestEqual(TEXT("Judgment impact sound plays once for three victims"),JudgmentSounds,1);
            TestTrue(TEXT("Judgment stuns only its three occupied tiles"),
                FrontUnit->IsStunned() && LeftUnit->IsStunned() && RightUnit->IsStunned() && !BackUnit->IsStunned());
            RightUnit->Tick(0.75f);
            FrontUnit->Tick(0.75f);
            TestFalse(TEXT("Resistant enemy recovers after 0.75 seconds"), RightUnit->IsStunned());
            TestTrue(TEXT("Normal enemy stays stunned"), FrontUnit->IsStunned());
            // 처치 타격에도 연출은 남기고, 시전 취소에는 잘못된 적중 연출이 없어야 한다.
            FrontUnit->CurrentHP=1.f;Caster->CurrentTarget=FrontUnit;Caster->GainMana(80.f);
            TestTrue(TEXT("Judgment can begin lethal cast"),Caster->TryCastSkill());
            TestTrue(TEXT("Judgment lethal hit commits"),Caster->CommitSkillEffect(Caster->ActiveActionId));
            TestEqual(TEXT("Lethal judgment still presents all three impacts"),JudgmentImpacts,6);
            TestEqual(TEXT("Killed victim receives impact presentation"),JudgmentFatalImpacts,1);
            TestEqual(TEXT("One sound per judgment action"),JudgmentSounds,2);
            Caster->FinishAction(Caster->ActiveActionId);
            Caster->CurrentTarget=LeftUnit;Caster->GainMana(80.f);
            TestTrue(TEXT("Judgment starts before interruption"),Caster->TryCastSkill());
            const int32 InterruptedAction=Caster->ActiveActionId;
            FUnitStatModifier Interrupted;Interrupted.bStun=true;Caster->AddModifier(TEXT("InterruptJudgment"),Interrupted,2.f);
            TestEqual(TEXT("Interrupted judgment clears casting glow"),Caster->SkillPresentation->GetActiveStateVisualCount(),0);
            TestFalse(TEXT("Interrupted notify cannot hit"),Caster->CommitSkillEffect(InterruptedAction));
            TestEqual(TEXT("Interruption emits no extra impacts"),JudgmentImpacts,6);
            Caster->RemoveEffect(TEXT("InterruptJudgment"));Caster->CurrentTarget=LeftUnit;Caster->GainMana(80.f);
            TestTrue(TEXT("Judgment starts before combat stop"),Caster->TryCastSkill());
            TestEqual(TEXT("Judgment glow active before stop"),Caster->SkillPresentation->GetActiveStateVisualCount(),1);
            Caster->StopCombat();
            TestEqual(TEXT("Combat stop clears judgment glow"),Caster->SkillPresentation->GetActiveStateVisualCount(),0);
        }

        if (bSpear)
        {
            Caster->CurrentTarget = FrontUnit;
            Caster->GainMana(80.f);
            if (!TestTrue(TEXT("Repeat cast starts while front is occupied"), Caster->TryCastSkill())) return false;
            FUnitDamageRequest Fatal;
            Fatal.RawDamage = 10000.f;
            Fatal.Type = EUnitDamageType::TrueDamage;
            TestTrue(TEXT("Front tile empties before impact"), FrontUnit->ReceiveDamage(Fatal).bKilled);
            TestTrue(TEXT("Empty front does not cancel back tile impact"), Caster->CommitSkillEffect(Caster->ActiveActionId));
            TestEqual(TEXT("Back enemy takes another thrust"), BackUnit->CurrentHP, 720.f);
            Caster->FinishAction(Caster->ActiveActionId);
            Caster->CurrentTarget = LeftUnit;
            Caster->GainMana(80.f);
            TestTrue(TEXT("Spear starts cast before combat stop"), Caster->TryCastSkill());
            TestEqual(TEXT("Spear has a new casting visual"), Caster->SkillPresentation->GetActiveStateVisualCount(), 1);
            Caster->StopCombat();
            TestEqual(TEXT("Combat stop clears spear casting glow"), Caster->SkillPresentation->GetActiveStateVisualCount(), 0);
        }
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAssassinShadowStrikeTest, "ProjectA.Unit.AssassinShadowStrike.StealthAndLanding",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FAssassinShadowStrikeTest::RunTest(const FString& Parameters)
{
    using namespace BoardMovementTests;
    FFixture F;
    ABoardTile* Start = F.Board->GetTile(0, 0);
    ABoardTile* NearTile = F.Board->GetTile(0, 1);
    NearTile->TeamType = EBoardTileTeam::Enemy;
    ABattleUnitBase* Assassin = F.Spawn(EBattleTeam::Player, Start, 80.f, UAssassinShadowStrikeSkill::StaticClass());
    ABattleUnitBase* Near = F.Spawn(EBattleTeam::Enemy, NearTile);
    ABattleUnitBase* Far = F.Spawn(EBattleTeam::Enemy, F.Board->GetTile(5, 4));
    if (!Assassin || !Near || !Far) { AddError(TEXT("Could not deploy shadow strike test units")); return false; }
    for (ABattleUnitBase* Unit : {Assassin, Near, Far}) Unit->StartCombat();
    Near->CurrentTarget = Assassin;
    if (!TestTrue(TEXT("Existing swing starts before stealth"), Near->TryBasicAttack())) return false;
    Assassin->GainMana(Assassin->FinalStats.MaxMana);
    if (!TestTrue(TEXT("Assassin begins a cast"), Assassin->TryCastSkill())) return false;
    TestTrue(TEXT("Cannot select the stealthed unit for a new swing"),
        Assassin->IsCombatStealthed() && !Near->IsEnemyAttackTarget(Assassin));
    TestTrue(TEXT("An already started attack can still hit"), Near->CommitAttackHit(Near->ActiveActionId));
    TestEqual(TEXT("Stealth does not reduce damage"), Assassin->CurrentHP, 990.f);
    Assassin->Tick(0.24f);
    TestTrue(TEXT("Stealth and starting tile persist before cast completes"),
        Assassin->IsCombatStealthed() && Assassin->CurrentTile == Start);
    Assassin->Tick(0.02f);
    TestFalse(TEXT("Stealth ends on impact"), Assassin->IsCombatStealthed());
    TestEqual(TEXT("Only the farthest target takes 150 percent AD"), Far->CurrentHP, 880.f);
    TestEqual(TEXT("Nearer target is untouched"), Near->CurrentHP, 1000.f);
    TestTrue(TEXT("Assassin occupies a neighboring tile and targets its victim"),
        Assassin->CurrentTarget == Far && ABattleUnitBase::HexDistance(Assassin->CurrentTile, Far->CurrentTile) == 1);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FElementalistMeteorTest, "ProjectA.Unit.Elementalist.FormManaAndMeteor",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FElementalistMeteorTest::RunTest(const FString& Parameters)
{
    using namespace BoardMovementTests;
    for (const bool bThreeStage : {false, true})
    {
    FFixture F;
    ABattleUnitBase* Caster = F.Spawn(EBattleTeam::Player, F.Board->GetTile(0, 0), 20.f, UElementalistSkill::StaticClass());
    ABattleUnitBase* FrostTarget = F.Spawn(EBattleTeam::Enemy, F.Board->GetTile(3, 0));
    ABattleUnitBase* Center = F.Spawn(EBattleTeam::Enemy, F.Board->GetTile(5, 2));
    ABattleUnitBase* Inner = F.Spawn(EBattleTeam::Enemy, F.Board->GetTile(5, 3));
    ABattleUnitBase* Outer = F.Spawn(EBattleTeam::Enemy, F.Board->GetTile(5, 4));
    if (!Caster || !FrostTarget || !Center || !Inner || !Outer) { AddError(TEXT("Could not deploy meteor test units")); return false; }
    auto* Skill = Cast<UElementalistSkill>(Caster->GetEquippedSkills()[0]);
    if (!TestNotNull(TEXT("Elementalist skill"), Skill)) return false;
    TestEqual(TEXT("Default Frost max mana"), Caster->FinalStats.MaxMana, 45.f);
    Caster->SetStarLevel(2);
    FUnitStatModifier AP;
    AP.AbilityPower = 100.f;
    Caster->ApplyUpgrade(TEXT("AP"), AP);
    for (ABattleUnitBase* Unit : {Caster, FrostTarget, Center, Inner, Outer}) Unit->StartCombat();
    Caster->CurrentTarget = FrostTarget;
    Caster->GainMana(45.f);
    if (!TestTrue(TEXT("Each combat begins with ice lance"), Caster->TryCastSkill())) return false;
    const int32 FrostCast = Caster->ActiveActionId;
    TestEqual(TEXT("Starting ice lance raises the next mana threshold"), Caster->FinalStats.MaxMana, 100.f);
    TestTrue(TEXT("The first cast still releases ice lance"), Caster->CommitSkillEffect(FrostCast));
    Caster->FinishAction(FrostCast);
    // 긴 캐스팅 중에도 유성 예약은 시전 시작부터 1.5초여야 한다.
    Skill->bUseSeparateCastTiming = Skill->bUseSeparateCastMontages = bThreeStage;
    Skill->WindupSeconds = 0.2f; Skill->CastingSeconds = 2.f; Skill->RecoverySeconds = 0.2f;
    Caster->CurrentTarget = Center;
    Caster->GainMana(100.f);
    if (!TestTrue(TEXT("Begins meteor in combat"), Caster->TryCastSkill())) return false;
    TestEqual(TEXT("Starting meteor restores the ice lance threshold"), Caster->FinalStats.MaxMana, 45.f);
    if (bThreeStage)
        TestFalse(TEXT("Animation commit still respects cast stages"), Caster->CommitSkillEffect(Caster->ActiveActionId));
    else
    {
        TestTrue(TEXT("Animation commit acknowledges the already queued meteor"), Caster->CommitSkillEffect(Caster->ActiveActionId));
        TestFalse(TEXT("Repeated commit cannot queue a second meteor"), Caster->CommitSkillEffect(Caster->ActiveActionId));
    }
    Caster->Tick(0.8f);
    TestTrue(TEXT("Animation duration is independent of meteor delay"),
        bThreeStage ? Caster->ActionState == EUnitActionState::Casting : Caster->ActionState != EUnitActionState::Casting);
    TestEqual(TEXT("No early meteor damage"), Center->CurrentHP, 1000.f);

    FUnitDamageRequest Fatal;
    Fatal.RawDamage = 10000.f;
    Fatal.Type = EUnitDamageType::TrueDamage;
    TestTrue(TEXT("Caster dies with a pending meteor"), Caster->ReceiveDamage(Fatal).bKilled);
    Caster->Tick(0.6f);
    TestEqual(TEXT("Meteor still waits for the full delay"), Center->CurrentHP, 1000.f);
    Caster->Tick(0.1f);
    TestEqual(TEXT("The current target wins the tie and takes full 450 percent AP"), Center->CurrentHP, 550.f);
    TestEqual(TEXT("Distance one takes 65 percent"), Inner->CurrentHP, 707.5f);
    TestEqual(TEXT("Distance two takes 40 percent"), Outer->CurrentHP, 820.f);
    TestTrue(TEXT("Round reset starts the spell sequence with frost"), Caster->ResetForRound() && Skill->GetForm() == EElementalForm::Frost);
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FElementalistPresentationTest, "ProjectA.Unit.Elementalist.FormPresentationSnapshots",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FElementalistPresentationTest::RunTest(const FString& Parameters)
{
    using namespace BoardMovementTests;
    FFixture F;
    auto* Caster = F.Spawn(EBattleTeam::Player, F.Board->GetTile(0, 0), 10.f, UElementalistSkill::StaticClass());
    auto* FrostTarget = F.Spawn(EBattleTeam::Enemy, F.Board->GetTile(3, 0));
    auto* Center = F.Spawn(EBattleTeam::Enemy, F.Board->GetTile(5, 2));
    auto* Inner = F.Spawn(EBattleTeam::Enemy, F.Board->GetTile(5, 3));
    auto* Outer = F.Spawn(EBattleTeam::Enemy, F.Board->GetTile(5, 4));
    if (!Caster || !FrostTarget || !Center || !Inner || !Outer) return false;
    FUnitStatModifier AP; AP.AbilityPower = 100.f;
    Caster->ApplyUpgrade(TEXT("PresentationTestAP"), AP);
    auto* Skill = CastChecked<UElementalistSkill>(Caster->GetEquippedSkills()[0]);
    TestFalse(TEXT("Existing assets retain common presentation by default"), Skill->bUseFormPresentation);
    Skill->bUseFormPresentation = true;
    Skill->FrostProjectileSpeed = 300.f;
    USoundBase* FrostStart = NewObject<USoundWave>(F.World);
    USoundBase* FrostRelease = NewObject<USoundWave>(F.World);
    USoundBase* FrostHit = NewObject<USoundWave>(F.World);
    USoundBase* FireStart = NewObject<USoundWave>(F.World);
    USoundBase* FireRelease = NewObject<USoundWave>(F.World);
    USoundBase* FirePreview = NewObject<USoundWave>(F.World);
    USoundBase* FireArea = NewObject<USoundWave>(F.World);
    USoundBase* FireHit = NewObject<USoundWave>(F.World);
    UNiagaraSystem* MeteorVisual = NewObject<UNiagaraSystem>(F.World);
    Skill->FrostPresentation.CastStart.Sound = FrostStart;
    Skill->FrostPresentation.Release.Sound = FrostRelease;
    Skill->FrostPresentation.Impact.Sound = FrostHit;
    Skill->FrostPresentation.State.Glow.Strength = 1.f;
    Skill->FirePresentation.CastStart.Sound = FireStart;
    Skill->FirePresentation.Release.Sound = FireRelease;
    Skill->FirePresentation.AreaPreview.Sound = FirePreview;
    Skill->FirePresentation.AreaImpact.Sound = FireArea;
    Skill->FirePresentation.AreaImpact.Effect = MeteorVisual;
    Skill->FirePresentation.Impact.Sound = FireHit;
    int32 FrostStarts = 0, FrostReleases = 0, FrostHits = 0;
    int32 FireStarts = 0, FireReleases = 0, PreviewSounds = 0, AreaSounds = 0, FireHits = 0, FireHitSounds = 0;
    int32 MeteorVisualStarts = 0, PreviewRequests = 0;
    FVector AreaPosition = FVector::ZeroVector;
    Caster->SkillPresentation->OnCueRequested.AddLambda([&](const FSkillPresentationCue& Cue, const FVector& Position, bool bSound)
    {
        if (Cue.Sound == FrostStart) ++FrostStarts;
        if (Cue.Sound == FrostRelease) ++FrostReleases;
        if (Cue.Sound == FireStart) ++FireStarts;
        if (Cue.Sound == FireRelease) ++FireReleases;
        if (Cue.Sound == FirePreview)
        {
            ++PreviewRequests;
            if (bSound) ++PreviewSounds;
            TestTrue(TEXT("Single warning ring uses chosen center"), Position.Equals(Center->CurrentTile->GetSurfaceLocation()));
        }
        if (Cue.Sound == FireArea && bSound) { ++AreaSounds; AreaPosition = Position; }
        if (Cue.Effect == MeteorVisual)
        {
            ++MeteorVisualStarts;
            TestFalse(TEXT("Early meteor visual is silent"), bSound);
            TestTrue(TEXT("Early meteor visual uses selected center"), Position.Equals(Center->CurrentTile->GetSurfaceLocation()));
        }
    });
    FrostTarget->SkillPresentation->OnCueRequested.AddLambda([&](const FSkillPresentationCue& Cue, const FVector&, bool)
    { if (Cue.Sound == FrostHit) ++FrostHits; });
    for (auto* Unit : {Center, Inner, Outer})
        Unit->SkillPresentation->OnCueRequested.AddLambda([&](const FSkillPresentationCue& Cue, const FVector&, bool bSound)
        { if (Cue.Sound == FireHit) { ++FireHits; if (bSound) ++FireHitSounds; } });
    for (auto* Unit : {Caster, FrostTarget, Center, Inner, Outer}) Unit->StartCombat();
    Caster->CurrentTarget = FrostTarget; Caster->GainMana(45.f);
    if (!TestTrue(TEXT("Frost cast starts"), Caster->TryCastSkill())) return false;
    const int32 FrostId = Caster->ActiveActionId;
    TestTrue(TEXT("Frost releases"), Caster->CommitSkillEffect(FrostId)); Caster->FinishAction(FrostId);
    Caster->CurrentTarget = Center; Caster->GainMana(100.f);
    if (!TestTrue(TEXT("Fire cast starts while frost is flying"), Caster->TryCastSkill())) return false;
    const int32 FireId = Caster->ActiveActionId;
    TestEqual(TEXT("Integrated meteor visual starts immediately once"), MeteorVisualStarts, 1);
    TestEqual(TEXT("Impact sound waits for damage delay"), AreaSounds, 0);
    TestEqual(TEXT("Starting visual does not deal early damage"), Center->CurrentHP, 1000.f);
    Caster->CommitSkillEffect(FireId); Caster->FinishAction(FireId);
    TestEqual(TEXT("Frost cast cue distinct"), FrostStarts, 1);
    TestEqual(TEXT("Frost release cue distinct"), FrostReleases, 1);
    TestEqual(TEXT("Fire cast cue distinct"), FireStarts, 1);
    TestEqual(TEXT("Fire release cue distinct"), FireReleases, 1);
    TestEqual(TEXT("Telegraph has one sound across all tiles"), PreviewSounds, 1);
    TestEqual(TEXT("Meteor creates one warning for entire area"), PreviewRequests, 1);
    // 다음 주문과 BP 기본값이 바뀌어도 이미 진행 중인 두 주문의 연출은 보존한다.
    Skill->FrostPresentation.Impact.Sound = nullptr;
    Skill->FirePresentation.AreaImpact.Sound = nullptr;
    Skill->FirePresentation.Impact.Sound = nullptr;
    Caster->CurrentTarget = FrostTarget; Caster->GainMana(45.f);
    TestTrue(TEXT("Next frost cast starts before meteor lands"), Caster->TryCastSkill());
    FUnitDamageRequest Fatal; Fatal.RawDamage = 100000.f; Fatal.Type = EUnitDamageType::TrueDamage;
    Caster->ReceiveDamage(Fatal);
    Caster->Tick(1.5f);
    TestEqual(TEXT("Reserved fire impact survives next form and owner death"), AreaSounds, 1);
    TestEqual(TEXT("Impact does not restart the integrated visual"), MeteorVisualStarts, 1);
    TestTrue(TEXT("Meteor visual is centered on selected target tile"), AreaPosition.Equals(Center->CurrentTile->GetSurfaceLocation()));
    TestEqual(TEXT("Each affected target receives its fire cue"), FireHits, 3);
    TestEqual(TEXT("Area sound suppresses per-target explosion sounds"), FireHitSounds, 0);
    Caster->Tick(1.f);
    TestEqual(TEXT("Earlier frost projectile retains original frost cue"), FrostHits, 1);
    TestEqual(TEXT("Frost slow keeps its own visual state"), FrostTarget->SkillPresentation->GetActiveStateVisualCount(), 1);
    FrostTarget->Tick(3.1f);
    TestEqual(TEXT("Slow expiry clears visual after caster death"), FrostTarget->SkillPresentation->GetActiveStateVisualCount(), 0);
    Caster->StopCombat();
    TestTrue(TEXT("Combat cleanup removes action presentation snapshots"),
        &Skill->GetActionPresentation(FrostId) == &Skill->Presentation);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBlackfeatherArrowRainTest, "ProjectA.Unit.BlackfeatherArrowRain.FixedTileImpact",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FBlackfeatherArrowRainTest::RunTest(const FString& Parameters)
{
    using namespace BoardMovementTests;
    FFixture F;
    ABattleUnitBase* Archer = F.Spawn(EBattleTeam::Player, F.Board->GetTile(0, 0), 65.f,
        UBlackfeatherArrowRainSkill::StaticClass());
    ABattleUnitBase* Lone = F.Spawn(EBattleTeam::Enemy, F.Board->GetTile(4, 0));
    ABattleUnitBase* Cluster = F.Spawn(EBattleTeam::Enemy, F.Board->GetTile(5, 3));
    ABattleUnitBase* Escapes = F.Spawn(EBattleTeam::Enemy, F.Board->GetTile(5, 4));
    if (!Archer || !Lone || !Cluster || !Escapes) { AddError(TEXT("Could not deploy arrow rain test units")); return false; }
    FUnitStatModifier Armor;
    Armor.Armor = 100.f;
    Cluster->ApplyUpgrade(TEXT("Armor"), Armor);
    for (ABattleUnitBase* Unit : {Archer, Lone, Cluster, Escapes}) Unit->StartCombat();
    Archer->CurrentTarget = Lone;
    Archer->GainMana(80.f);
    if (!TestTrue(TEXT("Can cast across the board"), Archer->TryCastSkill())) return false;
    const int32 CastId = Archer->ActiveActionId;
    TestTrue(TEXT("Arrow rain is launched"), Archer->CommitSkillEffect(CastId));
    Archer->FinishAction(CastId);
    TestEqual(TEXT("Target HP stays unchanged at launch"), Cluster->CurrentHP, 1000.f);

    Escapes->StopCombat();
    if (!TestTrue(TEXT("Second enemy changes its occupied tile before impact"),
        Escapes->ResetForRound() && Escapes->PlaceOnTile(F.Board->GetTile(3, 0)))) return false;
    Escapes->StartCombat();

    FUnitDamageRequest Fatal;
    Fatal.RawDamage = 10000.f;
    Fatal.Type = EUnitDamageType::TrueDamage;
    TestTrue(TEXT("Archer dies after launch"), Archer->ReceiveDamage(Fatal).bKilled);
    Archer->Tick(0.25f);
    TestEqual(TEXT("Halfway to impact still does no damage"), Cluster->CurrentHP, 1000.f);
    Archer->Tick(0.25f);
    TestTrue(TEXT("Highest count fixed region hits once after archer dies with armor reduction already active"),
        FMath::IsNearlyEqual(Cluster->CurrentHP, 1000.f - 117.f / 1.7f, 0.001f));
    TestEqual(TEXT("Armor reduced to 70"), Cluster->FinalStats.Armor, 70.f);
    TestEqual(TEXT("Lone basic attack target loses to the larger cluster"), Lone->CurrentHP, 1000.f);
    TestEqual(TEXT("Enemy that left the impact region is unharmed"), Escapes->CurrentHP, 1000.f);
    Archer->Tick(0.5f);
    TestTrue(TEXT("Impact does not repeat"),
        FMath::IsNearlyEqual(Cluster->CurrentHP, 1000.f - 117.f / 1.7f, 0.001f));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAmbushVanishTimingTest, "ProjectA.Unit.AmbushVanish.DepartureArrivalAndHit",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FAmbushVanishTimingTest::RunTest(const FString& Parameters)
{
    using namespace BoardMovementTests;
    for (bool bShadow : {false, true})
    for (bool bStationary : {false, true})
    {
        FFixture F;
        ABoardTile* Start = F.Board->GetTile(0, 0);
        ABoardTile* TargetTile = F.Board->GetTile(bStationary ? 0 : 5, 1);
        TargetTile->TeamType = EBoardTileTeam::Enemy;
        ABattleUnitBase* Unit = F.Spawn(EBattleTeam::Player, Start, 60.f,
            bShadow ? UAssassinShadowStrikeSkill::StaticClass() : URaiderAmbushSkill::StaticClass());
        ABattleUnitBase* Target = F.Spawn(EBattleTeam::Enemy, TargetTile);
        if (!Unit || !Target) return false;
        auto* Skill = CastChecked<URaiderAmbushSkill>(Unit->GetEquippedSkills()[0]);
        Skill->VanishSeconds = 0.25f; Skill->ArrivalAttackSeconds = 0.2f;
        USoundWave* StartSound = NewObject<USoundWave>(F.World);
        USoundWave* EndSound = NewObject<USoundWave>(F.World);
        Skill->Presentation.MoveStart.Sound = StartSound; Skill->Presentation.MoveEnd.Sound = EndSound;
        Skill->Presentation.MoveStart.Volume = Skill->Presentation.MoveEnd.Volume = 0.f;
        int32 Starts = 0, Ends = 0;
        Unit->SkillPresentation->OnCueRequested.AddLambda([&](const FSkillPresentationCue& Cue, const FVector&, bool)
        { Starts += Cue.Sound == StartSound ? 1 : 0; Ends += Cue.Sound == EndSound ? 1 : 0; });
        Unit->StartCombat(); Target->StartCombat(); Unit->CurrentTarget = Target;
        Unit->OffHand->SetHiddenInGame(true);
        Unit->GainMana(80.f);
        if (!TestTrue(TEXT("Ambush begins"), Unit->TryCastSkill())) return false;
        const int32 Id = Unit->ActiveActionId;
        if (!TestTrue(TEXT("Departure commits"), Unit->CommitSkillEffect(Id))) return false;
        TestEqual(TEXT("Only departure cue plays at disappearance"), Starts, 1);
        TestEqual(TEXT("Arrival cue waits"), Ends, 0);
        TestTrue(TEXT("Body, weapon and health bar disappear"), Unit->Body->bHiddenInGame && Unit->MainHand->bHiddenInGame && Unit->StatusWidget->bHiddenInGame);
        TestTrue(TEXT("Cannot acquire the disappeared unit"), Unit->IsCombatStealthed() && !Target->IsEnemyAttackTarget(Unit));
        TestFalse(TEXT("Early finish cannot skip disappearance"), Unit->FinishAction(Id));
        Unit->Tick(0.1f);
        TestTrue(TEXT("Original tile is retained until arrival"), Unit->CurrentTile == Start);
        TestEqual(TEXT("No hidden-phase damage"), Target->CurrentHP, 1000.f);
        Unit->Tick(0.16f);
        TestEqual(TEXT("Departure plays once"), Starts, 1);
        TestEqual(TEXT("Arrival plays after the gap, including stationary case"), Ends, 1);
        TestFalse(TEXT("Body reappears"), Unit->Body->bHiddenInGame);
        TestFalse(TEXT("Main weapon reappears"), Unit->MainHand->bHiddenInGame);
        TestFalse(TEXT("Health bar restores hidden state"), Unit->StatusWidget->bHiddenInGame);
        TestTrue(TEXT("An originally hidden part stays hidden"), Unit->OffHand->bHiddenInGame);
        TestFalse(TEXT("Unit can be acquired after appearing"), Unit->IsCombatStealthed());
        TestEqual(TEXT("Lands adjacent"), ABattleUnitBase::HexDistance(Unit->CurrentTile, Target->CurrentTile), 1);
        TestEqual(TEXT("Stationary case stays in place"), Unit->CurrentTile == Start, bStationary);
        TestEqual(TEXT("Stab still waits after appearing"), Target->CurrentHP, 1000.f);
        TestFalse(TEXT("Arrival delay cannot be skipped"), Unit->FinishAction(Id));
        Unit->Tick(0.19f); TestEqual(TEXT("No early stab after frame crossing"), Target->CurrentHP, 1000.f);
        Unit->Tick(0.02f);
        TestEqual(TEXT("Original AD ratio applies after arrival delay"), Target->CurrentHP, bShadow ? 910.f : 850.f);
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAmbushVanishCleanupTest, "ProjectA.Unit.AmbushVanish.CleanupAndTargetLoss",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FAmbushVanishCleanupTest::RunTest(const FString& Parameters)
{
    using namespace BoardMovementTests;
    // 전투 종료, 사망, 대상 소멸 각각 숨김을 남기지 않는다.
    for (int32 Scenario = 0; Scenario < 4; ++Scenario)
    {
        FFixture F;
        ABattleUnitBase* Unit = F.Spawn(EBattleTeam::Player, F.Board->GetTile(0, 0), 60.f, URaiderAmbushSkill::StaticClass());
        ABattleUnitBase* Target = F.Spawn(EBattleTeam::Enemy, F.Board->GetTile(5, 1));
        if (!Unit || !Target) return false;
        auto* Skill = CastChecked<URaiderAmbushSkill>(Unit->GetEquippedSkills()[0]); Skill->VanishSeconds = 0.25f;
        Unit->StartCombat(); Target->StartCombat(); Unit->GainMana(80.f);
        if (!Unit->TryCastSkill() || !Unit->CommitSkillEffect(Unit->ActiveActionId)) return false;
        if (Scenario == 0) Unit->StopCombat();
        else if (Scenario == 3)
            for (ABoardTile* Tile : F.Board->GetNeighbors(Target->CurrentTile)) Tile->bBlocksMovement = true;
        else
        {
            FUnitDamageRequest Kill; Kill.RawDamage = 10000.f; Kill.Type = EUnitDamageType::TrueDamage;
            (Scenario == 1 ? Unit : Target)->ReceiveDamage(Kill);
        }
        Unit->Tick(0.3f);
        TestFalse(TEXT("No permanent hidden body"), Unit->Body->bHiddenInGame);
        TestFalse(TEXT("No permanent hidden weapon"), Unit->MainHand->bHiddenInGame);
        TestFalse(TEXT("No stale targetability suppression"), Unit->IsCombatStealthed());
        if (Scenario != 2) TestEqual(TEXT("Cancellation or blocked landing has no late damage"), Target->CurrentHP, 1000.f);
    }
    {
        FFixture F;
        ABoardTile* NearTile = F.Board->GetTile(0, 1); NearTile->TeamType = EBoardTileTeam::Enemy;
        ABattleUnitBase* Unit = F.Spawn(EBattleTeam::Player, F.Board->GetTile(0, 0), 60.f, UAssassinShadowStrikeSkill::StaticClass());
        ABattleUnitBase* Near = F.Spawn(EBattleTeam::Enemy, NearTile);
        ABattleUnitBase* Far = F.Spawn(EBattleTeam::Enemy, F.Board->GetTile(5, 4));
        if (!Unit || !Near || !Far) return false;
        auto* Skill = CastChecked<URaiderAmbushSkill>(Unit->GetEquippedSkills()[0]); Skill->VanishSeconds = 0.25f;
        for (ABattleUnitBase* U : {Unit, Near, Far}) U->StartCombat();
        Unit->GainMana(80.f);
        if (!Unit->TryCastSkill() || !Unit->CommitSkillEffect(Unit->ActiveActionId)) return false;
        FUnitDamageRequest Kill; Kill.RawDamage = 10000.f; Kill.Type = EUnitDamageType::TrueDamage;
        Far->ReceiveDamage(Kill); Unit->Tick(0.26f);
        TestFalse(TEXT("Shadow dancer reappears after target loss"), Unit->Body->bHiddenInGame);
        TestEqual(TEXT("Shadow dancer retargets a surviving enemy at arrival"), Near->CurrentHP, 910.f);
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRaiderArrivalTimingTest, "ProjectA.Unit.RaiderAmbush.ArrivalHitTiming",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FRaiderArrivalTimingTest::RunTest(const FString& Parameters)
{
    using namespace BoardMovementTests;
    for (const bool bCancel : {false, true})
    {
        FFixture F;
        ABattleUnitBase* Raider = F.Spawn(EBattleTeam::Player, F.Board->GetTile(0, 0), 60.f, URaiderAmbushSkill::StaticClass());
        ABattleUnitBase* Target = F.Spawn(EBattleTeam::Enemy, F.Board->GetTile(5, 1));
        if (!Raider || !Target) return false;
        auto* Skill = Cast<URaiderAmbushSkill>(Raider->GetEquippedSkills()[0]);
        if (!Skill) return false;
        Skill->ArrivalAttackSeconds = 0.2f;
        Raider->StartCombat(); Target->StartCombat(); Raider->CurrentTarget = Target; Raider->GainMana(80.f);
        if (!TestTrue(TEXT("Delayed ambush starts"), Raider->TryCastSkill())) return false;
        const int32 Id = Raider->ActiveActionId;
        if (!TestTrue(TEXT("Delayed ambush arrives"), Raider->CommitSkillEffect(Id))) return false;
        TestEqual(TEXT("Arrival happens before damage"), ABattleUnitBase::HexDistance(Raider->CurrentTile, Target->CurrentTile), 1);
        TestEqual(TEXT("Damage waits for stabbing moment"), Target->CurrentHP, 1000.f);
        TestFalse(TEXT("Early finish cannot skip arrival attack"), Raider->FinishAction(Id));
        if (bCancel)
        {
            Raider->StopCombat(); Raider->Tick(0.3f);
            TestEqual(TEXT("Cancelled ambush has no late hit"), Target->CurrentHP, 1000.f);
        }
        else
        {
            Raider->Tick(0.1f); TestEqual(TEXT("No early stab"), Target->CurrentHP, 1000.f);
            Raider->Tick(0.11f); TestEqual(TEXT("Stab applies original 250 percent AD"), Target->CurrentHP, 850.f);
            Skill->Execute(Target, Id);
            TestEqual(TEXT("Duplicate parent call cannot repeat ambush"), Target->CurrentHP, 850.f);
        }
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRaiderAmbushTest, "ProjectA.Unit.RaiderAmbush.CombatLanding",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FRaiderAmbushTest::RunTest(const FString& Parameters)
{
    using namespace BoardMovementTests;
    FFixture F;
    ABoardTile* Start = F.Board->GetTile(0, 0);
    ABattleUnitBase* Raider = F.Spawn(EBattleTeam::Player, Start, 60.f, URaiderAmbushSkill::StaticClass());
    ABattleUnitBase* Blocked = F.Spawn(EBattleTeam::Enemy, F.Board->GetTile(5, 4));
    ABattleUnitBase* Chosen = F.Spawn(EBattleTeam::Enemy, F.Board->GetTile(4, 1));
    ABattleUnitBase* Other = F.Spawn(EBattleTeam::Enemy, F.Board->GetTile(3, 3), 10.f, nullptr, 3000.f);
    if (!Raider || !Blocked || !Chosen || !Other) { AddError(TEXT("Could not deploy ambush test units")); return false; }
    for (ABattleUnitBase* Unit : {Raider, Blocked, Chosen, Other}) Unit->StartCombat();
    Raider->CurrentTarget = Other;
    Blocked->CurrentHP = 1.f;
    Chosen->CurrentHP = 350.f;
    Other->CurrentHP = 450.f;

    // 실제 급습 경로에서 이동/제자리 모두 출발·도착 연출을 요청해야 한다.
    UUnitSkillBase* Ambush = Raider->GetEquippedSkills()[0];
    USoundWave* StartMarker = NewObject<USoundWave>(F.World);
    USoundWave* EndMarker = NewObject<USoundWave>(F.World);
    Ambush->Presentation.MoveStart.Sound = StartMarker;
    Ambush->Presentation.MoveEnd.Sound = EndMarker;
    Ambush->Presentation.MoveStart.Volume = Ambush->Presentation.MoveEnd.Volume = 0.f;
    TArray<FVector> MovementCues;
    Raider->SkillPresentation->OnCueRequested.AddLambda([&](const FSkillPresentationCue& Cue, const FVector& Position, bool)
    {
        if (Cue.Sound == StartMarker || Cue.Sound == EndMarker) MovementCues.Add(Position);
    });

    const auto SetBlocked = [&F](ABattleUnitBase* Target, bool bBlock)
    {
        for (ABoardTile* Tile : F.Board->GetNeighbors(Target->CurrentTile)) Tile->bBlocksMovement = bBlock;
    };
    SetBlocked(Blocked, true);
    SetBlocked(Chosen, true);
    SetBlocked(Other, true);
    Raider->GainMana(80.f);
    TestFalse(TEXT("No viable landing means no cast"), Raider->TryCastSkill());
    TestEqual(TEXT("No target preserves full mana"), Raider->CurrentMana, 80.f);
    SetBlocked(Chosen, false);
    SetBlocked(Other, false);
    SetBlocked(Blocked, true);
    if (!TestTrue(TEXT("Found at least one reachable enemy"), Raider->TryCastSkill())) return false;
    ABoardTile* InitialLanding = F.Board->FindCombatLandingTile(Raider, Chosen);
    if (!TestNotNull(TEXT("Initial landing is available"), InitialLanding)) return false;
    InitialLanding->bBlocksMovement = true;
    const int32 CastId = Raider->ActiveActionId;
    TestTrue(TEXT("Ambush commits"), Raider->CommitSkillEffect(CastId));
    TestFalse(TEXT("Duplicate commit rejected"), Raider->CommitSkillEffect(CastId));
    TestEqual(TEXT("Moving ambush requests departure and arrival once"), MovementCues.Num(), 2);
    Raider->FinishAction(CastId);

    ABoardTile* Landed = Raider->CurrentTile;
    if (!TestNotNull(TEXT("Landed tile"), Landed)) return false;
    TestTrue(TEXT("Landing is adjacent to the enemy with the lowest reachable absolute HP"),
        ABattleUnitBase::HexDistance(Landed, Chosen->CurrentTile) == 1);
    TestTrue(TEXT("Landing rechecked on hit"), Landed != InitialLanding);
    TestTrue(TEXT("Occupancy transferred across the board"), !Start->OccupiedUnit && Landed->OccupiedUnit == Raider && !Landed->IsReserved());
    TestTrue(TEXT("Actor and tile locations match"), Raider->GetActorLocation().Equals(Landed->GetSurfaceLocation() + FVector(0, 0, 1.f)));
    TestEqual(TEXT("Only chosen enemy takes 250 percent AD"), Chosen->CurrentHP, 200.f);
    TestEqual(TEXT("Unreachable enemy excluded"), Blocked->CurrentHP, 1.f);
    TestEqual(TEXT("Lower health percentage does not win"), Other->CurrentHP, 450.f);
    TestEqual(TEXT("Ambush grants no basic attack mana"), Raider->CurrentMana, 0.f);
    TestTrue(TEXT("Surviving target becomes the next basic target"), Raider->CurrentTarget == Chosen);

    SetBlocked(Chosen, true);
    Raider->GainMana(80.f);
    if (!TestTrue(TEXT("Adjacent victim can be stabbed without a vacant tile"), Raider->TryCastSkill())) return false;
    TestTrue(TEXT("Adjacent ambush commits"), Raider->CommitSkillEffect(Raider->ActiveActionId));
    TestTrue(TEXT("Adjacent ambush does not relocate"), Raider->CurrentTile == Landed);
    TestEqual(TEXT("Second ambush deals the same damage"), Chosen->CurrentHP, 50.f);
    TestEqual(TEXT("Stationary ambush also requests departure and arrival"), MovementCues.Num(), 4);
    if (MovementCues.Num() == 4)
    {
        TestTrue(TEXT("Stationary departure is at the caster"), MovementCues[2].Equals(Raider->GetActorLocation(), 0.1f));
        TestTrue(TEXT("Stationary arrival is at the same position"), MovementCues[3].Equals(Raider->GetActorLocation(), 0.1f));
    }
    Raider->StopCombat();
    TestTrue(TEXT("Normal round reset restores original preparation tile"),
        Raider->ResetForRound() && Raider->CurrentTile == Start && Start->OccupiedUnit == Raider);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBoardPathTest, "ProjectA.Board.Pathfinding",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FBoardPathTest::RunTest(const FString& Parameters)
{
    using namespace BoardMovementTests;
    FFixture F;
    TestEqual(TEXT("Existing 5 by 6 board preserved"), F.Board->Tiles.Num(), 30);
    TestEqual(TEXT("Interior tile has six neighbors"), F.Board->GetNeighbors(F.Board->GetTile(2,2)).Num(), 6);
    ABattleUnitBase* A = F.Spawn(EBattleTeam::Player, F.Board->GetTile(0,0));
    ABattleUnitBase* E = F.Spawn(EBattleTeam::Enemy, F.Board->GetTile(5,4));
    if (!TestNotNull(TEXT("Player"), A) || !TestNotNull(TEXT("Enemy"), E)) return false;
    TArray<ABoardTile*> Path;
    TestTrue(TEXT("Shortest attack-range path exists"), F.Board->FindPathToAttackRange(A, E, Path));
    TestEqual(TEXT("Path stops at attack range"), Path.Num(), ABattleUnitBase::HexDistance(A->CurrentTile, E->CurrentTile) - 1);
    ABoardTile* Previous = A->CurrentTile;
    for (ABoardTile* Step : Path)
    {
        TestEqual(TEXT("Every step is adjacent"), ABattleUnitBase::HexDistance(Previous, Step), 1);
        TestTrue(TEXT("Path does not enter occupied enemy tile"), Step != E->CurrentTile);
        Previous = Step;
    }
    ABoardTile* Blocked = Path[0]; Blocked->bBlocksMovement = true;
    TestTrue(TEXT("Terrain obstacle has an alternate path"), F.Board->FindPathToAttackRange(A, E, Path));
    TestFalse(TEXT("Detour excludes blocked tile"), Path.Contains(Blocked));
    Blocked->bBlocksMovement = false;

    ABattleUnitBase* AngledEnemy = F.Spawn(EBattleTeam::Enemy, F.Board->GetTileByHex(1, 3));
    ABoardTile* Forward = F.Board->GetTileByHex(0, 1);
    ABoardTile* Side = F.Board->GetTileByHex(1, 0);
    if (!AngledEnemy || !Forward || !Side) { AddError(TEXT("Could not set up equal-length approach routes")); return false; }
    if (!TestTrue(TEXT("Angled enemy is reachable"), F.Board->FindPathToAttackRange(A, AngledEnemy, Path))) return false;
    TestEqual(TEXT("Approach does not add steps"), Path.Num(), 3);
    if (!Path.IsEmpty()) TestTrue(TEXT("Prefer the step that points toward the enemy"), Path[0] == Forward);
    Forward->bBlocksMovement = true;
    if (!TestTrue(TEXT("Side approach remains available"), F.Board->FindPathToAttackRange(A, AngledEnemy, Path))) return false;
    TestEqual(TEXT("Side approach is equally short"), Path.Num(), 3);
    if (!Path.IsEmpty()) TestTrue(TEXT("Use the side only when the forward step is blocked"), Path[0] == Side);
    Forward->bBlocksMovement = false;

    for (ABoardTile* Tile : F.Board->Tiles) if (Tile->Row == 2) Tile->bBlocksMovement = true;
    A->StartCombat(); E->StartCombat(); ABoardTile* Next = nullptr;
    TestTrue(TEXT("Terrain cut is unreachable"), F.Board->TryReserveNextStep(A, E, 1, Next) == EUnitPathResult::Unreachable);
    for (ABoardTile* Tile : F.Board->Tiles) Tile->bBlocksMovement = false;
    for (ABoardTile* Tile : F.Board->GetNeighbors(A->CurrentTile)) Tile->SetOccupiedUnit(F.World->SpawnActor<AActor>());
    TestTrue(TEXT("Units blocking exits are temporary blockage"), F.Board->TryReserveNextStep(A, E, 2, Next) == EUnitPathResult::TemporarilyBlocked);
    TestNull(TEXT("Failed search reserves nothing"), Next);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBoardReservationTest, "ProjectA.Board.Reservations",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FBoardReservationTest::RunTest(const FString& Parameters)
{
    using namespace BoardMovementTests;
    FFixture F;
    ABoardTile* ATile = F.Board->GetTile(2,1); ABoardTile* BTile = F.Board->GetTile(1,2);
    ABoardTile* Shared = F.Board->GetTile(2,2); ABoardTile* Near = F.Board->GetTile(3,2); ABoardTile* ETile = F.Board->GetTile(4,2);
    for (ABoardTile* Tile : F.Board->Tiles) Tile->bBlocksMovement = true;
    for (ABoardTile* Tile : {ATile, BTile, Shared, Near, ETile}) Tile->bBlocksMovement = false;
    ABattleUnitBase* A = F.Spawn(EBattleTeam::Player, ATile);
    ABattleUnitBase* B = F.Spawn(EBattleTeam::Player, BTile);
    ABattleUnitBase* E = F.Spawn(EBattleTeam::Enemy, ETile);
    if (!A || !B || !E) return false;
    A->StartCombat(); B->StartCombat(); E->StartCombat();
    ABoardTile* Next = nullptr;
    TestTrue(TEXT("First requester reserves shared tile"), F.Board->TryReserveNextStep(A, E, 101, Next) == EUnitPathResult::ReservedStep && Next == Shared);
    TestTrue(TEXT("Duplicate request is idempotent"), F.Board->TryReserveNextStep(A, E, 101, Next) == EUnitPathResult::ReservedStep && Next == Shared);
    TestTrue(TEXT("Second requester cannot take same tile"), F.Board->TryReserveNextStep(B, E, 201, Next) == EUnitPathResult::TemporarilyBlocked);
    TestTrue(TEXT("Source remains occupied while destination reserved"), ATile->OccupiedUnit == A && !IsValid(Shared->OccupiedUnit));
    TestFalse(TEXT("Reserved tile is not available for preparation"), Shared->CanPlaceUnit());
    Shared->SetOccupiedUnit(B);
    TestNull(TEXT("Legacy setter cannot steal reservation"), Shared->OccupiedUnit);
    TestFalse(TEXT("Stale cancellation cannot clear reservation"), F.Board->CancelReservedMove(A, 100));
    TestTrue(TEXT("Correct cancellation"), F.Board->CancelReservedMove(A, 101));
    TestTrue(TEXT("New reservation succeeds"), F.Board->TryReserveNextStep(A, E, 102, Next) == EUnitPathResult::ReservedStep);
    TestFalse(TEXT("Old token cannot cancel new reservation"), F.Board->CancelReservedMove(A, 101));
    TestFalse(TEXT("Cannot commit before physically moving"), F.Board->CommitReservedMove(A, 102));
    F.Board->CancelReservedMove(A, 102);
    A->Tick(0.01f);
    TestTrue(TEXT("Native unit code begins movement without BP adapter"), A->ActionState == EUnitActionState::Moving);
    TestTrue(TEXT("Native movement reserved shared tile"), Shared->ReservedUnit == A);
    A->SetActorLocation(Shared->GetSurfaceLocation() + FVector(0,0,1.f)); A->Tick(0.001f);
    TestTrue(TEXT("Arrival commits occupancy"), A->CurrentTile == Shared && Shared->OccupiedUnit == A);
    TestTrue(TEXT("Arrival releases source and reservation"), ATile->CanPlaceUnit() && !Shared->IsReserved());
    // 자동으로 이어진 이동을 취소한 뒤, 시작하지 않은 보드 예약의 만료를 따로 확인한다.
    TestTrue(TEXT("Board cancels the automatically started step"), F.Board->CancelReservedMove(A, A->ActiveActionId));
    TestTrue(TEXT("Reserve next corridor tile"), F.Board->TryReserveNextStep(A, E, 103, Next) == EUnitPathResult::ReservedStep);
    F.Board->UnstartedReservationTimeout = 0.1f;
    F.World->Tick(LEVELTICK_TimeOnly, 0.2f); ++GFrameCounter;
    F.Board->PruneInvalidReservations();
    TestFalse(TEXT("Unstarted reservation expires"), Near->IsReserved());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBoardMoveLifecycleTest, "ProjectA.Board.MoveLifecycle",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FBoardMoveLifecycleTest::RunTest(const FString& Parameters)
{
    using namespace BoardMovementTests;
    FFixture F;
    ABoardTile* Source = F.Board->GetTile(0,0);
    ABattleUnitBase* A = F.Spawn(EBattleTeam::Player, Source);
    ABattleUnitBase* E = F.Spawn(EBattleTeam::Enemy, F.Board->GetTile(5,4));
    if (!A || !E) return false;
    TestTrue(TEXT("Placement auto-links board"), A->BoardManager == F.Board);
    A->StartCombat(); E->StartCombat(); A->Tick(0.01f);
    TestTrue(TEXT("Starts native approach"), A->ActionState == EUnitActionState::Moving);
    const FVector Start = Source->GetSurfaceLocation() + FVector(0,0,1.f);
    A->Tick(0.1f);
    TestFalse(TEXT("Physically moving between tiles"), A->GetActorLocation().Equals(Start));
    TestTrue(TEXT("Logical source retained during transit"), A->CurrentTile == Source && Source->OccupiedUnit == A);
    FUnitStatModifier Stun; Stun.bStun = true; A->AddModifier(TEXT("Stun"), Stun, 1.f);
    TestTrue(TEXT("Stun returns to source"), A->GetActorLocation().Equals(Start) && A->ActionState == EUnitActionState::Idle);
    TestNull(TEXT("Stun releases reservation"), F.Reservation(A));
    A->RemoveEffect(TEXT("Stun")); A->Tick(0.4f);
    TestTrue(TEXT("Can move again after stun"), A->ActionState == EUnitActionState::Moving);
    FUnitDamageRequest Kill; Kill.Attacker = A; Kill.RawDamage = 100000.f;
    ABoardTile* DeathStep = F.Reservation(A);
    E->ReceiveDamage(Kill); A->Tick(0.1f);
    TestTrue(TEXT("Target death preserves current step"), F.Reservation(A) == DeathStep);
    A->Tick(2.f);
    TestTrue(TEXT("Target death finishes one step then idles"),
        A->CurrentTile == DeathStep && !F.Reservation(A) && A->ActionState == EUnitActionState::Idle);
    A->StopCombat(); E->StopCombat(); A->ResetForRound(); E->ResetForRound();
    A->StartCombat(); E->StartCombat(); A->Tick(0.01f);
    const int32 MoveId = A->ActiveActionId;
    TestTrue(TEXT("Board cancellation reaches physical unit"), F.Board->CancelReservedMove(A, MoveId));
    TestTrue(TEXT("Cancellation restores position and action"), A->GetActorLocation().Equals(Start) && A->ActionState == EUnitActionState::Idle);
    A->Tick(0.4f);
    TestTrue(TEXT("Moving before actor destruction"), A->ActionState == EUnitActionState::Moving);
    A->Destroy();
    TestNull(TEXT("Actor deletion releases reserved tile"), F.Reservation(A));
    TestTrue(TEXT("Actor deletion releases occupied source"), Source->CanPlaceUnit());
    const int32 Count = F.Board->Tiles.Num(); F.Board->GenerateBoard();
    TestEqual(TEXT("Occupied board regeneration rejected"), F.Board->Tiles.Num(), Count);
    TestTrue(TEXT("Regeneration keeps existing enemy tile valid"), IsValid(E->CurrentTile));
    ABattleUnitBase* Replacement = F.Spawn(EBattleTeam::Player, Source);
    if (!Replacement) return false;
    Replacement->StartCombat(); Replacement->Tick(0.01f);
    ABoardTile* Destination = F.Reservation(Replacement);
    if (!TestNotNull(TEXT("Replacement reserves a destination"), Destination)) return false;
    Destination->Destroy();
    TestTrue(TEXT("Deleted destination cancels movement"), Replacement->ActionState == EUnitActionState::Idle && Replacement->GetActorLocation().Equals(Start));
    F.Board->Destroy();
    TestFalse(TEXT("Board destruction stops units"), Replacement->bInCombat || E->bInCombat);
    TestNull(TEXT("Board destruction removes stale tile link"), Replacement->CurrentTile.Get());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBoardCombatIntegrationTest, "ProjectA.Board.CombatIntegration",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FBoardCombatIntegrationTest::RunTest(const FString& Parameters)
{
    using namespace BoardMovementTests;
    FFixture F;
    ABattleUnitBase* A = F.Spawn(EBattleTeam::Player, F.Board->GetTile(0,0), 200.f);
    ABattleUnitBase* E = F.Spawn(EBattleTeam::Enemy, F.Board->GetTile(5,4), 1.f);
    if (!A || !E) return false;
    A->StartCombat(); E->StartCombat();
    // 실제 C++ 생각/이동/타이머 공격을 구동한다. 그림/AnimBP를 검증하는 Play Mode 테스트는 아니다.
    for (int32 Frame = 0; Frame < 800 && E->IsAlive(); ++Frame)
    {
        A->Tick(0.05f); E->Tick(0.05f);
        TestTrue(TEXT("Live units never occupy one tile"), !A->CurrentTile || !E->CurrentTile || A->CurrentTile != E->CurrentTile);
        for (ABoardTile* Tile : F.Board->Tiles)
            TestFalse(TEXT("Reserved destination is not already occupied"), Tile->IsReserved() && IsValid(Tile->OccupiedUnit));
    }
    TestTrue(TEXT("Approach and basic attacks defeat enemy"), !E->IsAlive() && A->IsAlive());
    A->StopCombat(); E->StopCombat();
    TestTrue(TEXT("Survivor restores original preparation placement"), A->ResetForRound() && A->CurrentTile == F.Board->GetTile(0,0));
    TestTrue(TEXT("Dead unit restores original preparation placement"), E->ResetForRound() && E->CurrentTile == F.Board->GetTile(5,4));
    for (ABoardTile* Tile : F.Board->Tiles) TestFalse(TEXT("No reservation survives round reset"), Tile->IsReserved());
    return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBoardContinuousApproachTest, "ProjectA.Board.ContinuousApproach",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FBoardContinuousApproachTest::RunTest(const FString& Parameters)
{
    using namespace BoardMovementTests;
    FFixture F;
    ABattleUnitBase* Attacker = F.Spawn(EBattleTeam::Player, F.Board->GetTile(0, 0));
    ABattleUnitBase* FirstEnemy = F.Spawn(EBattleTeam::Enemy, F.Board->GetTile(3, 2));
    ABattleUnitBase* NextEnemy = F.Spawn(EBattleTeam::Enemy, F.Board->GetTile(5, 4));
    if (!Attacker || !FirstEnemy || !NextEnemy) return false;

    Attacker->CombatPolicy.RetargetInterval = 10.f;
    Attacker->SetActorRotation(FRotator(0.f, 180.f, 0.f));
    Attacker->StartCombat();
    FirstEnemy->StartCombat();
    NextEnemy->StartCombat();
    Attacker->Tick(0.01f);
    ABoardTile* FirstStep = F.Reservation(Attacker);
    if (!TestNotNull(TEXT("First step reserved"), FirstStep)) return false;
    const FVector FirstDirection = (FirstStep->GetSurfaceLocation() - Attacker->GetActorLocation()).GetSafeNormal2D();
    TestTrue(TEXT("Unit faces the step as soon as it is reserved"),
        Attacker->GetActorRightVector().Equals(FirstDirection, 0.01f));

    Attacker->Tick(1.f);
    TestTrue(TEXT("Unit arrives at the first tile"), Attacker->CurrentTile == FirstStep);
    TestTrue(TEXT("Next step reserved on the arrival tick"),
        Attacker->ActionState == EUnitActionState::Moving && F.Reservation(Attacker) != nullptr);

    FUnitDamageRequest Kill;
    Kill.Attacker = Attacker;
    Kill.RawDamage = 100000.f;
    FirstEnemy->ReceiveDamage(Kill);
    ABoardTile* StepAfterTargetDeath = F.Reservation(Attacker);
    Attacker->Tick(0.01f);
    TestTrue(TEXT("Target death keeps the ongoing step"),
        Attacker->ActionState == EUnitActionState::Moving && F.Reservation(Attacker) == StepAfterTargetDeath);
    Attacker->Tick(1.f);
    TestTrue(TEXT("Next enemy selected after current step completes"), Attacker->CurrentTarget == NextEnemy);
    TestTrue(TEXT("Approach resumes on the arrival tick"),
        Attacker->CurrentTile == StepAfterTargetDeath && Attacker->ActionState == EUnitActionState::Moving && F.Reservation(Attacker) != nullptr);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBoardMeleeTargetRouteTest, "ProjectA.Board.MeleeTargetRoute",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FBoardMeleeTargetRouteTest::RunTest(const FString& Parameters)
{
    using namespace BoardMovementTests;
    FFixture F;
    F.Board->GetTile(1, 0)->bBlocksMovement = true;
    F.Board->GetTile(2, 1)->bBlocksMovement = true;
    ABoardTile* NearTile = F.Board->GetTile(2, 0);
    ABoardTile* FarTile = F.Board->GetTile(2, 2);
    NearTile->TeamType = FarTile->TeamType = EBoardTileTeam::Enemy;
    ABattleUnitBase* Attacker = F.Spawn(EBattleTeam::Player, F.Board->GetTile(0, 0));
    ABattleUnitBase* Near = F.Spawn(EBattleTeam::Enemy, NearTile);
    ABattleUnitBase* Far = F.Spawn(EBattleTeam::Enemy, FarTile);
    if (!Attacker || !Near || !Far) return false;

    TArray<ABoardTile*> NearPath, FarPath;
    if (!TestTrue(TEXT("Both enemies are reachable"),
        F.Board->FindPathToAttackRange(Attacker, Near, NearPath)
        && F.Board->FindPathToAttackRange(Attacker, Far, FarPath))) return false;
    TestTrue(TEXT("The closer enemy requires a detour"),
        ABattleUnitBase::HexDistance(Attacker->CurrentTile, NearTile)
            < ABattleUnitBase::HexDistance(Attacker->CurrentTile, FarTile)
        && NearPath.Num() > FarPath.Num());

    Attacker->StartCombat();
    Near->StartCombat();
    Far->StartCombat();
    Attacker->CurrentTarget = Near;
    Attacker->Tick(0.01f);
    TestTrue(TEXT("Melee pursuit switches to the shorter route"), Attacker->CurrentTarget == Far);
    TestTrue(TEXT("Movement reserves the first tile of that route"),
        !FarPath.IsEmpty() && F.Reservation(Attacker) == FarPath[0]);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCombatDistanceMapTest, "ProjectA.Board.CombatDistanceMap",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FCombatDistanceMapTest::RunTest(const FString& Parameters)
{
    using namespace BoardMovementTests;
    FFixture F;
    ABattleUnitBase* A = F.Spawn(EBattleTeam::Player, F.Board->GetTile(0, 0));
    ABattleUnitBase* Blocker = F.Spawn(EBattleTeam::Player, F.Board->GetTile(1, 0));
    ABattleUnitBase* E = F.Spawn(EBattleTeam::Enemy, F.Board->GetTile(5, 4));
    if (!A || !Blocker || !E) return false;
    F.Board->GetTile(2, 1)->bBlocksMovement = true;
    A->StartCombat(); Blocker->StartCombat(); E->StartCombat();
    ABoardTile* Reserved = nullptr;
    if (!TestTrue(TEXT("Ally reserves a blocking tile"),
        F.Board->TryReserveNextStep(Blocker, E, 1, Reserved) == EUnitPathResult::ReservedStep)) return false;
    for (int32 Range : {1, 2, 3})
    {
        A->FinalStats.AttackRange = Range;
        TMap<ABoardTile*, int32> Distances;
        F.Board->BuildCombatDistanceMap(A, Distances);
        TestFalse(TEXT("Occupied tile excluded"), Distances.Contains(Blocker->CurrentTile));
        TestFalse(TEXT("Reserved tile excluded"), Distances.Contains(Reserved));
        int32 Steps = MAX_int32;
        for (const auto& Entry : Distances)
            if (ABattleUnitBase::HexDistance(Entry.Key, E->CurrentTile) <= Range)
                Steps = FMath::Min(Steps, Entry.Value);
        TArray<ABoardTile*> Path;
        const bool bReachable = F.Board->FindPathToAttackRange(A, E, Path);
        TestEqual(TEXT("Shared distance map matches attack path with occupancy and reservations"),
            Steps, bReachable ? Path.Num() : MAX_int32);
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FStablePursuitTest, "ProjectA.Board.StablePursuit",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FStablePursuitTest::RunTest(const FString& Parameters)
{
    using namespace BoardMovementTests;
    FFixture F;
    ABoardTile* OldTile = F.Board->GetTileByHex(3, 2);
    ABoardTile* NewTile = F.Board->GetTileByHex(1, 3);
    OldTile->TeamType = NewTile->TeamType = EBoardTileTeam::Enemy;
    ABattleUnitBase* A = F.Spawn(EBattleTeam::Player, F.Board->GetTileByHex(-1, 2));
    ABattleUnitBase* Old = F.Spawn(EBattleTeam::Enemy, OldTile);
    ABattleUnitBase* New = F.Spawn(EBattleTeam::Enemy, NewTile);
    if (!A || !Old || !New) return false;
    TArray<ABoardTile*> OldPath, NewPath;
    if (!F.Board->FindPathToAttackRange(A, Old, OldPath) || !F.Board->FindPathToAttackRange(A, New, NewPath)) return false;
    if (!TestEqual(TEXT("Alternative saves just one step"), OldPath.Num() - NewPath.Num(), 1)) return false;
    A->StartCombat(); Old->StartCombat(); New->StartCombat();
    A->CurrentTarget = Old;
    A->Tick(0.01f);
    TestTrue(TEXT("Small route improvement does not change pursuit"), A->CurrentTarget == Old);
    TestTrue(TEXT("Pursuit still moves immediately"), A->ActionState == EUnitActionState::Moving);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMovingAllyDetourTest, "ProjectA.Board.MovingAllyDetour",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FMovingAllyDetourTest::RunTest(const FString& Parameters)
{
    using namespace BoardMovementTests;
    for (bool bMoving : {false, true})
    {
        FFixture F;
        const TArray<FIntPoint> Open = {{0,0}, {1,0}, {2,0}, {3,0}, {0,1}, {0,2}, {1,2}, {2,2}, {3,1}};
        for (ABoardTile* Tile : F.Board->Tiles)
            Tile->bBlocksMovement = !Open.Contains(FIntPoint(Tile->HexQ, Tile->HexR));
        ABoardTile* EnemyTile = F.Board->GetTileByHex(3, 0);
        EnemyTile->TeamType = EBoardTileTeam::Enemy;
        ABattleUnitBase* A = F.Spawn(EBattleTeam::Player, F.Board->GetTileByHex(0, 0));
        ABattleUnitBase* Ally = F.Spawn(EBattleTeam::Player, F.Board->GetTileByHex(1, 0));
        ABattleUnitBase* E = F.Spawn(EBattleTeam::Enemy, EnemyTile);
        if (!A || !Ally || !E) return false;
        A->StartCombat(); Ally->StartCombat(); E->StartCombat();
        if (bMoving)
        {
            Ally->Tick(0.01f);
            if (!TestTrue(TEXT("Blocking ally starts moving"), Ally->ActionState == EUnitActionState::Moving)) return false;
        }
        A->Tick(0.01f);
        if (bMoving)
        {
            TestTrue(TEXT("Briefly waits instead of taking a large detour"), A->ActionState == EUnitActionState::Idle);
            TestNull(TEXT("Wait does not reserve occupied or speculative tiles"), F.Reservation(A));
            A->Tick(0.15f);
            A->Tick(0.15f);
            TestTrue(TEXT("Wait is bounded even if ally has not cleared the route"), A->ActionState == EUnitActionState::Moving);
        }
        else TestTrue(TEXT("Stationary ally triggers immediate detour"), A->ActionState == EUnitActionState::Moving);
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBoardTargetFallbackTest, "ProjectA.Board.TargetFallback",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FBoardTargetFallbackTest::RunTest(const FString& Parameters)
{
    using namespace BoardMovementTests;
    FFixture F;
    for (ABoardTile* Tile : F.Board->Tiles) if (Tile->HexQ == 1) Tile->bBlocksMovement = true;
    ABoardTile* NearTile = F.Board->GetTile(0,2); NearTile->TeamType = EBoardTileTeam::Enemy;
    ABattleUnitBase* A = F.Spawn(EBattleTeam::Player, F.Board->GetTile(0,0));
    ABattleUnitBase* Near = F.Spawn(EBattleTeam::Enemy, NearTile);
    ABattleUnitBase* Far = F.Spawn(EBattleTeam::Enemy, F.Board->GetTile(3,1));
    if (!A || !Near || !Far) return false;
    A->StartCombat(); Near->StartCombat(); Far->StartCombat();
    A->Tick(0.01f); A->Tick(0.4f);
    TestTrue(TEXT("Unreachable closest enemy is replaced by reachable enemy"), A->CurrentTarget == Far);
    TestTrue(TEXT("Fallback target leads to a reserved move"), A->ActionState == EUnitActionState::Moving && F.Reservation(A));
    A->CancelBoardMove(A->ActiveActionId);
    for (ABoardTile* Tile : F.Board->Tiles) if (Tile->Row == 2) Tile->bBlocksMovement = true;
    for (int32 Retry = 0; Retry < 8; ++Retry)
    {
        A->Tick(0.4f);
        TestTrue(TEXT("All blocked targets cause idle bounded retries"), A->ActionState == EUnitActionState::Idle && !F.Reservation(A));
    }
    return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FStepArrivalRetargetTest, "ProjectA.Board.StepArrivalRetarget",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FStepArrivalRetargetTest::RunTest(const FString& Parameters)
{
    using namespace BoardMovementTests;
    for (bool bOldTargetDies : {false, true})
    {
        FFixture F;
        ABattleUnitBase* A = F.Spawn(EBattleTeam::Player, F.Board->GetTile(0, 0));
        ABattleUnitBase* Far = F.Spawn(EBattleTeam::Enemy, F.Board->GetTile(5, 4));
        ABattleUnitBase* Near = F.Spawn(EBattleTeam::Enemy, F.Board->GetTile(4, 4));
        if (!A || !Far || !Near) return false;
        A->SetCombatRoster({A, Far, Near});
        A->StartCombat(); Far->StartCombat(); A->CurrentTarget = Far;
        ABoardTile* Source = A->CurrentTile;
        A->Tick(0.01f);
        ABoardTile* Destination = F.Reservation(A);
        if (!TestNotNull(TEXT("First step reserved"), Destination)) return false;
        A->Tick(0.05f);
        ABoardTile* NearTile = nullptr;
        for (ABoardTile* Tile : F.Board->GetNeighbors(Destination))
            if (Tile->CanPlaceUnit() && ABattleUnitBase::HexDistance(Tile, Source) > 1) { NearTile = Tile; break; }
        if (!TestNotNull(TEXT("Adjacent destination tile exists"), NearTile)) return false;
        NearTile->TeamType = EBoardTileTeam::Enemy;
        if (!TestTrue(TEXT("Known enemy moves next to destination"), Near->PlaceOnTile(NearTile))) return false;
        Near->StartCombat();
        if (bOldTargetDies)
        {
            FUnitDamageRequest Fatal; Fatal.RawDamage = 10000.f; Fatal.Type = EUnitDamageType::TrueDamage;
            Far->ReceiveDamage(Fatal);
        }
        A->Tick(0.05f);
        TestTrue(TEXT("Current step remains reserved after target change or death"),
            A->CurrentTile == Source && F.Reservation(A) == Destination && A->ActionState == EUnitActionState::Moving);
        A->Tick(2.f);
        TestTrue(TEXT("Reserved step finishes at its destination"), A->CurrentTile == Destination);
        TestTrue(TEXT("Arrival selects newly adjacent enemy"), A->CurrentTarget == Near);
        TestNull(TEXT("No unnecessary side step reserved"), F.Reservation(A));
        TestTrue(TEXT("Adjacent enemy is attacked immediately"), A->ActionState == EUnitActionState::BasicAttack);
    }
    return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMeleeSplashPassiveTest,"ProjectA.Unit.MeleeSplash.FlanksAndFatalPrimary",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FMeleeSplashPassiveTest::RunTest(const FString& Parameters)
{
    using namespace BoardMovementTests;
    for(const FIntPoint Direction:{FIntPoint(1,0),FIntPoint(0,1),FIntPoint(-1,1),FIntPoint(-1,0),FIntPoint(0,-1),FIntPoint(1,-1)})
    for(bool Fatal:{false,true})
    {
        FFixture F;auto* Origin=F.Board->GetTile(2,2);const int32 Q=Origin->HexQ,R=Origin->HexR;
        const int32 DQ=Direction.X,DR=Direction.Y;
        auto* Front=F.Board->GetTileByHex(Q+DQ,R+DR);
        auto* Left=F.Board->GetTileByHex(Q+DQ+DR,R-DQ);
        auto* Right=F.Board->GetTileByHex(Q-DR,R+DQ+DR);
        if(!Front||!Left||!Right){AddError(TEXT("Complete splash pattern required"));return false;}
        Origin->TeamType=EBoardTileTeam::Enemy;for(auto* Tile:{Front,Left,Right})Tile->TeamType=EBoardTileTeam::Player;
        auto* Attacker=F.Spawn(EBattleTeam::Enemy,Origin,100.f,UMeleeSplashPassiveSkill::StaticClass());
        auto* Main=F.Spawn(EBattleTeam::Player,Front);
        auto* A=F.Spawn(EBattleTeam::Player,Left);auto* B=F.Spawn(EBattleTeam::Player,Right);
        if(!Attacker||!Main||!A||!B)return false;
        for(auto* Unit:{Attacker,Main,A,B})Unit->StartCombat();
        if(Fatal)Main->CurrentHP=1.f;
        Attacker->CurrentTarget=Main;
        TestTrue(TEXT("Start melee basic attack"),Attacker->TryBasicAttack());
        TestTrue(TEXT("Commit primary attack"),Attacker->CommitAttackHit(Attacker->ActiveActionId));
        TestEqual(TEXT("Left receives 50% AD without critical"),A->CurrentHP,950.f);
        TestEqual(TEXT("Right receives 50% AD without critical"),B->CurrentHP,950.f);
        TestEqual(TEXT("Attacker not hit by own splash"),Attacker->CurrentHP,1000.f);
        if(Fatal)TestFalse(TEXT("Splash survives primary target death"),Main->IsAlive());
        FUnitDamageResult Duplicate;Duplicate.bApplied=true;
        Attacker->GetEquippedSkills()[0]->OnBasicAttackLanded(Duplicate);
        TestEqual(TEXT("Duplicate notification cannot repeat splash"),A->CurrentHP,950.f);
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FArrowRainOccupiedCenterTest,"ProjectA.Unit.BlackfeatherArrowRain.OccupiedCenterOnly",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FArrowRainOccupiedCenterTest::RunTest(const FString& Parameters)
{
    using namespace BoardMovementTests;FFixture F;
    auto* Archer=F.Spawn(EBattleTeam::Player,F.Board->GetTile(0,0),100.f,UBlackfeatherArrowRainSkill::StaticClass());
    auto* Empty=F.Board->GetTile(3,2);auto Neighbors=F.Board->GetNeighbors(Empty);
    if(!TestEqual(TEXT("Full ring for empty-center regression"),Neighbors.Num(),6))return false;
    TArray<ABattleUnitBase*> Enemies;
    for(int32 I:{0,2,4}){Neighbors[I]->TeamType=EBoardTileTeam::Enemy;Enemies.Add(F.Spawn(EBattleTeam::Enemy,Neighbors[I]));}
    Archer->StartCombat();for(auto* Unit:Enemies)Unit->StartCombat();
    auto* Skill=CastChecked<UBlackfeatherArrowRainSkill>(Archer->GetEquippedSkills()[0]);
    auto* Center=Skill->FindImpactCenter();
    if(!TestNotNull(TEXT("Select an occupied center"),Center))return false;
    TestTrue(TEXT("Highest empty center is excluded"),Center!=Empty);
    TestTrue(TEXT("Chosen center contains a living enemy"),Archer->IsEnemyTarget(Cast<ABattleUnitBase>(Center->OccupiedUnit)));
    Enemies[0]->StopCombat();Enemies[0]->CurrentHP=0;
    TestTrue(TEXT("Dead center occupant is excluded"),Skill->FindImpactCenter()!=Enemies[0]->CurrentTile);
    return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMageCastRetargetTest,"ProjectA.Unit.Mage.RetargetDuringCast",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FMageCastRetargetTest::RunTest(const FString& Parameters)
{
    using namespace BoardMovementTests;
    for(bool Notify:{false,true})for(bool HasReplacement:{false,true})
    {
        FFixture F;auto* Origin=F.Board->GetTile(2,2);const int32 Q=Origin->HexQ,R=Origin->HexR;
        auto* Front=F.Board->GetTileByHex(Q+1,R);
        auto* Other=HasReplacement?F.Board->GetTileByHex(Q,R+1):F.Board->GetTile(5,4);
        Origin->TeamType=EBoardTileTeam::Player;Front->TeamType=Other->TeamType=EBoardTileTeam::Enemy;
        auto* Mage=F.Spawn(EBattleTeam::Player,Origin,10.f,UMageFireballSkill::StaticClass());
        auto* First=F.Spawn(EBattleTeam::Enemy,Front);auto* Next=F.Spawn(EBattleTeam::Enemy,Other);
        if(!Mage||!First||!Next)return false;
        auto* Skill=CastChecked<UMageFireballSkill>(Mage->GetEquippedSkills()[0]);
        Skill->Settings.CastSeconds=.5f;Skill->Settings.bUseAnimNotify=Notify;
        Skill->Settings.CastRange=1;Skill->Settings.AreaRadius=0;Skill->Settings.ProjectileSpeed=1000000.f;
        const TArray<ABattleUnitBase*> Roster={Mage,First,Next};
        for(auto* Unit:Roster){Unit->SetCombatRoster(Roster);Unit->StartCombat();}
        Mage->FinalStats.AbilityPower=100.f; // 화염구는 AP 전용 계산이므로 재탐색 검사에도 주문력을 명시한다.
        Mage->CurrentTarget=First;Mage->GainMana(80.f);
        if(!TestTrue(TEXT("Mage starts casting"),Mage->TryCastSkill()))return false;
        const int32 CastId=Mage->ActiveActionId;Mage->Tick(.2f);
        FUnitDamageRequest Fatal;Fatal.RawDamage=10000;Fatal.Type=EUnitDamageType::TrueDamage;
        First->ReceiveDamage(Fatal);Mage->Tick(.1f);
        TestEqual(TEXT("Target death keeps the same ongoing cast"),Mage->ActiveActionId,CastId);
        TestEqual(TEXT("Retarget does not refund or spend extra mana during cast"),Mage->CurrentMana,0.f);
        if(HasReplacement)TestTrue(TEXT("New in-range target selected during cast"),Mage->CurrentTarget==Next);
        if(Notify)TestEqual(TEXT("Notify release retarget result"),Mage->CommitSkillEffect(CastId),HasReplacement);
        else Mage->Tick(.21f);
        if(HasReplacement)
        {
            Mage->Tick(.01f);
            TestEqual(TEXT("Fireball lands on replacement target"),Next->CurrentHP,900.f);
            TestFalse(TEXT("Old release notify cannot fire twice"),Mage->CommitSkillEffect(CastId));
        }
        else
        {
            TestEqual(TEXT("Out-of-range target is not hit"),Next->CurrentHP,1000.f);
            TestEqual(TEXT("No replacement returns original cast mana"),Mage->CurrentMana,80.f);
        }
    }
    return true;
}
#endif
