#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "../Skills/HeroGrowthPassiveSkill.h"
#include "../Skills/HeroStrikeSkill.h"
#include "../Skills/HeroEvolutionComponent.h"
#include "TimerManager.h"
#include "Misc/ScopeExit.h"
#include "../BattleUnitBase.h"
#include "../BoardTile.h"
#include "UnitSkillTestTypes.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Engine/DataTable.h"

namespace HeroGrowthTests
{
    struct FFixture
    {
        UWorld* World;
        UDataTable* Table;
        ABattleUnitBase* Hero;
        ABattleUnitBase* Ally;
        ABattleUnitBase* Enemy;
        static FUnitDefinition Data(bool bHero = false)
        {
            FUnitDefinition Result; Result.BaseStats.MaxHealth = bHero ? 500.f : 1000.f;
            Result.BaseStats.AttackDamage = bHero ? 40.f : 10.f;
            Result.BaseStats.MaxMana = 50.f; Result.BaseStats.CriticalChance = 0.f; Result.BaseStats.MovementSpeed = 0.f;
            if (bHero) Result.SkillClasses = {UHeroStrikeSkill::StaticClass(), UHeroGrowthPassiveSkill::StaticClass()};
            return Result;
        }
        FFixture()
        {
            World = UWorld::CreateWorld(EWorldType::Game, false);
            GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
            Table = NewObject<UDataTable>(World); Table->RowStruct = FUnitDefinition::StaticStruct();
            Hero = Spawn(TEXT("Hero"), Data(true), EBattleTeam::Player, 0);
            Ally = Spawn(TEXT("Ally"), Data(), EBattleTeam::Player, -1);
            Enemy = Spawn(TEXT("Enemy"), Data(), EBattleTeam::Enemy, 1);
            if (Hero && Ally && Enemy)
            {
                const TArray<ABattleUnitBase*> Units = {Hero, Ally, Enemy};
                for (ABattleUnitBase* Unit : Units) { Unit->SetCombatRoster(Units); Unit->StartCombat(); }
            }
        }
        ~FFixture() { World->BeginTearingDown(); GEngine->DestroyWorldContext(World); World->DestroyWorld(false); }
        ABattleUnitBase* Spawn(FName Name, const FUnitDefinition& Row, EBattleTeam Team, int32 Q)
        {
            Table->AddRow(Name, Row);
            ABattleUnitBase* Unit = World->SpawnActor<ABattleUnitBase>();
            FDataTableRowHandle Handle; Handle.DataTable = Table; Handle.RowName = Name; FString Error;
            if (!Unit->InitializeUnit(Handle, Team, 1, Error)) return nullptr;
            ABoardTile* Tile = World->SpawnActor<ABoardTile>(); Tile->HexQ = Q; Tile->HexR = 0;
            Tile->TeamType = Team == EBattleTeam::Player ? EBoardTileTeam::Player : EBoardTileTeam::Enemy;
            Tile->SetActorLocation(FVector(Q * 500.f, 0.f, 0.f)); return Unit->PlaceOnTile(Tile) ? Unit : nullptr;
        }
        static UHeroGrowthPassiveSkill* Growth(ABattleUnitBase* Unit)
        {
            for (UUnitSkillBase* Skill : Unit->GetEquippedSkills())
                if (UHeroGrowthPassiveSkill* Result = Cast<UHeroGrowthPassiveSkill>(Skill)) return Result;
            return nullptr;
        }
        static FUnitDamageResult Damage(ABattleUnitBase* Attacker, ABattleUnitBase* Target, float Amount,
            EUnitDamageSource Source = EUnitDamageSource::BasicAttack)
        {
            FUnitDamageRequest Request; Request.Attacker = Attacker; Request.RawDamage = Amount;
            Request.Type = EUnitDamageType::TrueDamage; Request.Source = Source;
            return Target->ReceiveDamage(Request);
        }
        bool Restart()
        {
            const TArray<ABattleUnitBase*> Units = {Hero, Ally, Enemy};
            for (ABattleUnitBase* Unit : Units) Unit->StopCombat();
            for (ABattleUnitBase* Unit : Units) if (!Unit->ResetForRound()) return false;
            for (ABattleUnitBase* Unit : Units) Unit->StartCombat();
            return true;
        }
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroGrowthAssistTest, "ProjectA.Unit.HeroGrowth.AssistsAndDeduplication",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FHeroGrowthAssistTest::RunTest(const FString& Parameters)
{
    using namespace HeroGrowthTests;
    FFixture F; UHeroGrowthPassiveSkill* Growth = FFixture::Growth(F.Hero);
    if (!TestNotNull(TEXT("Growth instance"), Growth)) return false;
    FUnitDamageRequest Hit; Hit.Attacker = F.Hero; Hit.RawDamage = 10.f; Hit.Type = EUnitDamageType::TrueDamage;
    TestTrue(TEXT("First contribution applies"), F.Enemy->ReceiveDamage(Hit).bApplied);
    TestFalse(TEXT("Same damage request rejected"), F.Enemy->ReceiveDamage(Hit).bApplied);
    FFixture::Damage(F.Hero, F.Enemy, 10.f); FFixture::Damage(F.Hero, F.Enemy, 10.f);
    TestEqual(TEXT("Hits alone do not grant participation"), Growth->TotalParticipations, 0);
    FFixture::Damage(F.Ally, F.Enemy, 10000.f);
    TestEqual(TEXT("Ally finishing a contributed enemy grants exactly one"), Growth->TotalParticipations, 1);
    FFixture::Damage(F.Hero, F.Enemy, 10000.f);
    F.Enemy->OnUnitDied.Broadcast(F.Enemy);
    TestEqual(TEXT("Repeated damage/death signal cannot count again"), Growth->TotalParticipations, 1);
    TestTrue(TEXT("Next round restores same actors"), F.Restart());
    FFixture::Damage(F.Hero, F.Enemy, 10000.f);
    TestEqual(TEXT("Own killing blow is registered before death"), Growth->TotalParticipations, 2);
    TestEqual(TEXT("Ordinary Kill trigger does not also advance transient counter"), Growth->Counter, 0);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroGrowthEligibilityTest, "ProjectA.Unit.HeroGrowth.DamageEligibility",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FHeroGrowthEligibilityTest::RunTest(const FString& Parameters)
{
    using namespace HeroGrowthTests;
    {
        FFixture F; FFixture::Damage(F.Ally, F.Enemy, 10000.f);
        TestEqual(TEXT("No contribution means no credit"), FFixture::Growth(F.Hero)->TotalParticipations, 0);
    }
    {
        FFixture F; F.Enemy->AddShield(TEXT("Shield"), 100.f, 20.f);
        const FUnitDamageResult Result = FFixture::Damage(F.Hero, F.Enemy, 10.f);
        TestEqual(TEXT("Only shield damaged"), Result.HealthDamage, 0.f);
        FFixture::Damage(F.Ally, F.Enemy, 10000.f);
        TestEqual(TEXT("Real shield damage is a contribution"), FFixture::Growth(F.Hero)->TotalParticipations, 1);
    }
    {
        FFixture F;
        TestFalse(TEXT("Zero raw damage is rejected"), FFixture::Damage(F.Hero, F.Enemy, 0.f).bApplied);
        FUnitStatModifier Invulnerable; Invulnerable.DamageReduction = 1.f;
        F.Enemy->AddModifier(TEXT("Invulnerable"), Invulnerable, 20.f);
        TestEqual(TEXT("No real damage through full reduction"), FFixture::Damage(F.Hero, F.Enemy, 10.f).HealthDamage, 0.f);
        F.Enemy->RemoveEffect(TEXT("Invulnerable")); FFixture::Damage(F.Ally, F.Enemy, 10000.f);
        TestEqual(TEXT("Zero actual damage did not register"), FFixture::Growth(F.Hero)->TotalParticipations, 0);
    }
    {
        FFixture F; FFixture::Damage(F.Hero, F.Ally, 10.f); FFixture::Damage(F.Enemy, F.Ally, 10000.f);
        TestEqual(TEXT("Friendly damage cannot grant credit"), FFixture::Growth(F.Hero)->TotalParticipations, 0);
    }
    for (EUnitDamageSource Source : {EUnitDamageSource::Skill, EUnitDamageSource::Triggered, EUnitDamageSource::DamageOverTime})
    {
        FFixture F; FFixture::Damage(F.Hero, F.Enemy, 10.f, Source);
        FFixture::Damage(nullptr, F.Enemy, 10000.f);
        TestEqual(TEXT("Actual skill/proc/DoT damage grants credit even without a final attacker"), FFixture::Growth(F.Hero)->TotalParticipations, 1);
    }
    {
        FFixture First, Second;
        FFixture::Damage(First.Hero, Second.Enemy, 10.f); FFixture::Damage(Second.Ally, Second.Enemy, 10000.f);
        TestEqual(TEXT("Different worlds cannot share contribution"), FFixture::Growth(First.Hero)->TotalParticipations, 0);
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroGrowthRoundsTest, "ProjectA.Unit.HeroGrowth.RoundRetentionAndGenerations",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FHeroGrowthRoundsTest::RunTest(const FString& Parameters)
{
    using namespace HeroGrowthTests;
    {
        FFixture F; UHeroGrowthPassiveSkill* Growth = FFixture::Growth(F.Hero);
        FFixture::Damage(F.Hero, F.Enemy, 10000.f);
        TestTrue(TEXT("Round restart"), F.Restart());
        TestTrue(TEXT("Same owned skill instance survives round transition"), Growth == FFixture::Growth(F.Hero));
        TestEqual(TEXT("Progress survives stop/reset/start"), Growth->TotalParticipations, 1);
        FFixture::Damage(F.Ally, F.Enemy, 10000.f);
        TestEqual(TEXT("Old round's contribution did not carry over"), Growth->TotalParticipations, 1);
        TestTrue(TEXT("Another restart"), F.Restart());
        FFixture::Damage(F.Hero, F.Enemy, 10.f); FFixture::Damage(F.Ally, F.Enemy, 10000.f);
        TestEqual(TEXT("Same actor's new life can grant new credit"), Growth->TotalParticipations, 2);
    }
    {
        FFixture F; FFixture::Damage(F.Hero, F.Enemy, 10.f);
        F.Hero->StopCombat(); F.Hero->ResetForRound(); F.Hero->StartCombat();
        FFixture::Damage(F.Ally, F.Enemy, 10000.f);
        TestEqual(TEXT("Contributor's old combat generation cannot claim a later death"), FFixture::Growth(F.Hero)->TotalParticipations, 0);
    }
    {
        FFixture F; FFixture::Damage(F.Hero, F.Enemy, 10.f);
        F.Enemy->StopCombat(); F.Enemy->ResetForRound(); F.Enemy->StartCombat();
        FFixture::Damage(F.Ally, F.Enemy, 10000.f);
        TestEqual(TEXT("Victim reset discards old life contributions"), FFixture::Growth(F.Hero)->TotalParticipations, 0);
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroGrowthDeathTimingTest, "ProjectA.Unit.HeroGrowth.DeathTimingAndDeadContributor",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FHeroGrowthDeathTimingTest::RunTest(const FString& Parameters)
{
    using namespace HeroGrowthTests;
    {
        FFixture F; FFixture::Damage(F.Hero, F.Enemy, 10.f);
        UUnitSkillTestDeathObserver* Observer = NewObject<UUnitSkillTestDeathObserver>(F.World);
        Observer->UnitToStop = F.Hero;
        F.Enemy->OnUnitDied.AddDynamic(Observer, &UUnitSkillTestDeathObserver::OnDeath);
        FFixture::Damage(F.Ally, F.Enemy, 10000.f);
        TestFalse(TEXT("External death listener stopped the contributor"), F.Hero->bInCombat);
        TestEqual(TEXT("Credit committed before external round-stop callback"), FFixture::Growth(F.Hero)->TotalParticipations, 1);
    }
    {
        FFixture F; FFixture::Damage(F.Hero, F.Enemy, 10.f); FFixture::Damage(F.Enemy, F.Hero, 10000.f);
        TestTrue(TEXT("Contributor died"), F.Hero->bIsDead);
        FFixture::Damage(F.Ally, F.Enemy, 10000.f);
        TestEqual(TEXT("Dead contributor keeps credit while same combat continues"), FFixture::Growth(F.Hero)->TotalParticipations, 1);
        TestTrue(TEXT("Dead hero recovers"), F.Restart());
        TestEqual(TEXT("Death and recovery preserve progress"), FFixture::Growth(F.Hero)->TotalParticipations, 1);
    }
    {
        FFixture F; FFixture::Damage(F.Hero, F.Enemy, 10.f); F.Hero->StopCombat();
        FFixture::Damage(F.Ally, F.Enemy, 10000.f);
        TestEqual(TEXT("Leaving combat removes entitlement to later deaths"), FFixture::Growth(F.Hero)->TotalParticipations, 0);
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroGrowthCompositionTest, "ProjectA.Unit.HeroGrowth.InstanceIsolationAndActiveComposition",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FHeroGrowthCompositionTest::RunTest(const FString& Parameters)
{
    using namespace HeroGrowthTests;
    {
        FFixture F; F.Enemy->CurrentHP = 50.f; F.Hero->CurrentHP = 100.f;
        F.Hero->CurrentTarget = F.Enemy;
        F.Hero->GainMana(50.f); TestTrue(TEXT("Hero active starts with passive equipped"), F.Hero->TryCastSkill());
        const int32 CastId = F.Hero->ActiveActionId;
        TestTrue(TEXT("Direct skill killing hit"), F.Hero->CommitSkillEffect(CastId)); F.Hero->FinishAction(CastId);
        TestTrue(TEXT("Direct skill kills without a basic attack"), F.Enemy->bIsDead);
        TestEqual(TEXT("Active lifesteal preserved"), F.Hero->CurrentHP, 110.f);
        TestEqual(TEXT("Passive awards exactly two credits for a direct hero skill kill"), FFixture::Growth(F.Hero)->TotalParticipations, 2);
    }
    {
        FFixture F; FUnitDefinition Row = FFixture::Data(true); Row.SkillClasses = {UHeroGrowthPassiveSkill::StaticClass()};
        ABattleUnitBase* Other = F.Spawn(TEXT("Other"), Row, EBattleTeam::Player, -2);
        if (!TestNotNull(TEXT("Other hero"), Other)) return false;
        Other->StartCombat();
        TestFalse(TEXT("Passive-only hero does not use mana"), Other->UsesMana());
        FFixture::Damage(F.Hero, F.Enemy, 10.f); FFixture::Damage(Other, F.Enemy, 10.f);
        FFixture::Damage(F.Ally, F.Enemy, 10000.f);
        TestEqual(TEXT("First hero credited"), FFixture::Growth(F.Hero)->TotalParticipations, 1);
        TestEqual(TEXT("Second hero credited independently"), FFixture::Growth(Other)->TotalParticipations, 1);
        ABattleUnitBase* Next = F.Spawn(TEXT("NextEnemy"), FFixture::Data(), EBattleTeam::Enemy, 2);
        if (!TestNotNull(TEXT("Next enemy"), Next)) return false;
        Next->StartCombat(); FFixture::Damage(Other, Next, 10.f); FFixture::Damage(F.Ally, Next, 10000.f);
        TestEqual(TEXT("Other progress stays independent"), FFixture::Growth(Other)->TotalParticipations, 2);
        TestEqual(TEXT("First hero did not gain unearned progress"), FFixture::Growth(F.Hero)->TotalParticipations, 1);
        TestEqual(TEXT("Shared class defaults stay unchanged"), GetDefault<UHeroGrowthPassiveSkill>()->TotalParticipations, 0);
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroGrowthReadinessTest, "ProjectA.Unit.HeroGrowth.ConfigurationAndFreshIdentity",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FHeroGrowthReadinessTest::RunTest(const FString& Parameters)
{
    using namespace HeroGrowthTests;
    FFixture F; UHeroGrowthPassiveSkill* Growth = FFixture::Growth(F.Hero);
    TestFalse(TEXT("Unset threshold does not invent a design value"), Growth->IsEvolutionReady());
    Growth->RequiredParticipations = 1;
    TestFalse(TEXT("No credit, not ready"), Growth->IsEvolutionReady());
    FFixture::Damage(F.Hero, F.Enemy, 10000.f);
    TestTrue(TEXT("Configured threshold can be queried"), Growth->IsEvolutionReady());
    TestEqual(TEXT("Readiness does not apply evolved stats"), F.Hero->Definition.BaseStats.MaxHealth, 500.f);
    TestEqual(TEXT("Readiness does not alter active ratio"), CastChecked<UHeroStrikeSkill>(F.Hero->GetEquippedSkills()[0])->AttackDamageRatio, 2.f);
    Growth->RequiredParticipations = 0;
    TestFalse(TEXT("Zero disables readiness, preserving count"), Growth->IsEvolutionReady());
    TestEqual(TEXT("Editing threshold does not reset progress"), Growth->TotalParticipations, 1);
    F.Hero->StopCombat();
    FDataTableRowHandle Handle; Handle.DataTable = F.Table; Handle.RowName = TEXT("Hero"); FString Error;
    TestTrue(TEXT("Explicit initialization creates a fresh identity"), F.Hero->InitializeUnit(Handle, EBattleTeam::Player, 1, Error));
    TestEqual(TEXT("Fresh skill starts at zero, not copied from prior identity"), FFixture::Growth(F.Hero)->TotalParticipations, 0);
    return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroTwoStageEvolutionTest, "ProjectA.Unit.HeroGrowth.TwoStageRowsAndEquipment",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FHeroTwoStageEvolutionTest::RunTest(const FString& Parameters)
{
    using namespace HeroGrowthTests;
    FFixture F;
    auto* Growth = FFixture::Growth(F.Hero); F.Hero->bIsPartyHero = true;
    const uint64 SavedFrame = GFrameCounter;
    ON_SCOPE_EXIT { GFrameCounter = SavedFrame; };
    Growth->NextUnitRow = TEXT("Warrior"); Growth->RequiredParticipations = 1;
    FUnitDefinition Warrior = FFixture::Data(true);
    Warrior.BaseStats.MaxHealth = 700; Warrior.BaseStats.AttackDamage = 60; Warrior.BaseStats.StartMana = 15;
    Warrior.SkillClasses = {UHeroStrikeSkill::StaticClass(), UHeroFinalGrowthPassiveSkill::StaticClass()};
    F.Table->AddRow(TEXT("Warrior"), Warrior);
    auto Final = Warrior; Final.BaseStats.MaxHealth = 1000; Final.SkillClasses = {UHeroStrikeSkill::StaticClass()};
    F.Table->AddRow(TEXT("BlackKnight"), Final); F.Table->AddRow(TEXT("RuneKnight"), Final);
    // 기존 방식대로 직접 막타가 아닌 처치 관여로 진화 조건을 달성한다.
    FFixture::Damage(F.Hero, F.Enemy, 10); FFixture::Damage(F.Ally, F.Enemy, 10000);
    TestEqual(TEXT("Assist is recorded outside the replaceable passive"), F.Hero->HeroEvolution->TotalParticipations, 1);
    F.Hero->StopCombat();
    if (!TestTrue(TEXT("Hero is restored to its preparation tile"), F.Hero->ResetForRound())) return false;
    FUnitStatModifier Equipment; Equipment.AttackDamage = 12;
    F.Hero->ApplyUpgrade(TEXT("ShopEquipment"), Equipment);
    F.Hero->EquipmentQuery.BindLambda([] { return TArray<FName>{TEXT("Sword")}; });
    const auto Position = F.Hero->GetActorTransform(); auto* Tile = F.Hero->CurrentTile.Get();
    if (!TestNotNull(TEXT("Hero has a preparation tile"), Tile)) return false;
    auto* Evolution = F.Hero->HeroEvolution.Get();
    TestTrue(TEXT("Ready first stage begins"), Evolution->BeginEvolution(0));
    TestEqual(TEXT("Form does not change before exit finishes"), F.Hero->UnitID, FName(TEXT("Hero")));
    F.World->GetTimerManager().Tick(.1f);
    TestEqual(TEXT("Intermediate DT row replaces the form"), F.Hero->UnitID, FName(TEXT("Warrior")));
    auto* FinalGrowth = Cast<UHeroFinalGrowthPassiveSkill>(FFixture::Growth(F.Hero));
    if (!TestNotNull(TEXT("Intermediate form has its own passive"), FinalGrowth)) return false;
    TestEqual(TEXT("Cumulative credit survives passive replacement"), FinalGrowth->TotalParticipations, 1);
    TestTrue(TEXT("Actor and tile remain reciprocal"), F.Hero->CurrentTile == Tile && Tile->OccupiedUnit == F.Hero);
    TestTrue(TEXT("Transform remains unchanged"), F.Hero->GetActorTransform().Equals(Position));
    TestEqual(TEXT("Equipped modifier survives row change"), F.Hero->FinalStats.AttackDamage, 72.f);
    TestEqual(TEXT("Equipped item IDs survive row change"), F.Hero->GetEquippedItems().Num(), 1);
    TestEqual(TEXT("New form starts at full health"), F.Hero->CurrentHP, F.Hero->FinalStats.MaxHealth);
    TestEqual(TEXT("New form uses its starting mana"), F.Hero->CurrentMana, 15.f);
    FinalGrowth->NextUnitRow = TEXT("BlackKnight"); FinalGrowth->AlternateUnitRow = TEXT("RuneKnight");
    FinalGrowth->RequiredParticipations = 2; FinalGrowth->TotalParticipations = 2; Evolution->RecordParticipation(2);
    TestEqual(TEXT("Final stage offers two forms"), Evolution->GetEvolutionOptions().Num(), 2);
    TestFalse(TEXT("Invalid final choice rejected"), Evolution->BeginEvolution(2));
    TestEqual(TEXT("Rejected choice keeps current form"), F.Hero->UnitID, FName(TEXT("Warrior")));
    TestTrue(TEXT("Second choice begins"), Evolution->BeginEvolution(1));
    ++GFrameCounter;
    F.World->GetTimerManager().Tick(.1f);
    TestEqual(TEXT("Selected final form applied"), F.Hero->UnitID, FName(TEXT("RuneKnight")));
    TestNull(TEXT("Final form needs no growth passive"), FFixture::Growth(F.Hero));
    TestFalse(TEXT("Final form cannot evolve again"), Evolution->IsEvolutionPending());
    TestEqual(TEXT("Growth record remains available after final evolution"), Evolution->TotalParticipations, 2);
    TestEqual(TEXT("Equipment survives both evolutions"), F.Hero->FinalStats.AttackDamage, 72.f);
    return true;
}
#endif
