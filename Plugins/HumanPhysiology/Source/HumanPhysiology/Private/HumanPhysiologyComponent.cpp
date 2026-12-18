#include "HumanPhysiologyComponent.h"
#include "Engine/Engine.h"

UHumanPhysiologyComponent::UHumanPhysiologyComponent()
{
    PrimaryComponentTick.bCanEverTick = true;
    PrimaryComponentTick.TickInterval = 0.25f;
}

void UHumanPhysiologyComponent::BeginPlay()
{
    Super::BeginPlay();
    if (bRestoredBeforePlay) { return; }
    ResetBody();
    if (bStartWithTestIncident)
    {
        ApplyTestIncident(StartingIncident);
    }
}

void UHumanPhysiologyComponent::TickComponent(float DeltaTime, ELevelTick TickType,
    FActorComponentTickFunction* TickFunction)
{
    Super::TickComponent(DeltaTime, TickType, TickFunction);
    if (bAdvanceAutomatically && !Body.bDead)
    {
        AdvanceSimulation(DeltaTime * FMath::Clamp(SimulationRate, 0.0, 3600.0));
    }
    if (bShowDebugVitals && GEngine && GetWorld() && GetWorld()->GetNetMode() != NM_DedicatedServer)
    {
        const FHumanVitals Vitals = GetVitals();
        const FString Name = GetNameSafe(GetOwner());
        const FString Awareness = UEnum::GetValueAsString(Vitals.Consciousness);
        const FString Message = Body.Detail==EHumanDetail::Simple ?
            FString::Printf(TEXT("%s | %s | Simple | Pain %.0f%% | Walk %.0f%% | Work %.0f%%"),
                *Name,*Awareness,Vitals.Pain*100.,Vitals.WalkingCapacity*100.,Vitals.WorkCapacity*100.) :
            FString::Printf(
            TEXT("%s | %s | %d/%d mmHg | %d bpm | %d breaths/min | %.2f L | Pain %.0f%% | Walk %.0f%%"),
            *Name, *Awareness, Vitals.SystolicMmHg, Vitals.DiastolicMmHg,
            Vitals.PulseBpm, Vitals.BreathsPerMinute, Body.BloodLitres, Vitals.Pain * 100.0,
            Vitals.WalkingCapacity * 100.0);
        GEngine->AddOnScreenDebugMessage(static_cast<uint64>(GetUniqueID()), 0.6f, FColor::White, Message);
    }
}

void UHumanPhysiologyComponent::ResetBody()
{
    const EHumanConsciousness Previous = GetVitals().Consciousness;
    if (bPublishing) { return; }
    Profile.MassKg = FMath::IsFinite(Profile.MassKg) ? FMath::Clamp(Profile.MassKg,30.,250.) : 70.;
    Profile.BloodMlPerKg = FMath::IsFinite(Profile.BloodMlPerKg) ? FMath::Clamp(Profile.BloodMlPerKg,45.,100.) : 70.;
    Body = HumanPhysiology::CreateBody(Profile);
    Body.Detail = StartingDetail<=EHumanDetail::Detailed ? StartingDetail : EHumanDetail::Detailed;
    bRestoredBeforePlay=false;
    LastSequence=0;
    Timeline.Reset();
    Publish(TEXT("Reset"));
    NotifyConsciousnessChange(Previous);
}

FHumanVitals UHumanPhysiologyComponent::GetVitals() const
{
    return HumanPhysiology::EstimateVitals(Body, ExertionMet, AcuteStress);
}

int32 UHumanPhysiologyComponent::ApplyInjury(EHumanRegion Region, EHumanInjury Injury,
    double Severity, double BleedingLitresPerHour)
{
    const EHumanConsciousness Previous = GetVitals().Consciousness;
    if (bPublishing) {return 0;}
    const int32 Id = HumanPhysiology::Injure(Body, Region, Injury, Severity, BleedingLitresPerHour);
    if (Id > 0)
    {
        Record(TEXT("Injury"), Id);
        NotifyConsciousnessChange(Previous);
    }
    return Id;
}

bool UHumanPhysiologyComponent::ApplyInitialLoss(int32 InjuryId, double Litres)
{
    const auto Previous=GetVitals().Consciousness;
    if (bPublishing || !HumanPhysiology::InitialLoss(Body,InjuryId,Litres)) { return false; }
    Record(TEXT("InitialLoss"),InjuryId);
    if (Body.bDead) { Record(Body.CauseOfDeath); }
    NotifyConsciousnessChange(Previous);
    return true;
}

bool UHumanPhysiologyComponent::ApplyTreatment(int32 InjuryId, EHumanCare Care)
{
    const EHumanConsciousness Previous = GetVitals().Consciousness;
    if (bPublishing || !HumanPhysiology::Treat(Body, InjuryId, Care))
    {
        return false;
    }
    Record(FName(*UEnum::GetValueAsString(Care)), InjuryId);
    NotifyConsciousnessChange(Previous);
    return true;
}

