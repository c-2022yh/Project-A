#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "../Skills/UnitSkill.h"
#include "../Skills/BishopVictoryBlessingSkill.h"
#include "../BattleUnitBase.h"
#include "../BoardTile.h"
#include "../Presentation/SkillPresentationComponent.h"
#include "Sound/SoundWave.h"
#include "Engine/World.h"
#include "Engine/Engine.h"
#include "Engine/DataTable.h"

namespace UnitSkillTests
{
    struct FFixture
    {
        UWorld* World;
        UDataTable* Table;
        FFixture()
        {
            World = UWorld::CreateWorld(EWorldType::Game, false);
            GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
            Table = NewObject<UDataTable>(World); Table->RowStruct = FUnitDefinition::StaticStruct();
        }
        ~FFixture() { World->BeginTearingDown(); GEngine->DestroyWorldContext(World); World->DestroyWorld(false); }
        static FUnitDefinition Data()
        {
            FUnitDefinition Result; Result.BaseStats.MaxHealth = 1000.f; Result.BaseStats.AttackDamage = 10.f;
            Result.BaseStats.AbilityPower = 100.f; // AP 전용 기사·마법사 효과의 기준 주문력.
            Result.BaseStats.CriticalChance = 0.f; Result.BaseStats.AttackRange = 4;
            Result.BaseStats.MovementSpeed = 0.f; return Result;
        }
        ABattleUnitBase* Spawn(FName Name, const FUnitDefinition& Data, EBattleTeam Team, int32 Q)
        {
            Table->AddRow(Name, Data);
            ABattleUnitBase* Unit = World->SpawnActor<ABattleUnitBase>();
            FDataTableRowHandle Handle; Handle.DataTable = Table; Handle.RowName = Name;
            FString Error; if (!Unit->InitializeUnit(Handle, Team, 1, Error)) return nullptr;
            ABoardTile* Tile = World->SpawnActor<ABoardTile>(); Tile->HexQ = Q; Tile->HexR = 0;
            Tile->TeamType = Team == EBattleTeam::Player ? EBoardTileTeam::Player : EBoardTileTeam::Enemy;
            Tile->SetActorLocation(FVector(Q * 500.f, 0.f, 0.f)); return Unit->PlaceOnTile(Tile) ? Unit : nullptr;
        }
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FUnitSkillCompositionTest, "ProjectA.Unit.Skills.CompositionAndIsolation",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FUnitSkillCompositionTest::RunTest(const FString& Parameters)
{
    using namespace UnitSkillTests;
    FFixture F; FUnitDefinition Data = FFixture::Data();
    Data.SkillClasses = {UKnightShieldSkill::StaticClass(), UHitGrowthPassiveSkill::StaticClass()};
    ABattleUnitBase* A = F.Spawn(TEXT("A"), Data, EBattleTeam::Player, 0);
    ABattleUnitBase* B = F.Spawn(TEXT("B"), Data, EBattleTeam::Player, 1);
    ABattleUnitBase* Enemy = F.Spawn(TEXT("Enemy"), FFixture::Data(), EBattleTeam::Enemy, 2);
    if (!TestNotNull(TEXT("A"), A) || !TestNotNull(TEXT("B"), B) || !TestNotNull(TEXT("Enemy"), Enemy)) return false;
    const TArray<UUnitSkillBase*> ASkills = A->GetEquippedSkills(), BSkills = B->GetEquippedSkills();
    TestEqual(TEXT("Active and passive equipped together"), ASkills.Num(), 2);
    TestTrue(TEXT("Each unit owns a separate instance"), ASkills[0] != BSkills[0] && ASkills[1] != BSkills[1]);
    TestTrue(TEXT("Instance Outer is unit"), ASkills[0]->GetOuter() == A && ASkills[0]->OwnerUnit == A);
    TestTrue(TEXT("Defaults do not have an owner"), GetDefault<UHitGrowthPassiveSkill>()->OwnerUnit == nullptr);
    A->StartCombat(); B->StartCombat(); Enemy->StartCombat();
    const float BaseAttack = A->FinalStats.AttackDamage;
    // 평타를 실제로 적중시켜 이벤트→패시브→성장 경로를 검사한다.
    for (int32 Hit = 0; Hit < 3; ++Hit)
    {
        if (Hit > 0) A->Tick(1.1f);
        A->CurrentTarget = Enemy;
        if (A->ActionState == EUnitActionState::Idle) A->TryBasicAttack();
        const int32 Id = A->ActiveActionId;
        TestTrue(TEXT("Basic hit commits"), A->CommitAttackHit(Id)); A->FinishAction(Id);
    }
    TestEqual(TEXT("Passive received all three hits"), ASkills[1]->Counter, 3);
    TestEqual(TEXT("Growth applied once"), A->FinalStats.AttackDamage, BaseAttack + 1.f);
    TestEqual(TEXT("Other unit counter isolated"), BSkills[1]->Counter, 0);
    TestEqual(TEXT("Class default counter unchanged"), GetDefault<UHitGrowthPassiveSkill>()->Counter, 0);
    A->GainMana(1000.f);
    CastChecked<UUnitActiveSkill>(ASkills[0])->bPreventStunInterruption = true;
    TestTrue(TEXT("Active can coexist with passive"), A->TryCastSkill());
    TestEqual(TEXT("Mana consumed at cast start"), A->CurrentMana, 0.f);
    const int32 CastId = A->ActiveActionId;
    FUnitStatModifier Stun; Stun.bStun = true; A->AddModifier(TEXT("Stun"), Stun, 2.f);
    TestTrue(TEXT("Protected cast survives stun"), A->CommitSkillEffect(CastId));
    TestEqual(TEXT("Shield applied once"), A->CurrentShield, 30.f);
    TestFalse(TEXT("Duplicate notify rejected"), A->CommitSkillEffect(CastId));
    A->FinishAction(CastId);
    TestFalse(TEXT("Cannot start another cast while stunned"), A->TryCastSkill());
    A->StopCombat(); B->StopCombat(); Enemy->StopCombat();
    TestEqual(TEXT("Round clears passive counter"), ASkills[1]->Counter, 0);
    TestEqual(TEXT("Permanent growth survives stop"), A->PermanentGrowth.AttackDamage, 1.f);
    TestTrue(TEXT("Reset succeeds"), A->ResetForRound());
    TestEqual(TEXT("Reset keeps permanent growth"), A->FinalStats.AttackDamage, BaseAttack + 1.f);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FUnitSkillValidationTest, "ProjectA.Unit.Skills.ClassValidationAndPassiveFilter",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FUnitSkillValidationTest::RunTest(const FString& Parameters)
{
    using namespace UnitSkillTests;
    FFixture F; FUnitDefinition Data = FFixture::Data();
    ABattleUnitBase* Unit = F.World->SpawnActor<ABattleUnitBase>();
    FDataTableRowHandle Handle; Handle.DataTable = F.Table; Handle.RowName = TEXT("Validation"); FString Error;
    const auto Initialize = [&]() { F.Table->AddRow(Handle.RowName, Data); return Unit->InitializeUnit(Handle, EBattleTeam::Player, 1, Error); };
    Data.SkillClasses = {UKnightShieldSkill::StaticClass(), UMageFireballSkill::StaticClass()};
    TestFalse(TEXT("Two actives rejected"), Initialize());
    Data.SkillClasses = {UUnitActiveSkill::StaticClass()}; TestFalse(TEXT("Abstract skill rejected"), Initialize());
    Data.SkillClasses = {nullptr}; TestFalse(TEXT("Null skill rejected"), Initialize());
    Data.SkillClasses = {UHitGrowthPassiveSkill::StaticClass(), UHitGrowthPassiveSkill::StaticClass()};
    TestFalse(TEXT("Duplicate IDs rejected"), Initialize());
    Data.SkillClasses = {UHitGrowthPassiveSkill::StaticClass()}; TestTrue(TEXT("Passive-only unit accepted"), Initialize());
    TestFalse(TEXT("Passive-only unit has no mana"), Unit->UsesMana());
    UUnitPassiveSkill* Passive = CastChecked<UUnitPassiveSkill>(Unit->GetEquippedSkills()[0]);
    FUnitDamageRequest Context; FUnitDamageResult Result; Context.Source = EUnitDamageSource::Triggered;
    TestFalse(TEXT("Triggered damage cannot activate passive by default"), Passive->ShouldActivate(EUnitTrigger::BasicAttackHit, Context, Result));
    TestEqual(TEXT("Filtered event does not count"), Passive->Counter, 0);
    Context.Source = EUnitDamageSource::BasicAttack;
    Context.TriggerChain.Add(Passive->Settings.SkillId);
    Passive->bAllowTriggeredEvents = true;
    TestFalse(TEXT("Same skill cannot reenter its own chain"), Passive->ShouldActivate(EUnitTrigger::BasicAttackHit, Context, Result));
    TestEqual(TEXT("Cycle event does not count"), Passive->Counter, 0);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FUnitSkillBehaviorParityTest, "ProjectA.Unit.Skills.BehaviorBaseline",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FUnitSkillBehaviorParityTest::RunTest(const FString& Parameters)
{
    using namespace UnitSkillTests;
    UDataTable* Table = LoadObject<UDataTable>(nullptr, TEXT("/Game/Data/DT_Units.DT_Units"));
    if (!TestNotNull(TEXT("DT"), Table)) return false;
    const auto Run = [this](TSubclassOf<UUnitSkillBase> Class, int32 Stars)
    {
        FFixture F; FUnitDefinition Data = FFixture::Data();
        Data.SkillClasses.Add(Class);
        ABattleUnitBase* A = F.Spawn(TEXT("Caster"), Data, EBattleTeam::Player, 0);
        ABattleUnitBase* B = F.Spawn(TEXT("Target"), FFixture::Data(), EBattleTeam::Enemy, 1);
        ABattleUnitBase* C = F.Spawn(TEXT("AreaTarget"), FFixture::Data(), EBattleTeam::Enemy, 2);
        if (!A || !B || !C) { AddError(TEXT("Parity fixture initialization failed")); return TArray<float>(); }
        A->SetStarLevel(Stars); A->SetCombatRoster({A, B, C});
        A->StartCombat(); B->StartCombat(); C->StartCombat(); A->CurrentTarget = B;
        A->GainMana(1000.f);
        TestTrue(TEXT("Configured active starts"), A->TryCastSkill());
        const int32 Id = A->ActiveActionId;
        TestTrue(TEXT("Configured active commits"), A->CommitSkillEffect(Id)); A->FinishAction(Id);
        if (Class->GetDefaultObject<UUnitSkillBase>()->Settings.bProjectile) A->Tick(0.6f);
        else if (Class->GetDefaultObject<UUnitSkillBase>()->IsA<URogueWeakPointSkill>())
        {
            A->TryBasicAttack(); A->CommitAttackHit(A->ActiveActionId); A->FinishAction(A->ActiveActionId);
        }
        return TArray<float>{A->CurrentShield, A->FinalStats.AttackSpeed, B->CurrentHP, C->CurrentHP, A->CurrentMana};
    };
    for (FName Name : {FName(TEXT("Knight")), FName(TEXT("Mage")), FName(TEXT("Archer")), FName(TEXT("Rogue"))})
    {
        const FUnitDefinition* Row = Table->FindRow<FUnitDefinition>(Name, TEXT("Parity"));
        if (!Row || Row->SkillClasses.Num() != 1) { AddError(TEXT("Migrated skill class missing")); continue; }
        for (int32 Stars : {1, 2})
        {
            // DT 정리 전 확인한 결과. 검사 유닛은 AD=10/18, 기본 공속=1, 적 HP=1000이다.
            // 보호막/공속/주 대상 HP/범위 대상 HP/남은 마나 순서로 비교한다.
            TArray<float> Expected;
            if (Name == TEXT("Knight")) Expected = {Stars == 1 ? 30.f : 54.f, 1.f, 1000.f, 1000.f, 0.f};
            else if (Name == TEXT("Mage")) Expected = {0.f, 1.f, Stars == 1 ? 900.f : 676.f, Stars == 1 ? 900.f : 676.f, 0.f};
            else if (Name == TEXT("Archer")) Expected = {0.f, Stars == 1 ? 1.5f : 1.8f, 1000.f, 1000.f, 0.f};
            else Expected = {0.f, 1.f, Stars == 1 ? 980.f : 964.f, 1000.f, 10.f};
            const TArray<float> Migrated = Run(Row->SkillClasses[0], Stars);
            if (!TestEqual(TEXT("Same observed values"), Migrated.Num(), Expected.Num())) continue;
            for (int32 Index = 0; Index < Migrated.Num(); ++Index)
                TestTrue(*FString::Printf(TEXT("%s %d-star outcome[%d] preserved"), *Name.ToString(), Stars, Index), FMath::IsNearlyEqual(Migrated[Index], Expected[Index]));
        }
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FUnitSkillProjectileLifetimeTest, "ProjectA.Unit.Skills.ProjectileSnapshotAndCasterDeath",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FUnitSkillProjectileLifetimeTest::RunTest(const FString& Parameters)
{
    using namespace UnitSkillTests;
    FFixture F; FUnitDefinition Data = FFixture::Data(); Data.SkillClasses = {UMageFireballSkill::StaticClass()};
    ABattleUnitBase* A = F.Spawn(TEXT("Mage"), Data, EBattleTeam::Player, 0);
    ABattleUnitBase* B = F.Spawn(TEXT("Enemy"), FFixture::Data(), EBattleTeam::Enemy, 1);
    if (!A || !B) return false;
    A->StartCombat(); B->StartCombat(); A->CurrentTarget = B; A->GainMana(1000.f);
    TestTrue(TEXT("Cast starts"), A->TryCastSkill());
    TestTrue(TEXT("Projectile launched"), A->CommitSkillEffect(A->ActiveActionId));
    TestEqual(TEXT("No damage at launch"), B->CurrentHP, 1000.f);
    // 발사된 탄은 설정/능력치 변경과 시전자 사망에 영향받지 않는다.
    A->GetEquippedSkills()[0]->Settings.Effects[0].BaseValue = 9999.f;
    FUnitDamageRequest Lethal; Lethal.Attacker = B; Lethal.RawDamage = 10000.f;
    A->ReceiveDamage(Lethal); TestTrue(TEXT("Caster died"), A->bIsDead);
    A->Tick(0.6f);
    TestEqual(TEXT("Launched skill survives caster death with original damage"), B->CurrentHP, 900.f);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FUnitSkillSeparatedTimingTest, "ProjectA.Unit.Skills.SeparatedCastTiming",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FUnitSkillSeparatedTimingTest::RunTest(const FString& Parameters)
{
    using namespace UnitSkillTests;
    for (const bool bNotify : {false, true})
    {
        FFixture F; FUnitDefinition Data = FFixture::Data();
        Data.SkillClasses = {UKnightShieldSkill::StaticClass()};
        ABattleUnitBase* Unit = F.Spawn(TEXT("Caster"), Data, EBattleTeam::Player, 0);
        if (!TestNotNull(TEXT("Timing caster"), Unit)) return false;
        UUnitActiveSkill* Skill = Cast<UUnitActiveSkill>(Unit->GetEquippedSkills()[0]);
        if (!TestNotNull(TEXT("Active timing settings"), Skill)) return false;
        Skill->bUseSeparateCastTiming = true;
        Skill->WindupSeconds = 0.3f; Skill->RecoverySeconds = 0.2f;
        Skill->Settings.bUseAnimNotify = bNotify;
        Unit->StartCombat(); Unit->GainMana(1000.f);
        TestTrue(TEXT("Cast starts"), Unit->TryCastSkill());
        const int32 Id = Unit->ActiveActionId;
        TestFalse(TEXT("Early finish cannot skip windup"), Unit->FinishAction(Id));
        Unit->Tick(0.1f);
        TestEqual(TEXT("No effect during initial windup"), Unit->CurrentShield, 0.f);
        if (!bNotify) TestFalse(TEXT("Stale notify cannot shorten timer windup"), Unit->CommitSkillEffect(Id));
        if (bNotify)
        {
            TestTrue(TEXT("Notify determines actual release"), Unit->CommitSkillEffect(Id));
            TestFalse(TEXT("Duplicate release is rejected"), Unit->CommitSkillEffect(Id));
            Unit->Tick(0.19f);
        }
        else
        {
            Unit->Tick(0.21f);
            TestFalse(TEXT("Timer release cannot apply twice"), Unit->CommitSkillEffect(Id));
            Unit->Tick(0.18f);
        }
        TestEqual(TEXT("Effect applied once"), Unit->CurrentShield, 30.f);
        TestTrue(TEXT("Recovery still blocks actions"), Unit->ActionState == EUnitActionState::Casting);
        TestFalse(TEXT("Early finish cannot skip recovery"), Unit->FinishAction(Id));
        Unit->Tick(0.02f);
        TestTrue(TEXT("Recovery ends without timeout grace"), Unit->ActionState == EUnitActionState::Idle);
        TestFalse(TEXT("Old action cannot finish a new cast"), Unit->FinishAction(Id));

        // 큰 프레임의 초과 시간을 선딜과 후딜에 함께 반영한다.
        Skill->Settings.bUseAnimNotify = false;
        Unit->GainMana(1000.f); Unit->TryCastSkill(); Unit->Tick(0.6f);
        TestTrue(TEXT("Large delta completes windup and recovery"), Unit->ActionState == EUnitActionState::Idle);

        // Notify 누락은 피해 없이 종료하며, 취소는 후딜 대기를 건너뛰고 정리한다.
        Unit->StopCombat();
        if (!TestTrue(TEXT("Reset before missing-notify cast"), Unit->ResetForRound())) return false;
        Unit->StartCombat();
        Skill->Settings.bUseAnimNotify = true;
        Unit->GainMana(1000.f); Unit->TryCastSkill(); Unit->Tick(0.7f);
        TestTrue(TEXT("Missing notify times out"), Unit->ActionState == EUnitActionState::Idle);
        TestTrue(TEXT("Missing notify does not add shield"), Unit->Shields.IsEmpty());
        Skill->Settings.bUseAnimNotify = false;
        Unit->GainMana(1000.f); Unit->TryCastSkill(); Unit->Tick(0.31f);
        Unit->StopCombat();
        TestTrue(TEXT("StopCombat cancels recovery immediately"), Unit->ActionState == EUnitActionState::Idle);

        // 기존 BP는 새 설정을 켜기 전까지 CastSeconds와 기존 종료 유예를 유지한다.
        Skill->bUseSeparateCastTiming = false; Skill->Settings.CastSeconds = 0.6f;
        if (!TestTrue(TEXT("Reset before legacy cast"), Unit->ResetForRound())) return false;
        Unit->StartCombat(); Unit->GainMana(1000.f); Unit->TryCastSkill();
        Unit->Tick(0.31f);
        TestTrue(TEXT("Legacy cast still waits for CastSeconds"), Unit->Shields.IsEmpty());
        Unit->Tick(0.3f);
        TestTrue(TEXT("Legacy effect releases at original time"), Unit->CurrentShield > 0.f);
        TestTrue(TEXT("Legacy timeout grace remains"), Unit->ActionState == EUnitActionState::Casting);
        Unit->Tick(0.15f);
        TestTrue(TEXT("Legacy cast finishes"), Unit->ActionState == EUnitActionState::Idle);
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FUnitSkillThreeStageTimingTest, "ProjectA.Unit.Skills.ThreeStageCastTiming",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FUnitSkillThreeStageTimingTest::RunTest(const FString& Parameters)
{
    using namespace UnitSkillTests;
    for (const bool bNotify : {false, true})
    {
        FFixture F; FUnitDefinition Data = FFixture::Data();
        Data.SkillClasses = {UKnightShieldSkill::StaticClass()};
        ABattleUnitBase* Unit = F.Spawn(TEXT("Caster"), Data, EBattleTeam::Player, 0);
        if (!TestNotNull(TEXT("Three-stage caster"), Unit)) return false;
        UUnitActiveSkill* Skill = Cast<UUnitActiveSkill>(Unit->GetEquippedSkills()[0]);
        if (!TestNotNull(TEXT("Active skill"), Skill)) return false;
        Skill->bUseSeparateCastTiming = Skill->bUseSeparateCastMontages = true;
        Skill->WindupSeconds = 0.1f; Skill->CastingSeconds = 0.4f; Skill->RecoverySeconds = 0.2f;
        Skill->Settings.bUseAnimNotify = bNotify;
        Unit->StartCombat(); Unit->GainMana(1000.f);
        if (!TestTrue(TEXT("Three-stage cast starts"), Unit->TryCastSkill())) return false;
        const int32 Id = Unit->ActiveActionId;
        Unit->Tick(0.09f);
        TestFalse(TEXT("Cannot release during initial delay"), Unit->CommitSkillEffect(Id));
        TestFalse(TEXT("Cannot finish during initial delay"), Unit->FinishAction(Id));
        Unit->Tick(0.12f);
        TestEqual(TEXT("No effect while charging"), Unit->CurrentShield, 0.f);
        TestFalse(TEXT("Charging notify cannot release early"), Unit->CommitSkillEffect(Id));
        Unit->Tick(0.3f);
        if (bNotify)
        {
            TestEqual(TEXT("Release phase waits for impact notify"), Unit->CurrentShield, 0.f);
            TestTrue(TEXT("Release phase accepts impact notify"), Unit->CommitSkillEffect(Id));
        }
        TestEqual(TEXT("Effect fires once after delay plus casting time"), Unit->CurrentShield, 30.f);
        TestFalse(TEXT("Duplicate release is rejected"), Unit->CommitSkillEffect(Id));
        TestFalse(TEXT("Release cannot skip recovery"), Unit->FinishAction(Id));
        Unit->Tick(0.18f);
        TestTrue(TEXT("Recovery keeps cast action"), Unit->ActionState == EUnitActionState::Casting);
        Unit->Tick(0.03f);
        TestTrue(TEXT("Three stages complete"), Unit->ActionState == EUnitActionState::Idle);

        Skill->Settings.bUseAnimNotify = false;
        Unit->GainMana(1000.f); Unit->TryCastSkill(); Unit->Tick(0.21f);
        Unit->StopCombat(); Unit->Tick(1.f);
        TestTrue(TEXT("Cancelled charging does not release later"), Unit->Shields.IsEmpty());
        TestTrue(TEXT("Cancelled charging returns idle"), Unit->ActionState == EUnitActionState::Idle);

        if (!TestTrue(TEXT("Reset three-stage caster"), Unit->ResetForRound())) return false;
        Skill->WindupSeconds = Skill->CastingSeconds = 0.f;
        Skill->RecoverySeconds = 0.1f;
        Unit->StartCombat(); Unit->GainMana(1000.f); Unit->TryCastSkill(); Unit->Tick(0.01f);
        TestEqual(TEXT("Zero delay and charge still release once"), Unit->CurrentShield, 30.f);
        Unit->Tick(0.1f);
        TestTrue(TEXT("Zero delay and charge finish"), Unit->ActionState == EUnitActionState::Idle);
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBishopVictoryBlessingTest, "ProjectA.Unit.Bishop.VictoryBlessing",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FBishopVictoryBlessingTest::RunTest(const FString& Parameters)
{
    using namespace UnitSkillTests;
    const FName BlessingId(TEXT("BishopVictoryBlessing"));
    FFixture F; FUnitDefinition Data = FFixture::Data();
    Data.BaseStats.AttackDamage = 100.f; Data.BaseStats.AbilityPower = 100.f;
    Data.BaseStats.AttackSpeed = 0.75f; Data.BaseStats.StartMana = 60.f; Data.BaseStats.MaxMana = 120.f;
    Data.SkillClasses = {UBishopVictoryBlessingSkill::StaticClass()};
    ABattleUnitBase* First = F.Spawn(TEXT("Bishop1"), Data, EBattleTeam::Player, 0);
    ABattleUnitBase* Second = F.Spawn(TEXT("Bishop2"), Data, EBattleTeam::Player, 1);
    Data.SkillClasses = {UKnightShieldSkill::StaticClass()};
    ABattleUnitBase* Ally = F.Spawn(TEXT("Ally"), Data, EBattleTeam::Player, 2);
    ABattleUnitBase* Dead = F.Spawn(TEXT("Dead"), Data, EBattleTeam::Player, 3);
    ABattleUnitBase* Bench = F.Spawn(TEXT("Bench"), Data, EBattleTeam::Player, 4);
    ABattleUnitBase* Enemy = F.Spawn(TEXT("Enemy"), Data, EBattleTeam::Enemy, 5);
    if (!First || !Second || !Ally || !Dead || !Bench || !Enemy) { AddError(TEXT("Could not create Bishop fixture")); return false; }
    int32 ApplicationCues = 0, ApplicationSounds = 0, ReleaseSounds = 0;
    USoundBase* AppliedSound = NewObject<USoundWave>(F.World);
    USoundBase* ReleaseSound = NewObject<USoundWave>(F.World);
    for (auto* Bishop : {First, Second})
    {
        auto* Skill = Bishop->GetEquippedSkills()[0];
        Skill->Presentation.Applied.Sound = AppliedSound;
        Skill->Presentation.Release.Sound = ReleaseSound;
        Skill->Presentation.State.Glow.Strength = 1.f;
    }
    for (auto* Unit : {First, Second, Ally, Dead, Bench, Enemy})
        Unit->SkillPresentation->OnCueRequested.AddLambda([&](const FSkillPresentationCue& Cue, const FVector&, bool bSound)
        {
            if (Cue.Sound == AppliedSound) { ++ApplicationCues; if (bSound) ++ApplicationSounds; }
            if (Cue.Sound == ReleaseSound && bSound) ++ReleaseSounds;
        });
    TestTrue(TEXT("Waiting ally is placed on bench"), Bench->SetWaitingPlacement(FVector(0, -1000, 0)));
    TArray<ABattleUnitBase*> Roster = {First, Second, Ally, Dead, Bench, Enemy};
    for (ABattleUnitBase* Unit : Roster) Unit->SetCombatRoster(Roster);
    Second->SetStarLevel(2);
    for (ABattleUnitBase* Unit : {First, Second, Ally, Dead, Enemy}) Unit->StartCombat();
    FUnitDamageRequest Fatal; Fatal.RawDamage = 10000.f; Fatal.Type = EUnitDamageType::TrueDamage;
    TestTrue(TEXT("Dead ally dies before blessing"), Dead->ReceiveDamage(Fatal).bKilled);
    FUnitStatModifier Other; Other.AttackSpeedBonus = 0.2f;
    Ally->AddModifier(TEXT("OtherSkill"), Other, 20.f);

    TestEqual(TEXT("Bishop begins at 60 mana"), First->CurrentMana, 60.f);
    First->GainMana(60.f);
    TestTrue(TEXT("Bishop casts at 120 mana"), First->TryCastSkill());
    First->Tick(0.34f);
    TestEqual(TEXT("No early blessing"), Ally->FinalStats.AttackDamage, 100.f);
    First->Tick(0.02f);
    TestTrue(TEXT("Self receives AD buff"), FMath::IsNearlyEqual(First->FinalStats.AttackDamage, 130.f));
    TestTrue(TEXT("Ally receives AD buff"), FMath::IsNearlyEqual(Ally->FinalStats.AttackDamage, 130.f));
    TestTrue(TEXT("Ally receives AP buff"), FMath::IsNearlyEqual(Ally->FinalStats.AbilityPower, 130.f));
    TestTrue(TEXT("Attack speed bonuses add across skills"), FMath::IsNearlyEqual(Ally->FinalStats.AttackSpeed, 1.2f));
    TestTrue(TEXT("Enemy excluded"), !Enemy->ActiveModifiers.ContainsByPredicate([&](const FUnitTimedModifier& E) { return E.EffectId == BlessingId; }));
    TestTrue(TEXT("Dead ally excluded"), Dead->ActiveModifiers.IsEmpty());
    TestTrue(TEXT("Bench ally excluded"), Bench->ActiveModifiers.IsEmpty());
    TestEqual(TEXT("Only three living board allies get application cues"), ApplicationCues, 3);
    TestEqual(TEXT("Army-wide application sound plays once"), ApplicationSounds, 1);
    TestEqual(TEXT("Blessing release sound plays once"), ReleaseSounds, 1);
    TestEqual(TEXT("Recipient loop follows actual buff state"), Ally->SkillPresentation->GetActiveStateVisualCount(), 1);
    TestEqual(TEXT("Buff does not block basic-hit mana"), Ally->GainMana(10.f), 10.f);

    Ally->Tick(2.f);
    Second->GainMana(60.f);
    TestTrue(TEXT("Second Bishop casts"), Second->TryCastSkill());
    Second->Tick(0.36f);
    int32 Count = 0;
    for (const FUnitTimedModifier& E : Ally->ActiveModifiers)
        if (E.EffectId == BlessingId) { ++Count; TestEqual(TEXT("Reapplication refreshes five seconds"), E.RemainingSeconds, 5.f); }
    TestEqual(TEXT("Multiple Bishops share one buff"), Count, 1);
    TestEqual(TEXT("Reapplication does not duplicate sustained visual"), Ally->SkillPresentation->GetActiveStateVisualCount(), 1);
    TestEqual(TEXT("Second cast replays application cue for all three allies"), ApplicationCues, 6);
    TestEqual(TEXT("Second cast has one more application sound"), ApplicationSounds, 2);
    TestTrue(TEXT("Second Bishop does not stack the buff"), FMath::IsNearlyEqual(Ally->FinalStats.AttackDamage, 130.f));
    // 180 * 1.3 등의 float 곱셈 오차를 허용하되 실제 중첩 차이는 구분한다.
    TestTrue(TEXT("Star level does not multiply buff percentage"), FMath::IsNearlyEqual(Second->FinalStats.AttackDamage, 234.f, 0.001f));
    First->ReceiveDamage(Fatal); Second->ReceiveDamage(Fatal);
    TestEqual(TEXT("Target visual survives both casters dying"), Ally->SkillPresentation->GetActiveStateVisualCount(), 1);
    TestTrue(TEXT("Buff survives both casters dying"), FMath::IsNearlyEqual(Ally->FinalStats.AttackDamage, 130.f));
    Ally->Tick(4.9f);
    TestTrue(TEXT("Buff remains before expiry"), FMath::IsNearlyEqual(Ally->FinalStats.AbilityPower, 130.f));
    Ally->Tick(0.2f);
    TestEqual(TEXT("AD restored after expiry"), Ally->FinalStats.AttackDamage, 100.f);
    TestEqual(TEXT("AP restored after expiry"), Ally->FinalStats.AbilityPower, 100.f);
    TestEqual(TEXT("Buff expiry clears recipient visual"), Ally->SkillPresentation->GetActiveStateVisualCount(), 0);
    TestTrue(TEXT("Other skill remains after expiry"), FMath::IsNearlyEqual(Ally->FinalStats.AttackSpeed, 0.9f, 0.0001f));

    // 사망한 대상의 축복은 즉시 제거하고 다른 효과는 기존 수명 정책을 유지한다.
    FUnitStatModifier OnDeath; OnDeath.AttackDamagePercent = 0.3f; OnDeath.bRemoveOnDeath = true;
    Ally->AddModifier(BlessingId, OnDeath, 5.f);
    Ally->ReceiveDamage(Fatal);
    TestTrue(TEXT("Recipient death removes blessing immediately"), !Ally->ActiveModifiers.ContainsByPredicate([&](const FUnitTimedModifier& E) { return E.EffectId == BlessingId; }));
    TestTrue(TEXT("Temporary effect applied before combat cleanup"), Enemy->AddModifier(BlessingId, OnDeath, 5.f));
    Enemy->StopCombat();
    TestTrue(TEXT("StopCombat clears temporary buffs"), Enemy->ActiveModifiers.IsEmpty());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FUnitSkillAssetTest, "ProjectA.Unit.Skills.MigratedAssets",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FUnitSkillAssetTest::RunTest(const FString& Parameters)
{
    using namespace UnitSkillTests;
    FFixture F;
    UDataTable* Table = LoadObject<UDataTable>(nullptr, TEXT("/Game/Data/DT_Units.DT_Units"));
    if (!TestNotNull(TEXT("DT_Units"), Table)) return false;
    for (FName Name : {FName(TEXT("Knight")), FName(TEXT("Mage")), FName(TEXT("Archer")), FName(TEXT("Rogue"))})
    {
        const FUnitDefinition* Row = Table->FindRow<FUnitDefinition>(Name, TEXT("SkillAssetTest"));
        if (!TestNotNull(*Name.ToString(), Row)) continue;
        TestTrue(TEXT("DT stores one skill class"), Row->SkillClasses.Num() == 1);
        TestNull(TEXT("Legacy skill field removed from schema"), FUnitDefinition::StaticStruct()->FindPropertyByName(TEXT("Skills")));
        ABattleUnitBase* Unit = F.World->SpawnActor<ABattleUnitBase>();
        FDataTableRowHandle Handle; Handle.DataTable = Table; Handle.RowName = Name; FString Error;
        TestTrue(*FString::Printf(TEXT("%s initializes: %s"), *Name.ToString(), *Error), Unit->InitializeUnit(Handle, EBattleTeam::Player, 1, Error));
        TestEqual(TEXT("Exactly one runtime skill"), Unit->GetEquippedSkills().Num(), 1);
        TestTrue(TEXT("Active unit uses mana"), Unit->UsesMana());
    }
    return true;
}
#endif
