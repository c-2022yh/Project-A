#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "../BattleUnitBase.h"
#include "../BoardTile.h"
#include "../Skills/HeroStrikeSkill.h"
#include "../Presentation/SkillPresentationComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Engine/DataTable.h"
#include "Sound/SoundWave.h"
#include "../Skills/IronwallGuardSkill.h"
#include "../Skills/BasicAttackAPConversionSkill.h"
#include "../UI/BattleUIData.h"
#include "../UI/SkillTooltipFormatter.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Materials/Material.h"
#include "Components/BillboardComponent.h"
#include "NiagaraComponent.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"

namespace SkillPresentationTests
{
    struct FFixture
    {
        UWorld* World;
        UDataTable* Table;
        int32 Sequence = 0;
        FFixture()
        {
            World = UWorld::CreateWorld(EWorldType::Game, false);
            GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
            Table = NewObject<UDataTable>(World); Table->RowStruct = FUnitDefinition::StaticStruct();
        }
        ~FFixture() { World->BeginTearingDown(); GEngine->DestroyWorldContext(World); World->DestroyWorld(false); }
        ABattleUnitBase* Spawn(int32 Q, EBattleTeam Team, TSubclassOf<UUnitSkillBase> Skill = nullptr, TSubclassOf<UUnitSkillBase> ExtraSkill = nullptr)
        {
            FUnitDefinition Data; Data.BaseStats.MaxHealth = 1000.f; Data.BaseStats.AttackDamage = 10.f;
            Data.BaseStats.AbilityPower = 100.f; Data.BaseStats.CriticalChance = 0.f;
            Data.BaseStats.MovementSpeed = 0.f; Data.BaseStats.MaxMana = 50.f;
            if (Skill) Data.SkillClasses.Add(Skill);
            if (ExtraSkill) Data.SkillClasses.Add(ExtraSkill);
            const FName Name(*FString::Printf(TEXT("Unit%d"), ++Sequence)); Table->AddRow(Name, Data);
            ABattleUnitBase* Unit = World->SpawnActor<ABattleUnitBase>();
            FDataTableRowHandle Handle; Handle.DataTable = Table; Handle.RowName = Name; FString Error;
            if (!Unit->InitializeUnit(Handle, Team, 1, Error)) return nullptr;
            ABoardTile* Tile = World->SpawnActor<ABoardTile>(); Tile->HexQ = Q; Tile->HexR = 0;
            Tile->TeamType = Team == EBattleTeam::Player ? EBoardTileTeam::Player : EBoardTileTeam::Enemy;
            Tile->SetActorLocation(FVector(Q * 200.f, 0, 0));
            return Unit->PlaceOnTile(Tile) ? Unit : nullptr;
        }
        static FSkillStatePresentation Marker()
        {
            FSkillStatePresentation State; State.Glow.Strength = 1.f; return State;
        }
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSkillVisualLifetimeTest, "ProjectA.Unit.Presentation.StateLifetime",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FSkillVisualLifetimeTest::RunTest(const FString& Parameters)
{
    using namespace SkillPresentationTests;
    FFixture F; ABattleUnitBase* A = F.Spawn(0, EBattleTeam::Player); ABattleUnitBase* B = F.Spawn(1, EBattleTeam::Player);
    if (!A || !B) return false;
    A->StartCombat(); B->StartCombat(); const auto Visual = FFixture::Marker();
    A->AddShield(TEXT("Shield"), 5.f, 1.f);
    A->SkillPresentation->Track(TEXT("Shield"), ESkillVisualState::Shield, nullptr, Visual);
    A->SkillPresentation->Track(TEXT("Shield"), ESkillVisualState::Shield, nullptr, Visual);
    TestEqual(TEXT("Refresh does not duplicate a shield marker"), A->SkillPresentation->GetActiveStateVisualCount(), 1);
    TestEqual(TEXT("Another unit has no shared marker"), B->SkillPresentation->GetActiveStateVisualCount(), 0);
    FUnitDamageRequest Damage; Damage.RawDamage = 3.f; Damage.Type = EUnitDamageType::TrueDamage;
    A->ReceiveDamage(Damage);
    TestEqual(TEXT("Partial shield damage keeps marker"), A->SkillPresentation->GetActiveStateVisualCount(), 1);
    Damage.DamageId = FGuid::NewGuid();
    A->ReceiveDamage(Damage);
    TestEqual(TEXT("Shield consumption removes marker immediately"), A->SkillPresentation->GetActiveStateVisualCount(), 0);
    FUnitStatModifier Modifier; Modifier.AttackSpeedBonus = 0.4f;
    A->AddModifier(TEXT("Guard"), Modifier, 0.2f);
    A->SkillPresentation->Track(TEXT("Guard"), ESkillVisualState::Modifier, nullptr, Visual);
    A->Tick(0.3f);
    TestEqual(TEXT("Actual modifier expiry removes marker"), A->SkillPresentation->GetActiveStateVisualCount(), 0);
    A->AddModifier(TEXT("Curse"), Modifier, 5.f);
    A->SkillPresentation->Track(TEXT("Curse"), ESkillVisualState::Modifier, nullptr, Visual);
    A->RemoveEffect(TEXT("Curse"));
    TestEqual(TEXT("Explicit effect removal removes marker"), A->SkillPresentation->GetActiveStateVisualCount(), 0);
    A->AddShield(TEXT("Death"), 1.f, 5.f);
    A->SkillPresentation->Track(TEXT("Death"), ESkillVisualState::Shield, nullptr, Visual);
    Damage.RawDamage = 10000.f; Damage.DamageId = FGuid::NewGuid(); A->ReceiveDamage(Damage);
    TestEqual(TEXT("Death clears tracked effects"), A->SkillPresentation->GetActiveStateVisualCount(), 0);
    B->AddModifier(TEXT("Round"), Modifier, 10.f);
    B->SkillPresentation->Track(TEXT("Round"), ESkillVisualState::Modifier, nullptr, Visual);
    B->StopCombat();
    TestEqual(TEXT("Round end clears effects"), B->SkillPresentation->GetActiveStateVisualCount(), 0);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSkillCueDedupTest, "ProjectA.Unit.Presentation.SoundAndHitDeduplication",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FSkillCueDedupTest::RunTest(const FString& Parameters)
{
    using namespace SkillPresentationTests;
    FFixture F; ABattleUnitBase* A = F.Spawn(0, EBattleTeam::Player, UKnightShieldSkill::StaticClass());
    ABattleUnitBase* B = F.Spawn(1, EBattleTeam::Enemy); ABattleUnitBase* C = F.Spawn(2, EBattleTeam::Enemy);
    if (!A || !B || !C) return false;
    for (ABattleUnitBase* Unit : {A, B, C}) Unit->StartCombat();
    UUnitSkillBase* Skill = A->GetEquippedSkills()[0];
    USoundWave* Sound = NewObject<USoundWave>(F.World);
    Skill->Presentation.Release.Sound = Skill->Presentation.Impact.Sound = Skill->Presentation.AreaImpact.Sound = Sound;
    int32 SourceSounds = 0, HitSounds = 0, HitRequests = 0;
    A->SkillPresentation->OnCueRequested.AddLambda([&](const FSkillPresentationCue&, const FVector&, bool bSound) { SourceSounds += bSound ? 1 : 0; });
    const auto Observe = [&](const FSkillPresentationCue&, const FVector&, bool bSound) { ++HitRequests; HitSounds += bSound ? 1 : 0; };
    B->SkillPresentation->OnCueRequested.AddLambda(Observe); C->SkillPresentation->OnCueRequested.AddLambda(Observe);
    Skill->PresentRelease(1); Skill->PresentRelease(1);
    TestEqual(TEXT("One release sound per action"), SourceSounds, 1);
    Skill->PresentImpact(B, 1); Skill->PresentImpact(B, 1); Skill->PresentImpact(C, 1);
    TestEqual(TEXT("Each victim gets one hit request"), HitRequests, 2);
    TestEqual(TEXT("Area victims do not stack impact sounds"), HitSounds, 1);
    Skill->PresentAreaImpact(FVector::ZeroVector, 2); Skill->PresentImpact(B, 2); Skill->PresentImpact(C, 2);
    TestEqual(TEXT("Central area impact emits one sound"), SourceSounds, 2);
    TestEqual(TEXT("Victim sounds are suppressed after central impact"), HitSounds, 1);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSkillPeriodicVisualTest, "ProjectA.Unit.Presentation.PeriodicHealing",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FSkillPeriodicVisualTest::RunTest(const FString& Parameters)
{
    using namespace SkillPresentationTests;
    FFixture F; ABattleUnitBase* Source = F.Spawn(0, EBattleTeam::Player, UKnightShieldSkill::StaticClass());
    ABattleUnitBase* Target = F.Spawn(1, EBattleTeam::Player);
    if (!Source || !Target) return false;
    Source->StartCombat(); Target->StartCombat(); UUnitSkillBase* Skill = Source->GetEquippedSkills()[0];
    Skill->Presentation.Healing.Sound = NewObject<USoundWave>(F.World);
    int32 Requests = 0, Sounds = 0;
    Target->SkillPresentation->OnCueRequested.AddLambda([&](const FSkillPresentationCue&, const FVector&, bool bSound) { ++Requests; Sounds += bSound ? 1 : 0; });
    Target->ApplyPeriodicHealing(TEXT("Blessing"), Source, 10.f, 2, 0.f, 0.f, Skill);
    Target->SkillPresentation->Track(TEXT("Blessing"), ESkillVisualState::Periodic, Skill, FFixture::Marker());
    Target->Tick(1.f);
    TestEqual(TEXT("Full health does not request healing visual"), Requests, 0);
    Target->CurrentHP = 999.f; Target->Tick(1.f);
    TestEqual(TEXT("Positive healing requests one cue"), Requests, 1);
    TestEqual(TEXT("Periodic ticks do not replay healing sound"), Sounds, 0);
    TestEqual(TEXT("Actual periodic expiry clears marker"), Target->SkillPresentation->GetActiveStateVisualCount(), 0);
    Target->ApplyPeriodicHealing(TEXT("Persist"), Source, 10.f, 4, 0.f, 0.f, Skill);
    Target->SkillPresentation->Track(TEXT("Persist"), ESkillVisualState::Periodic, Skill, FFixture::Marker());
    Source->StopCombat(); Target->Tick(0.1f);
    TestEqual(TEXT("Target effect is not tied to caster action lifetime"), Target->SkillPresentation->GetActiveStateVisualCount(), 1);
    Target->StopCombat();
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroCastingVisualTest, "ProjectA.Unit.Presentation.HeroCastingLifetime",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FHeroCastingVisualTest::RunTest(const FString& Parameters)
{
    using namespace SkillPresentationTests;
    FFixture F; ABattleUnitBase* Hero = F.Spawn(0, EBattleTeam::Player, UHeroStrikeSkill::StaticClass());
    ABattleUnitBase* Enemy = F.Spawn(1, EBattleTeam::Enemy);
    if (!Hero || !Enemy) return false;
    Hero->StartCombat(); Enemy->StartCombat(); UUnitSkillBase* Skill = Hero->GetEquippedSkills()[0];
    Skill->Settings.bUseAnimNotify = true;
    Skill->Presentation.State = FFixture::Marker();
    Skill->Presentation.Applied.Sound = Skill->Presentation.Impact.Sound = NewObject<USoundWave>(F.World);
    int32 BuffSounds = 0, ImpactSounds = 0;
    Hero->SkillPresentation->OnCueRequested.AddLambda([&](const FSkillPresentationCue&, const FVector&, bool bSound) { BuffSounds += bSound ? 1 : 0; });
    Enemy->SkillPresentation->OnCueRequested.AddLambda([&](const FSkillPresentationCue&, const FVector&, bool bSound) { ImpactSounds += bSound ? 1 : 0; });
    const auto Begin = [&]()
    {
        Hero->CurrentTarget = Enemy; Hero->GainMana(50.f);
        return Hero->TryCastSkill();
    };
    TestTrue(TEXT("Hero begins direct strike"), Begin()); const int32 Id = Hero->ActiveActionId;
    TestEqual(TEXT("Sword glow starts with the cast"), Hero->SkillPresentation->GetActiveStateVisualCount(), 1);
    TestEqual(TEXT("Buff swoosh occurs at cast start"), BuffSounds, 1);
    Hero->Tick(0.1f);
    TestEqual(TEXT("Glow remains before the hit notify"), Hero->SkillPresentation->GetActiveStateVisualCount(), 1);
    TestEqual(TEXT("No damage before the hit"), Enemy->CurrentHP, 1000.f);
    TestEqual(TEXT("No impact sound before the hit"), ImpactSounds, 0);
    TestFalse(TEXT("A basic hit notify cannot trigger the skill"), Hero->CommitAttackHit(Id));
    TestTrue(TEXT("Skill hit notify lands"), Hero->CommitSkillEffect(Id));
    TestEqual(TEXT("Glow ends immediately on hit"), Hero->SkillPresentation->GetActiveStateVisualCount(), 0);
    TestEqual(TEXT("Direct skill damage"), Enemy->CurrentHP, 980.f);
    TestEqual(TEXT("One actual hit impact sound"), ImpactSounds, 1);
    TestFalse(TEXT("Duplicate skill hit rejected"), Hero->CommitSkillEffect(Id));
    TestEqual(TEXT("No duplicate impact sound"), ImpactSounds, 1);
    Hero->FinishAction(Id);

    TestTrue(TEXT("Begin interrupted strike"), Begin()); const int32 CancelledId = Hero->ActiveActionId;
    FUnitStatModifier Stun; Stun.bStun = true; Hero->AddModifier(TEXT("Interrupt"), Stun, 0.1f);
    TestEqual(TEXT("Cancellation clears glow immediately"), Hero->SkillPresentation->GetActiveStateVisualCount(), 0);
    TestFalse(TEXT("Cancelled strike cannot hit"), Hero->CommitSkillEffect(CancelledId));
    TestEqual(TEXT("Cancellation has no impact sound"), ImpactSounds, 1);
    Hero->RemoveEffect(TEXT("Interrupt"));

    TestTrue(TEXT("Begin strike with missing notify"), Begin());
    Hero->Tick(1.f);
    TestEqual(TEXT("Missing hit notify times out and clears glow"), Hero->SkillPresentation->GetActiveStateVisualCount(), 0);
    TestEqual(TEXT("Missing notify has no damage"), Enemy->CurrentHP, 980.f);
    TestEqual(TEXT("Missing notify has no impact sound"), ImpactSounds, 1);
    return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGuardStoneMaterialTest, "ProjectA.Unit.Presentation.GuardStoneMaterial",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FGuardStoneMaterialTest::RunTest(const FString& Parameters)
{
    using namespace SkillPresentationTests;
    FFixture F;
    ABattleUnitBase* Guard = F.Spawn(0, EBattleTeam::Player, UIronwallGuardSkill::StaticClass());
    if (!TestNotNull(TEXT("Guard exists"), Guard)) return false;
    USkeletalMesh* Mesh = LoadObject<USkeletalMesh>(nullptr,
        TEXT("/Game/BluePrints/Units/Cost2/Artist/Martial_Artist.Martial_Artist"));
    if (!TestNotNull(TEXT("Actual Artist body mesh exists"), Mesh)) return false;
    Guard->Body->SetSkeletalMesh(Mesh);
    UMaterialInterface* Original = NewObject<UMaterial>(F.World);
    UMaterialInterface* Stone = NewObject<UMaterial>(F.World);
    Guard->Body->SetMaterial(0, Original);
    Guard->StartCombat();
    UUnitSkillBase* Skill = Guard->GetEquippedSkills()[0];
    Skill->Presentation.State.BodyMaterial = Stone;
    Skill->Settings.Effects[0].Duration = 0.5f;
    const auto Cast = [&]()
    {
        Guard->GainMana(Guard->FinalStats.MaxMana);
        if (!Guard->TryCastSkill()) return false;
        const int32 Id = Guard->ActiveActionId;
        const bool bCommitted = Guard->CommitSkillEffect(Id);
        Guard->FinishAction(Id);
        return bCommitted;
    };
    TestTrue(TEXT("Guard applies"), Cast());
    TestTrue(TEXT("Real buff applies stone material"), Guard->Body->GetMaterial(0) == Stone);
    Guard->Tick(0.3f);
    TestTrue(TEXT("Guard refreshes"), Cast());
    Guard->Tick(0.3f);
    TestTrue(TEXT("Refresh retains stone beyond original expiry"), Guard->Body->GetMaterial(0) == Stone);
    Guard->Tick(0.3f);
    TestTrue(TEXT("Expiry restores original material"), Guard->Body->GetMaterial(0) == Original);
    TestTrue(TEXT("Guard reapplies after expiry"), Cast());
    Guard->StopCombat();
    TestTrue(TEXT("Combat end restores original material"), Guard->Body->GetMaterial(0) == Original);
    // 실제 라운드 전환처럼 초기화한 뒤 다음 전투를 시작한다.
    if (!TestTrue(TEXT("Guard resets for next round"), Guard->ResetForRound())) return false;
    Guard->Body->SetSkeletalMesh(Mesh);
    Guard->Body->SetMaterial(0, Original);
    Guard->StartCombat();
    Guard->GetEquippedSkills()[0]->Presentation.State.BodyMaterial = Stone;
    TestTrue(TEXT("Guard applies in next combat"), Cast());
    FUnitDamageRequest Damage; Damage.RawDamage = 100000.f; Damage.Type = EUnitDamageType::TrueDamage;
    Guard->ReceiveDamage(Damage);
    TestTrue(TEXT("Death restores original material"), Guard->Body->GetMaterial(0) == Original);
    return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCommonStatusIconsTest, "ProjectA.Unit.StatusPresentation.DebuffLifetime",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FCommonStatusIconsTest::RunTest(const FString& Parameters)
{
    using namespace SkillPresentationTests;
    FFixture F;
    ABattleUnitBase* A = F.Spawn(0, EBattleTeam::Player);
    ABattleUnitBase* B = F.Spawn(1, EBattleTeam::Enemy, UKnightShieldSkill::StaticClass());
    if (!A || !B) return false;
    A->Tick(.01f);
    const FVector ArmorOffset=A->ArmorBreakIcon->GetComponentLocation()-A->GetActorLocation();
    const FVector MROffset=A->MagicResistBreakIcon->GetComponentLocation()-A->GetActorLocation();
    A->SetActorRotation(FRotator(0,180,0));A->Tick(.01f);
    TestTrue(TEXT("Turning unit preserves armor icon side"),(A->ArmorBreakIcon->GetComponentLocation()-A->GetActorLocation()).Equals(ArmorOffset,.01f));
    TestTrue(TEXT("Turning unit preserves MR icon side"),(A->MagicResistBreakIcon->GetComponentLocation()-A->GetActorLocation()).Equals(MROffset,.01f));
    A->SetActorLocation(FVector(100,200,0));A->Tick(.01f);
    TestTrue(TEXT("World-facing icons still follow moving unit"),(A->ArmorBreakIcon->GetComponentLocation()-A->GetActorLocation()).Equals(ArmorOffset,.01f));
    A->StartCombat(); B->StartCombat();
    FUnitStatModifier Armor; Armor.ArmorReduction = 0.3f;
    A->AddModifier(TEXT("Armor1"), Armor, 0.2f);
    A->AddModifier(TEXT("Armor2"), Armor, 1.f);
    TestFalse(TEXT("Armor break shows icon"), A->ArmorBreakIcon->bHiddenInGame);
    A->Tick(0.3f);
    TestFalse(TEXT("One expiration preserves remaining armor break icon"), A->ArmorBreakIcon->bHiddenInGame);
    A->RemoveEffect(TEXT("Armor2"));
    TestTrue(TEXT("Last armor break removal hides icon"), A->ArmorBreakIcon->bHiddenInGame);
    FUnitStatModifier MR; MR.MagicResistanceReduction = 0.2f;
    A->AddModifier(TEXT("MR"), MR, 0.2f);
    A->ApplyPeriodicMagicDamage(TEXT("Curse"), B, 1, 1.f, 1.f, 3, 0.3f, B->GetEquippedSkills()[0]);
    A->Tick(0.3f);
    TestFalse(TEXT("Periodic curse preserves MR icon after modifier expiry"), A->MagicResistBreakIcon->bHiddenInGame);
    A->RemoveEffect(TEXT("Curse"));
    TestTrue(TEXT("Last curse removal hides MR icon"), A->MagicResistBreakIcon->bHiddenInGame);
    FUnitStatModifier Stun; Stun.bStun = true;
    A->AddModifier(TEXT("Stun"), Stun, 0.2f);
    TestFalse(TEXT("Stun effect is shown while stunned even without montage"), A->StunEffect->bHiddenInGame);
    A->Tick(0.3f);
    TestTrue(TEXT("Stun expiry hides effect"), A->StunEffect->bHiddenInGame);
    A->AddModifier(TEXT("Armor3"), Armor, 5.f); A->AddModifier(TEXT("Stun2"), Stun, 5.f);
    FUnitDamageRequest Fatal; Fatal.RawDamage = 10000.f; Fatal.Type = EUnitDamageType::TrueDamage;
    A->ReceiveDamage(Fatal);
    TestTrue(TEXT("Death hides armor and stun immediately"), A->ArmorBreakIcon->bHiddenInGame && A->StunEffect->bHiddenInGame);
    B->AddModifier(TEXT("Round"), MR, 5.f); B->StopCombat();
    TestTrue(TEXT("Round stop hides MR icon"), B->MagicResistBreakIcon->bHiddenInGame);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBasicAttackAPConversionTest,"ProjectA.Unit.APAttack.BasicAttackDeliveryAndStars",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FBasicAttackAPConversionTest::RunTest(const FString& Parameters)
{
    using namespace SkillPresentationTests;
    for(const auto Delivery:{EUnitAttackDelivery::Melee,EUnitAttackDelivery::Instant,EUnitAttackDelivery::Projectile})
        for(int32 Stars:{1,2})
        {
            FFixture F;auto* A=F.Spawn(0,EBattleTeam::Player,UBasicAttackAPConversionSkill::StaticClass(),UKnightShieldSkill::StaticClass());
            auto* B=F.Spawn(1,EBattleTeam::Enemy);if(!A||!B)return false;
            A->SetCombatRoster({A,B});B->SetCombatRoster({A,B});A->StartCombat();B->StartCombat();
            A->StarLevel=Stars;A->CurrentTarget=B;A->Definition.BasicAttack.Delivery=Delivery;
            A->Definition.BasicAttack.bUseAnimNotify=true;A->Definition.BasicAttack.ProjectileSpeed=1000.f;
            A->FinalStats.AttackDamage=0.f;A->FinalStats.CriticalChance=1.f;A->FinalStats.CriticalMultiplier=2.f;
            B->FinalStats.Armor=0;B->FinalStats.MagicResistance=100.f;
            auto* Skill=CastChecked<UBasicAttackAPConversionSkill>(A->GetEquippedSkills()[0]);
            const float Before=B->CurrentHP,AP=A->FinalStats.AbilityPower;
            const float Expected=AP*(Stars==2?.9f:.5f)*2.f*.5f;
            TestTrue(TEXT("Start AP-converted attack even with zero AD"),A->TryBasicAttack());
            const int32 Id=A->ActiveActionId;TestTrue(TEXT("Commit hit"),A->CommitAttackHit(Id));
            if(Delivery==EUnitAttackDelivery::Projectile)
            {
                TestEqual(TEXT("AP projectile does not damage before arrival"),B->CurrentHP,Before);
                A->FinalStats.AbilityPower=AP*10.f;
                A->Tick(.25f);
            }
            TestTrue(TEXT("Single AP magic attack uses star coefficient, MR and original critical roll"),FMath::IsNearlyEqual(Before-B->CurrentHP,Expected,.01f));
            TestEqual(TEXT("Converted attack grants exactly one basic-hit mana reward"),A->CurrentMana,10.f);
            TestEqual(TEXT("Conversion does not execute a separate triggered damage effect"),Skill->Counter,0);
            TestFalse(TEXT("Duplicate notify cannot repeat the hit"),A->CommitAttackHit(Id));
            TestTrue(TEXT("Duplicate notify does not repeat converted damage"),FMath::IsNearlyEqual(Before-B->CurrentHP,Expected,.01f));
            const FString Tooltip=BattleUIData::SkillText(A,Skill);
            TestTrue(TEXT("Tooltip resolves actual star AP coefficient"),Tooltip.Contains(Stars==2?TEXT("90%"):TEXT("50%")));
            TestFalse(TEXT("Tooltip damage format is resolved"),Tooltip.Contains(TEXT("{DAMAGE")));
        }
    FFixture F;auto* A=F.Spawn(0,EBattleTeam::Player,UBasicAttackAPConversionSkill::StaticClass());
    auto* B=F.Spawn(1,EBattleTeam::Enemy);auto* Other=F.Spawn(2,EBattleTeam::Enemy);if(!A||!B||!Other)return false;
    A->SetCombatRoster({A,B,Other});B->SetCombatRoster({A,B,Other});Other->SetCombatRoster({A,B,Other});
    A->StartCombat();B->StartCombat();Other->StartCombat();A->CurrentTarget=B;B->CurrentHP=1.f;
    TestTrue(TEXT("Start lethal primary hit"),A->TryBasicAttack());TestTrue(TEXT("Primary kills target"),A->CommitAttackHit(A->ActiveActionId));
    TestFalse(TEXT("Primary target is dead"),B->IsAlive());TestEqual(TEXT("Converted attack never jumps to another enemy"),Other->CurrentHP,1000.f);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCost1APOnlyTest,"ProjectA.Unit.Cost1.APOnlyShieldAndFireball",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FCost1APOnlyTest::RunTest(const FString& Parameters)
{
    using namespace SkillPresentationTests;
    for(bool IsShield:{true,false})
    {
        FFixture F;
        const TSubclassOf<UUnitSkillBase> Class=IsShield?UKnightShieldSkill::StaticClass():UMageFireballSkill::StaticClass();
        auto* A=F.Spawn(0,EBattleTeam::Player,Class);auto* B=F.Spawn(1,EBattleTeam::Enemy);if(!A||!B)return false;
        A->SetCombatRoster({A,B});B->SetCombatRoster({A,B});A->StartCombat();B->StartCombat();
        auto* Skill=A->GetEquippedSkills()[0];
        if(auto* Knight=Cast<UKnightShieldSkill>(Skill)){Knight->OneStarShieldAPRatio=1.2f;Knight->TwoStarShieldAPRatio=2.16f;}
        if(auto* Mage=Cast<UMageFireballSkill>(Skill)){Mage->OneStarDamageAPRatio=1.8f;Mage->TwoStarDamageAPRatio=3.24f;}
        // 저장된 BP의 예전 고정 피해·AD 계수가 남아도 새 계산에 섞이지 않는다.
        Skill->Settings.Effects[0].BaseValue=999;Skill->Settings.Effects[0].TwoStarBaseValue=777;Skill->Settings.Effects[0].AttackDamageRatio=9;
        Skill->Settings=Skill->BuildSettings();
        for(int32 Star:{1,2})for(float AP:{0.f,50.f,100.f,200.f})
        {
            A->StarLevel=Star;A->FinalStats.AbilityPower=AP;A->FinalStats.AttackDamage=999;
            const float Ratio=IsShield?(Star==2?2.16f:1.2f):(Star==2?3.24f:1.8f);
            const auto Values=A->GetSkillDisplayValues(Skill);
            TestTrue(TEXT("Effect uses only current AP and explicit star ratio"),Values.Num()==1&&FMath::IsNearlyEqual(Values[0],AP*Ratio,.001f));
            const FString Template=IsShield?TEXT("{SHIELD:0}"):TEXT("{DAMAGE:0}");
            TestEqual(TEXT("Tooltip amount agrees with actual effect"),SkillTooltipFormatter::Format(A,Skill,Template),FString::Printf(TEXT("%.0f"),AP*Ratio));
            TestEqual(TEXT("Tooltip never retains legacy base damage"),SkillTooltipFormatter::Format(A,Skill,TEXT("{BASE};{AD_RATIO}")),FString(TEXT("0;0")));
            TestEqual(TEXT("Tooltip AP percent follows current star"),SkillTooltipFormatter::Format(A,Skill,TEXT("{AP_RATIO:0}")),FString::Printf(TEXT("%.0f"),Ratio*100.f));
        }
        A->FinalStats.AbilityPower=100;const auto Values=A->GetSkillDisplayValues(Skill);
        FUnitDamageRequest Context;Context.Attacker=A;Context.Source=EUnitDamageSource::Skill;
        B->FinalStats.Armor=999;B->FinalStats.MagicResistance=100;
        Skill->ApplyImpact(Skill->Settings,IsShield?A:B,Values,Context);
        if(IsShield)TestTrue(TEXT("Knight applies AP-only shield"),FMath::IsNearlyEqual(A->CurrentShield,216.f,.001f));
        else TestTrue(TEXT("Fireball deals AP-only magical damage through MR"),FMath::IsNearlyEqual(B->CurrentHP,838.f,.001f));
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCastStunCheckboxTest, "ProjectA.Unit.StatusPresentation.CastInterruptionOption",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FCastStunCheckboxTest::RunTest(const FString& Parameters)
{
    using namespace SkillPresentationTests;
    for (bool bPrevent : {false, true})
    {
        FFixture F; ABattleUnitBase* A = F.Spawn(0, EBattleTeam::Player, UKnightShieldSkill::StaticClass());
        if (!A) return false;
        A->StartCombat();
        UUnitActiveSkill* Skill = CastChecked<UUnitActiveSkill>(A->GetEquippedSkills()[0]);
        Skill->bPreventStunInterruption = bPrevent;
        Skill->Settings.bUseAnimNotify = true;
        A->GainMana(A->FinalStats.MaxMana);
        TestTrue(TEXT("Cast starts"), A->TryCastSkill());
        const int32 Id = A->ActiveActionId;
        FUnitStatModifier Stun; Stun.bStun = true; A->AddModifier(TEXT("Stun"), Stun, 1.f);
        TestTrue(TEXT("Stun applies regardless of checkbox"), A->IsStunned());
        TestEqual(TEXT("Checkbox decides whether effect can commit"), A->CommitSkillEffect(Id), bPrevent);
        if (!bPrevent) TestEqual(TEXT("Cancelled cast grants no shield"), A->CurrentShield, 0.f);
        else TestTrue(TEXT("Protected cast grants shield during stun"), A->CurrentShield > 0.f);
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FStunVictoryInstancesTest, "ProjectA.Unit.StatusPresentation.AnimationInstances",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FStunVictoryInstancesTest::RunTest(const FString& Parameters)
{
    using namespace SkillPresentationTests;
    FFixture F; ABattleUnitBase* A = F.Spawn(0, EBattleTeam::Player);
    if (!A) return false;
    USkeletalMesh* Mesh = LoadObject<USkeletalMesh>(nullptr, TEXT("/Game/Art/Kaykit/Knight/Knight1.Knight1"));
    UAnimMontage* Montage = LoadObject<UAnimMontage>(nullptr,
        TEXT("/Game/BluePrints/Units/Animation/Montages/Shared/AM_Unit_Victory.AM_Unit_Victory"));
    if (!Mesh || !Montage) { AddError(TEXT("Animation fixture assets missing")); return false; }
    A->Body->SetSkeletalMesh(Mesh); A->Body->SetAnimInstanceClass(UAnimInstance::StaticClass());
    UAnimInstance* Anim = A->Body->GetAnimInstance();
    if (!TestNotNull(TEXT("Animation instance exists"), Anim)) return false;
    const bool bAssetAutoBlend = Montage->bEnableAutoBlendOut;
    A->Definition.Animations.VictoryMontage = Montage;
    TestTrue(TEXT("Victory montage starts"), A->PlayVictoryAnimation(4.f) > 0.f);
    A->Tick(1.1f);
    TestTrue(TEXT("Victory remains requested after first second"), A->IsVictoryAnimationActive());
    A->Tick(2.8f);
    TestTrue(TEXT("Victory continues until result duration"), A->IsVictoryAnimationActive());
    A->Tick(0.2f);
    TestFalse(TEXT("Victory stops at result end"), A->IsVictoryAnimationActive());
    TestTrue(TEXT("Final victory montage starts"), A->PlayVictoryAnimation(0.f, true) > 0.f);
    A->Tick(120.f);
    TestTrue(TEXT("Final victory persists while result remains open"), A->IsVictoryAnimationActive());
    A->StopCombat();
    TestFalse(TEXT("Explicit stop clears final victory loop"), A->IsVictoryAnimationActive());
    A->Definition.Animations.StunMontage = Montage;
    A->StartCombat();
    FUnitStatModifier Stun; Stun.bStun = true; A->AddModifier(TEXT("Stun"), Stun, 5.f);
    TestTrue(TEXT("Stun montage starts"), Anim->Montage_IsActive(Montage));
    if (FAnimMontageInstance* Loop = Anim->GetActiveInstanceForMontage(Montage))
        TestEqual(TEXT("Stun instance loops final section to first"), Loop->GetNextSectionID(Montage->GetNumSections() - 1), 0);
    A->RemoveEffect(TEXT("Stun"));
    A->Definition.Animations.bHoldStunLastFrame = true;
    A->AddModifier(TEXT("HeldStun"), Stun, 5.f);
    FAnimMontageInstance* Instance = Anim->GetActiveInstanceForMontage(Montage);
    TestTrue(TEXT("Held pose disables blend-out on this instance"), Instance && !Instance->bEnableAutoBlendOut);
    TestEqual(TEXT("Original montage auto-blend setting remains untouched"), Montage->bEnableAutoBlendOut, bAssetAutoBlend);
    A->RemoveEffect(TEXT("HeldStun"));
    return true;
}
#endif
