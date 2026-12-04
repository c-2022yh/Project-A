#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "../BattleUnitBase.h"
#include "../BoardTile.h"
#include "../Skills/SniperPrecisionShotSkill.h"
#include "../Presentation/SkillPresentationComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Engine/DataTable.h"
#include "Materials/Material.h"
#include "Sound/SoundWave.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSniperPrecisionPresentationTest, "ProjectA.Unit.SniperPrecisionShot.PresentationLifecycle",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FSniperPrecisionPresentationTest::RunTest(const FString& Parameters)
{
    UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
    GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
    UDataTable* Table = NewObject<UDataTable>(World);
    Table->RowStruct = FUnitDefinition::StaticStruct();
    FUnitDefinition Data;
    Data.BaseStats.MaxHealth = 10000.f;
    Data.BaseStats.AttackDamage = 100.f;
    Data.BaseStats.CriticalChance = 0.f;
    Data.BaseStats.AttackRange = 5;
    Data.BasicAttack.Delivery = EUnitAttackDelivery::Projectile;
    Data.BasicAttack.ProjectileSpeed = 1000.f;
    Data.BasicAttack.ProjectileMaxLifetime = 20.f;
    Data.BasicAttack.ProjectileVisual.Scale = FVector(3.f);
    Data.SkillClasses = {USniperPrecisionShotSkill::StaticClass()};
    const auto Spawn = [&](FName Name, EBattleTeam Team, int32 Q)
    {
        Table->AddRow(Name, Data);
        auto* Unit = World->SpawnActor<ABattleUnitBase>();
        FDataTableRowHandle Row; Row.DataTable = Table; Row.RowName = Name;
        FString Error; Unit->InitializeUnit(Row, Team, 1, Error);
        auto* Tile = World->SpawnActor<ABoardTile>();
        Tile->HexQ = Q; Tile->HexR = 0;
        Tile->TeamType = Team == EBattleTeam::Player ? EBoardTileTeam::Player : EBoardTileTeam::Enemy;
        Tile->SetActorLocation(FVector(Q * 500.f, 0, 0));
        Unit->PlaceOnTile(Tile); Unit->StartCombat(); return Unit;
    };
    ABattleUnitBase* Caster = Spawn(TEXT("Sniper"), EBattleTeam::Player, 0);
    ABattleUnitBase* Target = Spawn(TEXT("Target"), EBattleTeam::Enemy, 1);
    auto* Skill = CastChecked<USniperPrecisionShotSkill>(Caster->GetEquippedSkills()[0]);
    Skill->Presentation.State.Glow.Strength = 30.f;
    Skill->ProjectileMaterial = NewObject<UMaterial>(World);
    Skill->Presentation.Release.Sound = NewObject<USoundWave>(World);
    Skill->Presentation.Impact.Sound = NewObject<USoundWave>(World);
    USoundBase* OriginalImpact = Skill->Presentation.Impact.Sound;
    int32 Releases = 0, Impacts = 0;
    Caster->SkillPresentation->OnCueRequested.AddLambda([&](const FSkillPresentationCue& Cue, const FVector&, bool)
    { if (Cue.Sound == Skill->Presentation.Release.Sound) ++Releases; });
    Target->SkillPresentation->OnCueRequested.AddLambda([&](const FSkillPresentationCue& Cue, const FVector&, bool)
    { if (Cue.Sound == OriginalImpact) ++Impacts; });
    const auto Begin = [&]()
    {
        Caster->AttackCooldown = 0.f; Caster->CurrentTarget = Target;
        TestTrue(TEXT("Attack starts"), Caster->TryBasicAttack()); return Caster->ActiveActionId;
    };
    for (int32 Index = 0; Index < 3; ++Index)
    {
        const int32 Id = Begin();
        TestFalse(TEXT("Normal shot keeps swing notify"), Caster->ShouldSuppressBasicAttackSwingSound());
        TestTrue(TEXT("Normal shot releases"), Caster->CommitAttackHit(Id));
        Caster->FinishAction(Id);
        TestEqual(TEXT("Normal projectile scale unchanged"), Caster->Projectiles.Last().Visual.Scale, FVector(3.f));
    }
    TestEqual(TEXT("Three releases prepare fourth"), Skill->Counter, 3);
    TestEqual(TEXT("Ready glow tracked"), Caster->SkillPresentation->GetActiveStateVisualCount(), 1);
    int32 Id = Begin();
    TestTrue(TEXT("Enhanced shot suppresses ordinary swing"), Caster->ShouldSuppressBasicAttackSwingSound());
    Caster->CancelAction(false);
    TestEqual(TEXT("Cancellation preserves readiness"), Skill->Counter, 3);
    Id = Begin();
    FUnitStatModifier Stun; Stun.bStun = true;
    Caster->AddModifier(TEXT("TestStun"), Stun, 2.f);
    TestFalse(TEXT("Stun prevents release"), Caster->CommitAttackHit(Id));
    TestEqual(TEXT("Stun preserves readiness"), Skill->Counter, 3);
    TestEqual(TEXT("Stun preserves ready glow"), Caster->SkillPresentation->GetActiveStateVisualCount(), 1);
    Caster->RemoveEffect(TEXT("TestStun"));
    Caster->Definition.BasicAttack.ProjectileSpeed = 0.f;
    Id = Begin(); Caster->CommitAttackHit(Id); Caster->FinishAction(Id);
    TestEqual(TEXT("Failed launch preserves readiness"), Skill->Counter, 3);
    TestEqual(TEXT("Failed launch emits no enhanced release"), Releases, 0);
    Caster->Definition.BasicAttack.ProjectileSpeed = 1000.f;
    Id = Begin(); Caster->CommitAttackHit(Id);
    TestTrue(TEXT("Late notify remains suppressed after counter reset"), Caster->ShouldSuppressBasicAttackSwingSound());
    Caster->FinishAction(Id);
    TestEqual(TEXT("Enhanced release consumes readiness"), Skill->Counter, 0);
    TestEqual(TEXT("Ready glow cleared on release"), Caster->SkillPresentation->GetActiveStateVisualCount(), 0);
    TestEqual(TEXT("Only fourth emits release cue"), Releases, 1);
    TestEqual(TEXT("Enhanced scale multiplies base"), Caster->Projectiles.Last().Visual.Scale, FVector(6.f));
    TestTrue(TEXT("Enhanced material copied"), Caster->Projectiles.Last().Visual.Material == Skill->ProjectileMaterial);
    TestTrue(TEXT("Fourth has guaranteed crit"), Caster->Projectiles.Last().Damage.bCritical);
    TestEqual(TEXT("Only fourth has skill damage identity"), Caster->Projectiles.Last().Damage.SkillId, Skill->Settings.SkillId);
    TestTrue(TEXT("Normal projectiles have no override"), !Caster->Projectiles[0].BasicImpact.IsConfigured());
    // 비행 중 설정 변경과 발사자 사망 후에도 발사 당시 적중 연출을 보존한다.
    Skill->Presentation.Impact.Sound = nullptr;
    Skill->ProjectileMaterial = nullptr;
    Caster->Die();
    Caster->TickProjectiles(2.f);
    TestEqual(TEXT("Fourth impact survives settings change and owner death"), Impacts, 1);
    TestEqual(TEXT("All four projectiles resolved"), Caster->Projectiles.Num(), 0);
    Caster->StopCombat(); Target->StopCombat();
    TestEqual(TEXT("Round cleanup resets counter"), Skill->Counter, 0);
    World->BeginTearingDown(); GEngine->DestroyWorldContext(World); World->DestroyWorld(false);
    return true;
}
#endif
