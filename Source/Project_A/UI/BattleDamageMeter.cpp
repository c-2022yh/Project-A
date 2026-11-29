#include "BattleDamageMeter.h"
#include "../BattleUnitBase.h"

void UBattleDamageMeter::Reset() { Entries.Reset(); Indices.Reset(); Participants.Reset(); }
int32 UBattleDamageMeter::EnsureEntry(ABattleUnitBase* Unit)
{
    if (const int32* Index = Indices.Find(FObjectKey(Unit))) return *Index;
    const int32 Index = Entries.AddDefaulted();
    FBattleDamageEntry& Entry = Entries[Index];
    Entry.EntryId = Index; Entry.Unit = Unit; Entry.UnitId = Unit->UnitID;
    Entry.Label = Unit->Definition.DisplayName.IsEmpty() ? FText::FromName(Unit->UnitID) : Unit->Definition.DisplayName;
    Entry.Stars = Unit->StarLevel; Entry.Team = Unit->TeamType; Entry.Portrait = Unit->Definition.Portrait;
    Indices.Add(FObjectKey(Unit), Index);
    return Index;
}
void UBattleDamageMeter::BeginUnit(ABattleUnitBase* Unit)
{
    if (!IsValid(Unit) || !Unit->bInCombat) return;
    if (Participants.IsEmpty()) Reset();
    Participants.Add(FObjectKey(Unit)); EnsureEntry(Unit);
}
void UBattleDamageMeter::EndUnit(ABattleUnitBase* Unit) { if (Unit) Participants.Remove(FObjectKey(Unit)); }
void UBattleDamageMeter::Record(ABattleUnitBase* Victim, const FUnitDamageRequest& Request, const FUnitDamageResult& Result)
{
    ABattleUnitBase* Attacker = Request.Attacker;
    if (!Result.bApplied || !IsValid(Attacker) || !IsValid(Victim) || Attacker->GetWorld() != GetWorld()
        || Victim->GetWorld() != GetWorld() || Attacker->TeamType == Victim->TeamType
        || !Participants.Contains(FObjectKey(Victim)) || !Participants.Contains(FObjectKey(Attacker))) return;
    const float Amount = Result.HealthDamage + Result.ShieldDamage;
    if (!FMath::IsFinite(Amount) || Amount <= 0.f) return;
    FBattleDamageEntry& Entry = Entries[EnsureEntry(Attacker)];
    switch (Request.Type)
    {
        case EUnitDamageType::Physical: Entry.Physical += Amount; break;
        case EUnitDamageType::Magical: Entry.Magical += Amount; break;
        case EUnitDamageType::TrueDamage: Entry.TrueDamage += Amount; break;
    }
}
TArray<FBattleDamageEntry> UBattleDamageMeter::GetEntries(EBattleTeam Team) const
{
    TArray<FBattleDamageEntry> Result;
    for (const FBattleDamageEntry& Entry : Entries) if (Entry.Team == Team) Result.Add(Entry);
    Result.Sort([](const FBattleDamageEntry& A, const FBattleDamageEntry& B)
        { return A.Total() == B.Total() ? A.EntryId < B.EntryId : A.Total() > B.Total(); });
    return Result;
}
float UBattleDamageMeter::GetTotal(EBattleTeam Team) const
{
    float Total = 0.f; for (const auto& Entry : Entries) if (Entry.Team == Team) Total += Entry.Total(); return Total;
}
