#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "../BattleUnitBase.h"
#include "../BoardTile.h"
#include "../Skills/SpellbladeSkills.h"
#include "../Presentation/SkillPresentationComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/DataTable.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Materials/Material.h"
#include "Sound/SoundWave.h"

namespace SpellbladePresentationTests
{
    struct FFixture
    {
        UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
        UDataTable* Table = nullptr;
        FFixture()
        {
            GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
            Table = NewObject<UDataTable>(World); Table->RowStruct = FUnitDefinition::StaticStruct();
        }
        ~FFixture() { World->BeginTearingDown(); GEngine->DestroyWorldContext(World); World->DestroyWorld(false); }
        ABattleUnitBase* Spawn(FName Name, bool bSpellblade, int32 Q)
        {
            FUnitDefinition Data;
            Data.BaseStats.MaxHealth = 5000.f; Data.BaseStats.AttackDamage = 100.f;
            Data.BaseStats.AbilityPower = 100.f; Data.BaseStats.MaxMana = 80.f;
            Data.BaseStats.CriticalChance = 0.f; Data.BaseStats.AttackRange = 1;
            Data.BasicAttack.bUseAnimNotify = true;
            if (bSpellblade) Data.SkillClasses = {USpellbladeDualWieldSkill::StaticClass(), USpellbladeCrossSlashSkill::StaticClass()};
            Table->AddRow(Name, Data);
            auto* Unit = World->SpawnActor<ABattleUnitBase>();
            FDataTableRowHandle Row; Row.DataTable = Table; Row.RowName = Name;
            FString Error; Unit->InitializeUnit(Row, bSpellblade ? EBattleTeam::Player : EBattleTeam::Enemy, 1, Error);
            auto* Tile = World->SpawnActor<ABoardTile>(); Tile->HexQ = Q; Tile->HexR = 0;
            Tile->TeamType = bSpellblade ? EBoardTileTeam::Player : EBoardTileTeam::Enemy;
            Tile->SetActorLocation(FVector(Q * 500.f, 0, 0)); Unit->PlaceOnTile(Tile); Unit->StartCombat();
            return Unit;
        }
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSpellbladePresentationTest, "ProjectA.Unit.Spellblade.CastPresentationAndCleanup",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FSpellbladePresentationTest::RunTest(const FString& Parameters)
{
    using namespace SpellbladePresentationTests;
    FFixture F;
    auto* Caster = F.Spawn(TEXT("Caster"), true, 0);
    auto* Target = F.Spawn(TEXT("Target"), false, 1);
    auto* Other = F.Spawn(TEXT("Other"), false, -1);
    auto* Skill = CastChecked<USpellbladeCrossSlashSkill>(Caster->GetEquippedSkills()[1]);
    Skill->Presentation.State.Glow.Strength = 30.f;
    Skill->Presentation.Impact.Sound = NewObject<USoundWave>(F.World);
    Skill->Presentation.CastStart.Sound = NewObject<USoundWave>(F.World);
    int32 ImpactCount = 0, CastCount = 0;
    Target->SkillPresentation->OnCueRequested.AddLambda([&](const FSkillPresentationCue& Cue, const FVector&, bool)
    { if (Cue.Sound == Skill->Presentation.Impact.Sound) ++ImpactCount; });
    Caster->SkillPresentation->OnCueRequested.AddLambda([&](const FSkillPresentationCue& Cue, const FVector&, bool)
    { if (Cue.Sound == Skill->Presentation.CastStart.Sound) ++CastCount; });
    UMaterialInterface* Original = UMaterial::GetDefaultMaterial(MD_Surface);
    Caster->MainHand->SetMaterial(0, Original); Caster->OffHand->SetMaterial(0, Original);
    const auto Cast = [&]()
    {
        Caster->CurrentTarget = Target; Caster->GainMana(80.f);
        TestTrue(TEXT("Cross slash starts"), Caster->TryCastSkill());
        TestEqual(TEXT("Both hands have casting visual state"), Caster->SkillPresentation->GetActiveStateVisualCount(), 2);
        return Caster->ActiveActionId;
    };
    int32 Id = Cast();
    TestTrue(TEXT("Cross slash hit commits"), Caster->CommitSkillEffect(Id));
    TestEqual(TEXT("Physical and magic damage both apply"), Target->CurrentHP, 4700.f);
    TestEqual(TEXT("Two damage types emit only one impact cue"), ImpactCount, 1);
    TestFalse(TEXT("Duplicate skill notify rejected"), Caster->CommitSkillEffect(Id));
    TestEqual(TEXT("Cast sound emitted once"), CastCount, 1);
    TestEqual(TEXT("Both glows end immediately at hit"), Caster->SkillPresentation->GetActiveStateVisualCount(), 0);
    TestTrue(TEXT("Main hand material preserved"), Caster->MainHand->GetMaterial(0) == Original);
    TestTrue(TEXT("Off hand material preserved"), Caster->OffHand->GetMaterial(0) == Original);
    Caster->FinishAction(Id);

    Id = Cast();
    FUnitStatModifier Stun; Stun.bStun = true;
    Caster->AddModifier(TEXT("TestStun"), Stun, 2.f);
    TestEqual(TEXT("Stun interruption clears both glows"), Caster->SkillPresentation->GetActiveStateVisualCount(), 0);
    TestFalse(TEXT("Cancelled cast cannot hit"), Caster->CommitSkillEffect(Id));
    Caster->RemoveEffect(TEXT("TestStun"));

    Id = Cast();
    FUnitDamageRequest Fatal; Fatal.RawDamage = 100000.f; Fatal.Type = EUnitDamageType::TrueDamage;
    Target->ReceiveDamage(Fatal); Caster->CurrentTarget = Other;
    TestFalse(TEXT("Dead locked target fizzles"), Caster->CommitSkillEffect(Id));
    TestEqual(TEXT("No damage transfers to new target"), Other->CurrentHP, 5000.f);
    TestEqual(TEXT("Fizzle clears both glows"), Caster->SkillPresentation->GetActiveStateVisualCount(), 0);
    TestEqual(TEXT("Fizzle emits no additional impact"), ImpactCount, 1);
    Caster->FinishAction(Id); Target = Other;

    Id = Cast(); Caster->StopCombat();
    TestEqual(TEXT("Combat stop clears both glows"), Caster->SkillPresentation->GetActiveStateVisualCount(), 0);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSpellbladeSharedNotifyTest, "ProjectA.Unit.Spellblade.SharedNotifyCancellationAndDeath",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FSpellbladeSharedNotifyTest::RunTest(const FString& Parameters)
{
    using namespace SpellbladePresentationTests;
    FFixture F;
    auto* Caster = F.Spawn(TEXT("Caster"), true, 0);
    auto* Target = F.Spawn(TEXT("Target"), false, 1);
    auto* Other = F.Spawn(TEXT("Other"), false, -1);
    Caster->CurrentTarget = Target;
    TestTrue(TEXT("Combo starts"), Caster->TryBasicAttack());
    int32 Id = Caster->ActiveActionId;
    TestTrue(TEXT("First shared notify lands"), Caster->CommitAttackHit(Id));
    TestEqual(TEXT("First hit is physical half AD"), Target->CurrentHP, 4950.f);
    // 강제 타이머 비율을 지나도 Notify 모드의 마법 타격이 자동으로 먼저 나오면 안 된다.
    Caster->Tick(0.85f);
    TestEqual(TEXT("Followup waits for second notify"), Target->CurrentHP, 4950.f);
    FUnitStatModifier Stun; Stun.bStun = true;
    Caster->AddModifier(TEXT("ComboStun"), Stun, 2.f);
    TestFalse(TEXT("Old cancelled notify rejected"), Caster->CommitAttackHit(Id));
    Caster->RemoveEffect(TEXT("ComboStun"));
    Caster->CurrentTarget = nullptr; Caster->Tick(2.f); Caster->CurrentTarget = Target;
    TestTrue(TEXT("New combo starts after interruption"), Caster->TryBasicAttack());
    Id = Caster->ActiveActionId;
    TestTrue(TEXT("New combo restarts at physical hit"), Caster->CommitAttackHit(Id));
    TestEqual(TEXT("New first hit is not magic followup"), Target->CurrentHP, 4900.f);
    FUnitDamageRequest Fatal; Fatal.RawDamage = 100000.f; Fatal.Type = EUnitDamageType::TrueDamage;
    Target->ReceiveDamage(Fatal); Caster->CurrentTarget = Other;
    TestFalse(TEXT("Second notify cannot transfer from dead target"), Caster->CommitAttackHit(Id));
    TestFalse(TEXT("Third notify ignored"), Caster->CommitAttackHit(Id));
    TestEqual(TEXT("Other target untouched"), Other->CurrentHP, 5000.f);
    Caster->FinishAction(Id);
    // 일반 유닛은 여전히 첫 AttackHit만 처리한다.
    Other->CurrentTarget = Caster;
    TestTrue(TEXT("Ordinary unit attacks"), Other->TryBasicAttack());
    const int32 OrdinaryId = Other->ActiveActionId;
    TestTrue(TEXT("Ordinary first notify lands"), Other->CommitAttackHit(OrdinaryId));
    TestFalse(TEXT("Ordinary second notify ignored"), Other->CommitAttackHit(OrdinaryId));
    return true;
}
#endif
