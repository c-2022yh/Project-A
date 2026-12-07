#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "../Skills/HeroStrikeSkill.h"
#include "../Skills/HeroGrowthPassiveSkill.h"
#include "../Skills/HeroEvolutionComponent.h"
#include "../UI/SkillTooltipFormatter.h"
#include "UnitSkillTestTypes.h"
#include "../BattleUnitBase.h"
#include "../BoardTile.h"
#include "../Presentation/SkillPresentationComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Engine/DataTable.h"
#include "Engine/SkeletalMesh.h"
#include "Animation/Skeleton.h"
#include "Components/SkeletalMeshComponent.h"

namespace HeroStrikeTests
{
    struct FFixture
    {
        UWorld* World = nullptr;
        UDataTable* Table = nullptr;
        ABattleUnitBase* Hero = nullptr;
        ABattleUnitBase* Enemy = nullptr;
        FFixture(int32 Stars = 1, bool bCritical = false, bool bProjectile = false, float Speed = 1000.f,
            float BasicRatio = 1.f, float BasicFlat = 0.f, bool bGrowth = false,
            TSubclassOf<UHeroStrikeSkill> StrikeClass = UHeroStrikeSkill::StaticClass(),
            TSubclassOf<UHeroGrowthPassiveSkill> GrowthClass = UHeroGrowthPassiveSkill::StaticClass())
        {
            World = UWorld::CreateWorld(EWorldType::Game, false);
            GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
            Table = NewObject<UDataTable>(World); Table->RowStruct = FUnitDefinition::StaticStruct();
            FUnitDefinition Data;
            Data.BaseStats.MaxHealth = 500.f; Data.BaseStats.AttackDamage = 40.f;
            Data.BaseStats.AbilityPower = 100.f; Data.BaseStats.AttackSpeed = 0.75f;
            Data.BaseStats.AttackRange = bProjectile ? 4 : 1; Data.BaseStats.MovementSpeed = 0.f;
            Data.BaseStats.MaxMana = 50.f; Data.BaseStats.CriticalChance = bCritical ? 1.f : 0.f;
            Data.SkillClasses = {StrikeClass};
            if (bGrowth) Data.SkillClasses.Add(GrowthClass);
            Data.BasicAttack.Delivery = bProjectile ? EUnitAttackDelivery::Projectile : EUnitAttackDelivery::Melee;
            Data.BasicAttack.ProjectileSpeed = Speed; Data.BasicAttack.ProjectileMaxLifetime = 20.f;
            Data.BasicAttack.AttackDamageRatio = BasicRatio; Data.BasicAttack.FlatDamage = BasicFlat;
            Hero = Spawn(TEXT("Hero"), Data, EBattleTeam::Player, 0);
            FUnitDefinition Target; Target.BaseStats.MaxHealth = 1000.f;
            Target.BaseStats.MovementSpeed = 0.f; Target.BaseStats.CriticalChance = 0.f;
            Enemy = Spawn(TEXT("Enemy"), Target, EBattleTeam::Enemy, 1);
            if (Hero && Enemy)
            {
                Hero->SetStarLevel(Stars); Hero->SetCombatRoster({Hero, Enemy}); Enemy->SetCombatRoster({Hero, Enemy});
                Hero->StartCombat(); Enemy->StartCombat(); Hero->CurrentHP = 100.f;
            }
        }
        ~FFixture() { World->BeginTearingDown(); GEngine->DestroyWorldContext(World); World->DestroyWorld(false); }
        ABattleUnitBase* Spawn(FName Name, const FUnitDefinition& Data, EBattleTeam Team, int32 Q)
        {
            Table->AddRow(Name, Data);
            ABattleUnitBase* Unit = World->SpawnActor<ABattleUnitBase>();
            FDataTableRowHandle Handle; Handle.DataTable = Table; Handle.RowName = Name; FString Error;
            if (!Unit->InitializeUnit(Handle, Team, 1, Error)) return nullptr;
            ABoardTile* Tile = World->SpawnActor<ABoardTile>(); Tile->HexQ = Q; Tile->HexR = 0;
            Tile->TeamType = Team == EBattleTeam::Player ? EBoardTileTeam::Player : EBoardTileTeam::Enemy;
            Tile->SetActorLocation(FVector(Q * 500.f, 0.f, 0.f));
            return Unit->PlaceOnTile(Tile) ? Unit : nullptr;
        }
        UHeroStrikeSkill* Skill() const { return Cast<UHeroStrikeSkill>(Hero->GetEquippedSkills()[0]); }
        bool Begin()
        {
            Hero->CurrentTarget = Enemy; Hero->GainMana(50.f);
            return Hero->TryCastSkill();
        }
        bool Strike()
        {
            if (!Begin()) return false;
            const int32 Id = Hero->ActiveActionId;
            const bool bApplied = Hero->CommitSkillEffect(Id);
            Hero->FinishAction(Id);
            return bApplied;
        }
        bool BasicHit()
        {
            Hero->CurrentTarget = Enemy;
            if (Hero->ActionState == EUnitActionState::Idle && !Hero->TryBasicAttack()) return false;
            const int32 Id = Hero->ActiveActionId;
            const bool bApplied = Hero->CommitAttackHit(Id); Hero->FinishAction(Id);
            return bApplied;
        }
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroStrikeEvolutionTest, "ProjectA.Unit.HeroStrike.EvolutionAfterPreparation",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FHeroStrikeEvolutionTest::RunTest(const FString& Parameters)
{
    using namespace HeroStrikeTests;
    FFixture F(1, false, false, 1000.f, 1.f, 0.f, true);
    if (!F.Hero || !F.Enemy) return false;
    auto* Growth = Cast<UHeroGrowthPassiveSkill>(F.Hero->GetEquippedSkills()[1]);
    if (!TestNotNull(TEXT("Growth skill"), Growth)) return false;
    Growth->RequiredParticipations = 1;
    USkeleton* Skeleton = NewObject<USkeleton>(F.World);
    USkeletalMesh* ApprenticeMesh = NewObject<USkeletalMesh>(F.World);
    USkeletalMesh* EvolvedMesh = NewObject<USkeletalMesh>(F.World);
    ApprenticeMesh->SetSkeleton(Skeleton);
    EvolvedMesh->SetSkeleton(Skeleton);
    F.Hero->Definition.Visuals.SkeletalMesh = ApprenticeMesh;
    Growth->EvolvedSkeletalMesh = EvolvedMesh;
    F.Hero->ApplyVisuals();
    TestTrue(TEXT("The basic mesh is used before evolution"), F.Hero->Body->GetSkeletalMeshAsset() == ApprenticeMesh);

    TestTrue(TEXT("Normal direct strike"), F.Strike());
    TestEqual(TEXT("Normal strike uses 200% AD"), F.Enemy->CurrentHP, 920.f);
    FUnitDamageRequest Finisher;
    Finisher.Attacker = F.Hero;
    Finisher.RawDamage = 10000.f;
    Finisher.Type = EUnitDamageType::TrueDamage;
    TestTrue(TEXT("Kill reaches threshold"), F.Enemy->ReceiveDamage(Finisher).bKilled);
    TestTrue(TEXT("Growth is ready"), Growth->IsEvolutionReady());
    TestFalse(TEXT("Cannot evolve during combat"), F.Hero->PrepareSkillsForRound());
    F.Hero->StopCombat();
    F.Enemy->StopCombat();
    TestFalse(TEXT("Settlement stop preserves the pending evolution"), Growth->bEvolved);
    if (!TestTrue(TEXT("Hero resets into preparation"), F.Hero->ResetForRound())
        || !TestTrue(TEXT("Enemy resets into preparation"), F.Enemy->ResetForRound())) return false;
    TestTrue(TEXT("Preparation advances evolution"), Growth->bEvolved);
    TestTrue(TEXT("Preparation applies the evolved mesh"), F.Hero->Body->GetSkeletalMeshAsset() == EvolvedMesh);
    TestTrue(TEXT("The source visual definition still holds the apprentice mesh"), F.Hero->Definition.Visuals.SkeletalMesh == ApprenticeMesh);
    USkeletalMesh* Incompatible = NewObject<USkeletalMesh>(F.World);
    Incompatible->SetSkeleton(NewObject<USkeleton>(F.World));
    Growth->EvolvedSkeletalMesh = Incompatible;
    F.Hero->ApplyVisuals();
    TestTrue(TEXT("An incompatible override falls back to the basic mesh"), F.Hero->Body->GetSkeletalMeshAsset() == ApprenticeMesh);
    Growth->EvolvedSkeletalMesh = EvolvedMesh;
    F.Hero->ApplyVisuals();
    TestTrue(TEXT("Visual refresh restores the evolved mesh"), F.Hero->Body->GetSkeletalMeshAsset() == EvolvedMesh);
    TestFalse(TEXT("Repeated preparation does not evolve again"), F.Hero->PrepareSkillsForRound());

    F.Hero->StartCombat(); F.Enemy->StartCombat();
    F.Hero->CurrentHP = 100.f;
    TestTrue(TEXT("Evolved direct strike"), F.Strike());
    TestEqual(TEXT("Evolved strike uses 300% AD"), F.Enemy->CurrentHP, 880.f);
    TestEqual(TEXT("Same 20% lifesteal uses evolved health damage"), F.Hero->CurrentHP, 124.f);
    return true;
}


IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroStrikeDamageTest, "ProjectA.Unit.HeroStrike.DamageCriticalAndHealing",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FHeroStrikeDamageTest::RunTest(const FString& Parameters)
{
    using namespace HeroStrikeTests;
    for (int32 Stars : {1, 2})
    for (bool bCritical : {false, true})
    {
        FFixture F(Stars, bCritical);
        if (!F.Hero || !F.Enemy) return false;
        TestTrue(TEXT("Direct skill lands"), F.Strike());
        const float Expected = (Stars == 1 ? 40.f : 72.f) * 2.f * (bCritical ? 1.5f : 1.f);
        TestEqual(TEXT("Direct AD ratio and critical apply once"), F.Enemy->CurrentHP, 1000.f - Expected);
        TestEqual(TEXT("Actual damage heals"), F.Hero->CurrentHP, 100.f + Expected * 0.2f);
        TestEqual(TEXT("Skill does not count as a basic attack"), F.Hero->BasicAttackCount, 0);
        TestEqual(TEXT("Skill hit does not grant basic attack mana"), F.Hero->CurrentMana, 0.f);
        TestFalse(TEXT("No next-basic enhancement remains"), F.Hero->HasArmedBasicAttack(F.Skill()));
    }
    FFixture F(1, false, false, 1000.f, 1.5f, 100.f);
    TestTrue(TEXT("Skill ignores basic damage formula"), F.Strike());
    TestEqual(TEXT("Skill deals AD 200 percent"), F.Enemy->CurrentHP, 920.f);
    TestTrue(TEXT("Next basic remains ordinary"), F.BasicHit());
    TestEqual(TEXT("Ordinary basic formula unchanged"), F.Enemy->CurrentHP, 760.f);
    TestEqual(TEXT("Ordinary basic has no skill lifesteal"), F.Hero->CurrentHP, 116.f);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroStrikeActualDamageTest, "ProjectA.Unit.HeroStrike.MitigationShieldAndOverkill",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FHeroStrikeActualDamageTest::RunTest(const FString& Parameters)
{
    using namespace HeroStrikeTests;
    {
        FFixture F; F.Enemy->Definition.BaseStats.Armor = 100.f; F.Enemy->RecalculateStats();
        FUnitStatModifier Reduction; Reduction.DamageReduction = 0.5f;
        F.Enemy->AddModifier(TEXT("Reduction"), Reduction, 20.f); F.Enemy->AddShield(TEXT("Shield"), 10.f, 20.f);
        TestTrue(TEXT("Direct hit against resistance and shield"), F.Strike());
        TestEqual(TEXT("80 raw becomes 10 health damage"), F.Enemy->CurrentHP, 990.f);
        TestEqual(TEXT("Healing excludes mitigation and shield"), F.Hero->CurrentHP, 102.f);
    }
    {
        FFixture F; F.Enemy->AddShield(TEXT("Shield"), 200.f, 20.f);
        TestTrue(TEXT("Direct shield hit"), F.Strike());
        TestEqual(TEXT("Shield absorbs all damage"), F.Enemy->CurrentHP, 1000.f);
        TestEqual(TEXT("No healing from shield damage"), F.Hero->CurrentHP, 100.f);
    }
    {
        FFixture F; F.Enemy->CurrentHP = 5.f; TestTrue(TEXT("Killing blow"), F.Strike());
        TestTrue(TEXT("Target died"), F.Enemy->bIsDead);
        TestEqual(TEXT("Only actual five health damage heals"), F.Hero->CurrentHP, 101.f);
    }
    {
        FFixture F; F.Hero->CurrentHP = 499.f; TestTrue(TEXT("Near-full healing"), F.Strike());
        TestEqual(TEXT("Healing capped"), F.Hero->CurrentHP, 500.f);
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroStrikeCancelTest, "ProjectA.Unit.HeroStrike.CancellationAndDuplicateNotify",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FHeroStrikeCancelTest::RunTest(const FString& Parameters)
{
    using namespace HeroStrikeTests;
    FFixture F; if (!F.Hero || !F.Enemy) return false;
    TestTrue(TEXT("Begin strike"), F.Begin()); const int32 Id = F.Hero->ActiveActionId;
    TestEqual(TEXT("No damage before hit"), F.Enemy->CurrentHP, 1000.f);
    FUnitStatModifier Stun; Stun.bStun = true; F.Hero->AddModifier(TEXT("Stun"), Stun, 2.f);
    TestFalse(TEXT("Cancelled skill notify rejected"), F.Hero->CommitSkillEffect(Id));
    F.Skill()->Execute(F.Enemy, Id);
    TestEqual(TEXT("No late damage after cancellation"), F.Enemy->CurrentHP, 1000.f);
    TestFalse(TEXT("Cancellation never arms next basic"), F.Hero->HasArmedBasicAttack(F.Skill()));
    F.Hero->RemoveEffect(TEXT("Stun"));
    TestTrue(TEXT("Fresh cast"), F.Begin()); const int32 NewId = F.Hero->ActiveActionId;
    TestFalse(TEXT("Stale action ID rejected"), F.Hero->CommitSkillEffect(Id));
    TestTrue(TEXT("New notify lands"), F.Hero->CommitSkillEffect(NewId));
    TestFalse(TEXT("Duplicate notify rejected"), F.Hero->CommitSkillEffect(NewId));
    F.Skill()->Execute(F.Enemy, NewId);
    TestEqual(TEXT("One damage application"), F.Enemy->CurrentHP, 920.f);
    TestEqual(TEXT("One heal application"), F.Hero->CurrentHP, 116.f);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroStrikeLifecycleTest, "ProjectA.Unit.HeroStrike.DeathAndRoundReset",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FHeroStrikeLifecycleTest::RunTest(const FString& Parameters)
{
    using namespace HeroStrikeTests;
    FFixture F; TestTrue(TEXT("Begin before death"), F.Begin()); const int32 Id = F.Hero->ActiveActionId;
    FUnitDamageRequest Lethal; Lethal.Attacker = F.Enemy; Lethal.RawDamage = 10000.f;
    F.Hero->ReceiveDamage(Lethal);
    TestFalse(TEXT("Dead caster cannot finish skill"), F.Hero->CommitSkillEffect(Id));
    TestEqual(TEXT("No posthumous hit"), F.Enemy->CurrentHP, 1000.f);
    F.Hero->StopCombat(); F.Enemy->StopCombat();
    TestTrue(TEXT("Hero resets"), F.Hero->ResetForRound()); TestTrue(TEXT("Enemy resets"), F.Enemy->ResetForRound());
    F.Hero->StartCombat(); F.Enemy->StartCombat(); F.Hero->CurrentHP = 100.f;
    TestTrue(TEXT("Ordinary attack after reset"), F.BasicHit());
    TestEqual(TEXT("No stale enhancement"), F.Enemy->CurrentHP, 960.f);
    TestEqual(TEXT("No stale lifesteal"), F.Hero->CurrentHP, 100.f);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroStrikeTargetTest, "ProjectA.Unit.HeroStrike.TargetAndMeleeRange",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FHeroStrikeTargetTest::RunTest(const FString& Parameters)
{
    using namespace HeroStrikeTests;
    {
        FFixture F; TestTrue(TEXT("Begin before target moves"), F.Begin()); const int32 Id = F.Hero->ActiveActionId;
        F.Enemy->CurrentTile->HexQ = 3;
        TestTrue(TEXT("Swing commits but misses moved target"), F.Hero->CommitSkillEffect(Id));
        TestEqual(TEXT("Target out of melee range takes no damage"), F.Enemy->CurrentHP, 1000.f);
        TestEqual(TEXT("Miss has no heal"), F.Hero->CurrentHP, 100.f);
        TestFalse(TEXT("Miss does not enhance another basic"), F.Hero->HasArmedBasicAttack(F.Skill()));
    }
    {
        FFixture F; TestTrue(TEXT("Begin before target death"), F.Begin()); const int32 Id = F.Hero->ActiveActionId;
        FUnitDamageRequest Kill; Kill.RawDamage = 10000.f; F.Enemy->ReceiveDamage(Kill);
        TestFalse(TEXT("Dead target cannot receive skill"), F.Hero->CommitSkillEffect(Id));
        TestEqual(TEXT("No heal for dead target"), F.Hero->CurrentHP, 100.f);
    }
    {
        FFixture F(1, false, true, 100.f);
        TestTrue(TEXT("Direct skill independent of projectile basic"), F.Strike());
        TestEqual(TEXT("Skill hits immediately at commit, no basic projectile"), F.Enemy->CurrentHP, 920.f);
        F.Hero->FinishAction(F.Hero->ActiveActionId);
        F.Enemy->CurrentTile->HexQ = 3; F.Hero->GainMana(50.f);
        TestFalse(TEXT("Basic projectile range does not extend skill range"), F.Hero->TryCastSkill());
        TestEqual(TEXT("Invalid cast preserves mana"), F.Hero->CurrentMana, 50.f);
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroStrikeSettingsTest, "ProjectA.Unit.HeroStrike.SettingsAndTimerCast",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FHeroStrikeSettingsTest::RunTest(const FString& Parameters)
{
    using namespace HeroStrikeTests;
    FFixture F; TestTrue(TEXT("Timer cast starts"), F.Begin());
    F.Hero->Tick(0.19f); TestEqual(TEXT("No early damage"), F.Enemy->CurrentHP, 1000.f);
    F.Hero->Tick(0.02f); TestEqual(TEXT("Timer directly deals damage"), F.Enemy->CurrentHP, 920.f);
    TestFalse(TEXT("Timer does not arm basic"), F.Hero->HasArmedBasicAttack(F.Skill()));
    F.Hero->FinishAction(F.Hero->ActiveActionId);
    F.Skill()->AttackDamageRatio = 3.f; F.Skill()->HealthDamageHealRatio = 0.5f;
    F.Skill()->CastSeconds = 0.4f;
    TestEqual(TEXT("Cast setting remains editable"), F.Skill()->BuildSettings().CastSeconds, 0.4f);
    TestTrue(TEXT("Begin tuned strike"), F.Begin());
    F.Skill()->HealthDamageHealRatio = 1.f;
    TestTrue(TEXT("Tuned strike commits"), F.Hero->CommitSkillEffect(F.Hero->ActiveActionId));
    TestEqual(TEXT("Tuned skill deals AD 300 percent"), F.Enemy->CurrentHP, 800.f);
    TestEqual(TEXT("Heal ratio captured at cast start"), F.Hero->CurrentHP, 176.f);
    F.Hero->FinishAction(F.Hero->ActiveActionId);
    TestEqual(TEXT("CDO is unchanged"), GetDefault<UHeroStrikeSkill>()->AttackDamageRatio, 2.f);
    F.Skill()->AttackDamageRatio = 0.f;
    TestFalse(TEXT("Invalid ratio rejected before mana consumption"), F.Begin());
    TestEqual(TEXT("Invalid cast preserves mana"), F.Hero->CurrentMana, 50.f);
    return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroAreaStrikeTest, "ProjectA.Unit.HeroStrike.AreaDamageAndPrimaryHealing",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FHeroAreaStrikeTest::RunTest(const FString& Parameters)
{
    using namespace HeroStrikeTests;
    FFixture F(1,false,false,1000,1,0,false,UHeroAreaStrikeSkill::StaticClass());
    FUnitDefinition EnemyData;EnemyData.BaseStats.MaxHealth=1000;EnemyData.BaseStats.MovementSpeed=0;
    auto* Near=F.Spawn(TEXT("Near"),EnemyData,EBattleTeam::Enemy,2);
    auto* Far=F.Spawn(TEXT("Far"),EnemyData,EBattleTeam::Enemy,3);
    auto* Ally=F.Spawn(TEXT("Ally"),EnemyData,EBattleTeam::Player,2);
    TArray<ABattleUnitBase*> Units={F.Hero,F.Enemy,Near,Far,Ally};
    for (auto* Unit:Units) Unit->StopCombat();
    for (auto* Unit:Units) {Unit->SetCombatRoster(Units);Unit->ResetForRound();Unit->StartCombat();}
    F.Hero->CurrentHP=100;
    auto* Area=CastChecked<UHeroAreaStrikeSkill>(F.Skill());
    TestTrue(TEXT("Area cast begins"),F.Begin());const int32 Id=F.Hero->ActiveActionId;
    Area->SplashDamageRatio=1.f; // 시전 중 바꿔도 이미 시작한 타격은 50%를 사용한다.
    TestTrue(TEXT("Area cast hits"),F.Hero->CommitSkillEffect(Id));
    TestEqual(TEXT("Primary receives 200 percent AD plus 100 percent AP"),F.Enemy->CurrentHP,820.f);
    TestEqual(TEXT("Adjacent enemy receives half of both damage types"),Near->CurrentHP,910.f);
    TestEqual(TEXT("Outside enemy is untouched"),Far->CurrentHP,1000.f);
    TestEqual(TEXT("Allies inside radius are untouched"),Ally->CurrentHP,1000.f);
    TestEqual(TEXT("Only primary combined health damage heals"),F.Hero->CurrentHP,136.f);
    TestFalse(TEXT("Duplicate notify is rejected"),F.Hero->CommitSkillEffect(Id));
    TestEqual(TEXT("Duplicate notify cannot apply splash again"),Near->CurrentHP,910.f);
    Area->SplashDamageRatio=.5f;
    const FString Tooltip=SkillTooltipFormatter::Format(F.Hero,Area,Area->Description.ToString());
    TestFalse(TEXT("Area tooltip resolves its placeholders"),Tooltip.Contains(TEXT("{")));
    TestTrue(TEXT("Tooltip shows physical and magical damage and double kill credit"),Tooltip.Contains(TEXT("80"))&&Tooltip.Contains(TEXT("100"))&&Tooltip.Contains(TEXT("총 2회")));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroHybridDamageTest, "ProjectA.Unit.HeroStrike.HybridMitigationAndMagicKill",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FHeroHybridDamageTest::RunTest(const FString& Parameters)
{
    using namespace HeroStrikeTests;
    for (const float MR : {0.f, 100.f})
    {
        FFixture F(1,false,false,1000,1,0,false,UHeroAreaStrikeSkill::StaticClass());
        auto* Area=CastChecked<UHeroAreaStrikeSkill>(F.Skill());
        Area->AbilityPowerRatio=2.f;
        F.Enemy->FinalStats.Armor=100.f; F.Enemy->FinalStats.MagicResistance=MR;
        TestTrue(TEXT("Hybrid cast starts"),F.Begin());
        Area->AbilityPowerRatio=9.f; // 시작한 시전의 계수는 고정한다.
        TestTrue(TEXT("Hybrid impact commits"),F.Hero->CommitSkillEffect(F.Hero->ActiveActionId));
        const float Expected=MR==0.f?240.f:140.f;
        TestEqual(TEXT("AD damage uses armor; AP damage uses magic resistance"),F.Enemy->CurrentHP,1000.f-Expected);
        TestEqual(TEXT("Both primary health damage components heal"),F.Hero->CurrentHP,100.f+Expected*.2f);
        TestFalse(TEXT("Duplicate hybrid notify is rejected"),F.Hero->CommitSkillEffect(F.Hero->ActiveActionId));
    }
    {
        FFixture F(1,false,false,1000,1,0,true,UHeroAreaStrikeSkill::StaticClass());
        F.Enemy->CurrentHP=120.f;
        TestTrue(TEXT("Magic component finishes target surviving physical hit"),F.Strike());
        TestFalse(TEXT("Target is dead"),F.Enemy->IsAlive());
        TestEqual(TEXT("Magic last hit grants two credits exactly once"),
            CastChecked<UHeroGrowthPassiveSkill>(F.Hero->GetEquippedSkills()[1])->TotalParticipations,2);
        TestEqual(TEXT("Overkill excluded from combined healing"),F.Hero->CurrentHP,124.f);
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroStrikeKillCreditTest, "ProjectA.Unit.HeroStrike.SkillKillCreditAndCallbacks",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FHeroStrikeKillCreditTest::RunTest(const FString& Parameters)
{
    using namespace HeroStrikeTests;
    {
        FFixture F(1,false,false,1000,1,0,true);
        auto* Growth=CastChecked<UHeroGrowthPassiveSkill>(F.Hero->GetEquippedSkills()[1]);
        F.Enemy->CurrentHP=10;
        auto* Observer=NewObject<UUnitSkillTestDeathObserver>(F.World);Observer->UnitToStop=F.Hero;
        F.Enemy->OnUnitDied.AddDynamic(Observer,&UUnitSkillTestDeathObserver::OnDeath);
        TestTrue(TEXT("Begin before tuning kill credit"),F.Begin());const int32 Id=F.Hero->ActiveActionId;
        F.Skill()->SkillKillParticipationCredit=3;
        TestTrue(TEXT("Lethal skill commits"),F.Hero->CommitSkillEffect(Id));
        TestEqual(TEXT("Two credits recorded before death callback stops combat"),Growth->TotalParticipations,2);
        TestFalse(TEXT("Death callback stopped the caster"),F.Hero->bInCombat);
        F.Hero->CommitSkillEffect(Id);
        TestEqual(TEXT("Duplicate commit cannot award more credit"),Growth->TotalParticipations,2);
    }
    {
        FFixture F(1,false,false,1000,1,0,true);
        F.Skill()->SkillKillParticipationCredit=3;F.Enemy->CurrentHP=10;F.Strike();
        TestEqual(TEXT("Credit remains configurable for later balance testing"),CastChecked<UHeroGrowthPassiveSkill>(F.Hero->GetEquippedSkills()[1])->TotalParticipations,3);
    }
    {
        FFixture F(1,false,false,1000,1,0,true);F.Enemy->CurrentHP=10;F.BasicHit();
        TestEqual(TEXT("Basic-attack kill still awards one"),CastChecked<UHeroGrowthPassiveSkill>(F.Hero->GetEquippedSkills()[1])->TotalParticipations,1);
    }
    {
        FFixture F(1,false,false,1000,1,0,true);F.Strike();
        FUnitDefinition Data;auto* Ally=F.Spawn(TEXT("Ally"),Data,EBattleTeam::Player,-1);Ally->StartCombat();
        FUnitDamageRequest Finisher;Finisher.Attacker=Ally;Finisher.RawDamage=10000;Finisher.Type=EUnitDamageType::TrueDamage;
        F.Enemy->ReceiveDamage(Finisher);
        TestEqual(TEXT("Skill assist without last hit still awards one"),CastChecked<UHeroGrowthPassiveSkill>(F.Hero->GetEquippedSkills()[1])->TotalParticipations,1);
    }
    {
        FFixture F(1,false,false,1000,1,0,true,UHeroAreaStrikeSkill::StaticClass(),UHeroFinalGrowthPassiveSkill::StaticClass());
        F.Hero->bIsPartyHero=true;
        auto* Growth=CastChecked<UHeroFinalGrowthPassiveSkill>(F.Hero->GetEquippedSkills()[1]);Growth->NextUnitRow=TEXT("Next");
        F.Enemy->CurrentHP=10;
        FUnitDefinition Data;Data.BaseStats.MaxHealth=20;Data.BaseStats.MovementSpeed=0;
        auto* Near=F.Spawn(TEXT("Near"),Data,EBattleTeam::Enemy,2);
        TArray<ABattleUnitBase*> Units={F.Hero,F.Enemy,Near};
        for(auto* U:Units)U->StopCombat();
        for(auto* U:Units){U->SetCombatRoster(Units);U->ResetForRound();U->StartCombat();}
        F.Hero->CurrentHP=100;F.Enemy->CurrentHP=10;
        TestTrue(TEXT("Area skill kills primary and adjacent enemy"),F.Strike());
        TestTrue(TEXT("Splash survives primary tile release"),Near->bIsDead);
        TestEqual(TEXT("Each area skill kill awards two, not three"),Growth->TotalParticipations,4);
        TestEqual(TEXT("Evolution component receives bonus credit too"),F.Hero->HeroEvolution->TotalParticipations,4);
        TestEqual(TEXT("Splash overkill adds no lifesteal"),F.Hero->CurrentHP,102.f);
    }
    return true;
}
#endif