bool UHumanPhysiologyComponent::SetWoundContext(int32 InjuryId, double Contamination, bool bRetainedObject)
{
    FHumanInjuryRecord* Injury = Body.Injuries.FindByPredicate(
        [InjuryId](const FHumanInjuryRecord& Item) { return Item.Id == InjuryId; });
    if (bPublishing || Body.Detail==EHumanDetail::Simple || (Body.Detail==EHumanDetail::Standard && Contamination!=0.) || Body.bDead || !Injury || !FMath::IsFinite(Contamination) || Injury->HealingFraction >= 1.0)
    {
        return false;
    }
    const bool bPenetrating = Injury->Kind == EHumanInjury::PenetratingWound;
    if ((!bPenetrating && bRetainedObject) || (!bPenetrating && Injury->Kind != EHumanInjury::Burn
        && Injury->Kind != EHumanInjury::Abrasion && Injury->Kind != EHumanInjury::Laceration))
    {
        return false;
    }
    Injury->Contamination = FMath::Clamp(Contamination, 0.0, 1.0);
    Injury->bRetainedObject = bRetainedObject;
    Record(TEXT("WoundContext"), InjuryId);
    return true;
}

bool UHumanPhysiologyComponent::SetColdExposure(double CoolingCPerHour)
{
    if (bPublishing || Body.Detail==EHumanDetail::Simple || Body.bDead || !FMath::IsFinite(CoolingCPerHour) || CoolingCPerHour <= 0.0)
    {
        return false;
    }
    Body.ColdExposureCPerHour = FMath::Min(CoolingCPerHour, 5.0);
    Body.bRewarming = false;
    Record(TEXT("ColdExposure"));
    return true;
}

bool UHumanPhysiologyComponent::StartRewarming()
{
    if (bPublishing || Body.Detail==EHumanDetail::Simple || Body.bDead || Body.bRewarming
        || (Body.ColdExposureCPerHour <= 0.0 && Body.CoreTemperatureC >= 37.0))
    {
        return false;
    }
    Body.ColdExposureCPerHour = 0.0;
    Body.bRewarming = true;
    Record(TEXT("ProtectedFromCold"));
    return true;
}

bool UHumanPhysiologyComponent::ApplyBloodReplacement(double Litres)
{
    const EHumanConsciousness Previous = GetVitals().Consciousness;
    if (bPublishing || !HumanPhysiology::ReplaceBlood(Body, Litres))
    {
        return false;
    }
    Record(TEXT("BloodReplacement"));
    NotifyConsciousnessChange(Previous);
    return true;
}

TArray<int32> UHumanPhysiologyComponent::ApplyTestIncident(EHumanIncident Incident)
{
    TArray<int32> Injuries;
    if (bPublishing || Body.bDead)
    {
        return Injuries;
    }
    switch (Incident)
    {
    case EHumanIncident::AnkleSprain:
        Injuries.Add(ApplyInjury(EHumanRegion::LeftFoot, EHumanInjury::Sprain, 0.35));
        break;
    case EHumanIncident::IsolatedFracture:
        Injuries.Add(ApplyInjury(EHumanRegion::RightLeg, EHumanInjury::Fracture, 0.55, 0.0));
        break;
    case EHumanIncident::ExternalBleeding:
        Injuries.Add(ApplyInjury(EHumanRegion::LeftLeg, EHumanInjury::Laceration, 0.90));
        break;
    case EHumanIncident::MixedBluntTrauma:
        Injuries.Add(ApplyInjury(EHumanRegion::RightLeg, EHumanInjury::Fracture, 0.55, 0.0));
        Injuries.Add(ApplyInjury(EHumanRegion::Abdomen, EHumanInjury::InternalBleeding, 0.70, 2.0));
        break;
    case EHumanIncident::CatastrophicTrauma:
    {
        const EHumanConsciousness Previous = GetVitals().Consciousness;
        const int32 HeadInjury = HumanPhysiology::Injure(Body, EHumanRegion::Head, EHumanInjury::Fracture, 1.0, 0.0);
        Injuries.Add(HeadInjury);
        Record(TEXT("Injury"), HeadInjury);
        // An authored fatal impact is distinct from a later death due to blood loss.
        Body.bDead = true;
        Body.CauseOfDeath = TEXT("CatastrophicTrauma");
        Record(Body.CauseOfDeath, HeadInjury);
        NotifyConsciousnessChange(Previous);
        break;
    }
    }
    return Injuries;
}

void UHumanPhysiologyComponent::AdvanceSimulation(double SimulatedSeconds)
{
    if (bPublishing || !FMath::IsFinite(SimulatedSeconds) || SimulatedSeconds <= 0.0 || SimulatedSeconds>86400.0 || Body.bDead)
    {
        return;
    }
    const EHumanConsciousness Previous = GetVitals().Consciousness;
    while (SimulatedSeconds>0 && !Body.bDead)
    {
        const double Part=FMath::Min(3600.,SimulatedSeconds);
        HumanPhysiology::Advance(Body, Part);
        SimulatedSeconds-=Part;
    }
    Publish(TEXT("Advanced"));
    if (Body.bDead)
    {
        Record(Body.CauseOfDeath);
    }
    NotifyConsciousnessChange(Previous);
}

void UHumanPhysiologyComponent::Record(FName Event, int32 InjuryId)
{
    FHumanClinicalEvent& Entry = Timeline.AddDefaulted_GetRef();
    Entry.SimulatedSeconds = Body.SimulatedSeconds;
    Entry.Event = Event;
    Entry.InjuryId = InjuryId;
    Publish(Event,InjuryId);
}

void UHumanPhysiologyComponent::NotifyConsciousnessChange(EHumanConsciousness Previous)
{
    const EHumanConsciousness Current = GetVitals().Consciousness;
    if (Current != Previous)
    {
        TGuardValue<bool> Lock(bPublishing,true);
        OnConsciousnessChanged.Broadcast(Current);
    }
}
