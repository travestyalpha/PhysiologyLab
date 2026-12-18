#include "PhysiologyLabCases.h"

#include "HumanPhysiologyComponent.h"

const TArray<FLabCase>& GetLabCases()
{
    using R = EHumanRegion;
    using I = EHumanInjury;
    static const TArray<FLabCase> Cases = []
    {
        TArray<FLabCase> Definitions = {
        { TEXT("Fall from height"), TEXT("A painful leg injury and a second impact site. Compare fracture support and mobility."), {
            {R::RightLeg, I::Fracture, TEXT("Right lower leg"), 0.62, 0.0},
            {R::LeftArm, I::Contusion, TEXT("Left forearm"), 0.31, 0.0} } },
        { TEXT("Cold and wet exposure"), TEXT("A whole-body exposure case, starting after an hour of modeled cooling."), {}, 2.8, 3600.0 },
        { TEXT("Car | Belt + airbag"), TEXT("A restrained occupant with a belt-area bruise and a foot sprain."), {
            {R::Chest, I::Contusion, TEXT("Upper chest"), 0.32, 0.0},
            {R::RightFoot, I::Sprain, TEXT("Right ankle"), 0.26, 0.0} } },
        { TEXT("Car | Belt only"), TEXT("A restrained occupant with a chest injury and an associated internal bleed."), {
            {R::Chest, I::Contusion, TEXT("Anterior chest"), 0.55, 0.0},
            {R::Chest, I::InternalBleeding, TEXT("Chest, internal"), 0.54, 1.02} } },
        { TEXT("Car | Airbag only"), TEXT("An unbelted occupant in an airbag-equipped car with leg and abdominal injuries."), {
            {R::RightLeg, I::Fracture, TEXT("Right thigh"), 0.61, 0.0},
            {R::Abdomen, I::InternalBleeding, TEXT("Abdomen, internal"), 0.65, 1.7} } },
        { TEXT("Car | No belt or airbag"), TEXT("An authored multi-region injury case with a concealed bleed."), {
            {R::Head, I::Contusion, TEXT("Scalp"), 0.48, 0.0},
            {R::LeftLeg, I::Fracture, TEXT("Left thigh"), 0.68, 0.0},
            {R::Abdomen, I::InternalBleeding, TEXT("Abdomen, internal"), 0.75, 2.1} } },
        { TEXT("Motorcycle crash"), TEXT("A serious leg wound and a separate fracture. Compare early bleeding control and definitive care."), {
            {R::LeftLeg, I::Laceration, TEXT("Left lower leg"), 0.90, 5.1, 0.82},
            {R::RightArm, I::Fracture, TEXT("Right forearm"), 0.58, 0.0} } },
        { TEXT("Bicycle crash"), TEXT("A contaminated abrasion and a wrist fracture. Advance a day to compare wound recovery."), {
            {R::LeftLeg, I::Abrasion, TEXT("Left knee"), 0.42, 0.01, 0.86},
            {R::RightArm, I::Fracture, TEXT("Right wrist"), 0.43, 0.0} } },
        { TEXT("Pedestrian impact"), TEXT("A painful leg fracture with a concealed abdominal bleed. Monitor trends before escalation."), {
            {R::LeftLeg, I::Fracture, TEXT("Left lower leg"), 0.72, 0.0},
            {R::Abdomen, I::InternalBleeding, TEXT("Abdomen, internal"), 0.72, 2.0} } },
        { TEXT("Contact burn"), TEXT("A localized forearm burn. Compare prompt cooling, wound care and delayed complications."), {
            {R::LeftArm, I::Burn, TEXT("Left forearm"), 0.61, 0.0, 0.49} } },
        { TEXT("Stab wound"), TEXT("A generic penetrating wound with separate external and internal bleeding records."), {
            {R::Chest, I::PenetratingWound, TEXT("Chest wall"), 0.52, 0.62, 0.55},
            {R::Chest, I::InternalBleeding, TEXT("Chest, internal"), 0.58, 1.25} } },
        { TEXT("Impalement"), TEXT("A retained object case. Compare temporary stabilization and definitive wound care."), {
            {R::LeftArm, I::PenetratingWound, TEXT("Left upper arm"), 0.62, 0.52, 0.80, true} } },
        { TEXT("Projectile injury | Limb"), TEXT("An authored penetrating-wound pattern with severe external bleeding."), {
            {R::RightLeg, I::PenetratingWound, TEXT("Right lower leg"), 0.64, 4.8, 0.64} } },
        { TEXT("Projectile injury | Torso"), TEXT("An authored penetrating-wound pattern with concealed hemorrhage."), {
            {R::Abdomen, I::PenetratingWound, TEXT("Abdominal wall"), 0.42, 0.32, 0.58},
            {R::Abdomen, I::InternalBleeding, TEXT("Abdomen, internal"), 0.73, 2.2} } },
        { TEXT("External bleeding"), TEXT("A single authored left forearm wound. Compare external loss at the same time."), {
            {R::LeftArm, I::Laceration, TEXT("Left forearm"), 0.78, 1.2} } },
        };
        // Explicit synthetic onset amounts. These are test inputs, not measured wound volumes.
        for (auto& Case : Definitions)
        {
            for (auto& Site : Case.Injuries)
            {
                if (Site.Bleeding<=0) { continue; }
                Site.InitialLitres=Site.Kind==I::InternalBleeding ? 0.050 : Site.Kind==I::Abrasion ? 0.002 : 0.020;
            }
        }
        return Definitions;
    }();
    return Cases;
}

void ApplyLabInjury(UHumanPhysiologyComponent& Patient,const FLabInjury& Injury)
{
    const int32 Id=Patient.ApplyInjury(Injury.Region,Injury.Kind,Injury.Severity,Injury.Bleeding);
    if (Injury.InitialLitres>0) { Patient.ApplyInitialLoss(Id,Injury.InitialLitres); }
    if (Injury.Contamination>0 || Injury.bRetainedObject)
    {
        Patient.SetWoundContext(Id,Injury.Contamination,Injury.bRetainedObject);
    }
}

void StartLabCase(UHumanPhysiologyComponent& Patient, const FLabCase& Scenario)
{
    Patient.ResetBody();
    for (const auto& Injury : Scenario.Injuries) {ApplyLabInjury(Patient,Injury);}
    if (Scenario.CoolingCPerHour > 0.0)
    {
        Patient.SetColdExposure(Scenario.CoolingCPerHour);
        Patient.AdvanceSimulation(Scenario.InitialSeconds);
    }
}

int32 ApplyLabCare(UHumanPhysiologyComponent& Patient, ELabCareStage Stage)
{
    using C = EHumanCare;
    const FHumanBodyState Body = Patient.GetBodyState();
    int32 Changes = 0;
    if (Stage == ELabCareStage::FirstAid || Stage == ELabCareStage::Paramedic)
    {
        Changes += Patient.StartRewarming();
    }
    if (Stage == ELabCareStage::EmergencyDepartment && Body.BloodLitres <= Body.NormalBloodLitres * 0.8)
    {
        // Authored lab intervention increment for comparing volume support with source control.
        Changes += Patient.ApplyBloodReplacement(Body.NormalBloodLitres * 0.12);
    }
    for (const FHumanInjuryRecord& Injury : Body.Injuries)
    {
        const auto Treat = [&Patient, &Injury, &Changes](C Care)
        {
            Changes += Patient.ApplyTreatment(Injury.Id, Care);
        };
        switch (Stage)
        {
        case ELabCareStage::FirstAid:
            Treat(C::SupportObject);
            Treat(C::CoolBurn);
            Treat(C::Pressure);
            Treat(C::Dressing);
            break;
        case ELabCareStage::Paramedic:
            Treat(C::SupportObject);
            Treat(C::CoolBurn);
            Treat(C::Pressure);
            Treat(C::Dressing);
            Treat(C::Tourniquet);
            Treat(C::Splint);
            break;
        case ELabCareStage::EmergencyDepartment:
            Treat(C::ChestDrainage);
            if (Injury.Severity < 0.70) { Treat(C::FractureStabilization); }
            Treat(C::WoundCare);
            Treat(C::TreatInfection);
            break;
        case ELabCareStage::Surgery:
            if (Injury.Severity >= 0.70) { Treat(C::FractureStabilization); }
            Treat(C::SurgicalWoundCare);
            if (Injury.Kind == EHumanInjury::InternalBleeding || Injury.bTourniquet || Injury.BleedingLitresPerHour > 0.4)
            {
                Treat(C::DefinitiveBleedControl);
            }
            Treat(C::WoundCare);
            break;
        }
    }
    return Changes;
}

FString DescribeLabCare(const FHumanBodyState& Body, ELabCareStage Stage)
{
    if (Body.bDead)
    {
        return TEXT("The simulated patient has died. Reset the case to compare an earlier intervention.");
    }
    TArray<FString> Priorities;
    for (const FHumanInjuryRecord& Injury : Body.Injuries)
    {
        if (Injury.HealingFraction >= 1.0)
        {
            continue;
        }
        if (Stage == ELabCareStage::FirstAid)
        {
            if (Injury.bRetainedObject) { Priorities.AddUnique(TEXT("Retained object: stabilize it in place.")); }
            if (Injury.Kind == EHumanInjury::Burn) { Priorities.AddUnique(TEXT("Burn: prompt local cooling, then cover.")); }
            if (Injury.Kind == EHumanInjury::Fracture) { Priorities.AddUnique(TEXT("Suspected fracture: support and limit movement.")); }
            if (Injury.Kind != EHumanInjury::InternalBleeding && !Injury.bRetainedObject && Injury.BleedingLitresPerHour > 0.0)
            {
                Priorities.AddUnique(TEXT("External bleeding: prioritize bleeding control."));
            }
        }
        if (Stage == ELabCareStage::Paramedic && Injury.Kind == EHumanInjury::Fracture)
        {
            Priorities.AddUnique(TEXT("Fracture: stabilize for transport."));
        }
        if (Stage == ELabCareStage::EmergencyDepartment && Injury.InfectionBurden >= 0.2)
        {
            Priorities.AddUnique(TEXT("Established wound infection: assess and treat."));
        }
        if (Stage == ELabCareStage::Surgery && Injury.Kind == EHumanInjury::InternalBleeding && Injury.BleedingLitresPerHour > 0.0)
        {
            Priorities.AddUnique(TEXT("Ongoing internal hemorrhage: definitive source control."));
        }
        if (Stage == ELabCareStage::Surgery && Injury.bRetainedObject)
        {
            Priorities.AddUnique(TEXT("Retained object: definitive wound care under controlled conditions."));
        }
    }
    if ((Stage == ELabCareStage::FirstAid || Stage == ELabCareStage::Paramedic)
        && (Body.ColdExposureCPerHour > 0.0 || Body.CoreTemperatureC < 36.8))
    {
        Priorities.AddUnique(TEXT("Whole-body cold exposure: shelter and protect against further cooling."));
    }
    const FString CaseNotes = Priorities.IsEmpty() ? FString() : FString::Join(Priorities, TEXT("\n")) + TEXT("\n\n");
    switch (Stage)
    {
    case ELabCareStage::FirstAid:
        return CaseNotes + TEXT("Check scene safety, responsiveness and breathing. Call emergency services for serious injury. "
                    "Prioritize severe external bleeding; support suspected fractures and retained objects in place. "
                    "Cool a local burn or protect from further cold when indicated.");
    case ELabCareStage::Paramedic:
        return CaseNotes + TEXT("Reassess airway, breathing, circulation, mental state and temperature. Trend vitals, "
                    "address uncontrolled severe limb bleeding as indicated, stabilize injuries and arrange transport.");
    case ELabCareStage::EmergencyDepartment:
        return CaseNotes + TEXT("Trauma reassessment and appropriate diagnostics. Consider resuscitation for significant blood loss, "
                    "clinical wound care, tetanus assessment and treatment for established infection.");
    case ELabCareStage::Surgery:
        return CaseNotes + TEXT("Definitive source control for ongoing hemorrhage or controlled removal of a retained object where indicated. "
                    "Continue monitoring recovery after the intervention.");
    }
    return FString();
}

namespace
{
    template <typename T>
    FString EnumLabel(T Value)
    {
        return UEnum::GetDisplayValueAsText(Value).ToString();
    }
}

FString DescribeLabPatient(const UHumanPhysiologyComponent& Patient, const FLabCase& Scenario)
{
    const FHumanVitals Vitals = Patient.GetVitals();
    const FHumanBodyState Body = Patient.GetBodyState();
    const FString Cause = Body.CauseOfDeath.IsNone() ? TEXT("—") : Body.CauseOfDeath.ToString();
    double ActiveBleeding = 0.0;
    for (const FHumanInjuryRecord& Injury : Body.Injuries)
    {
        ActiveBleeding += Injury.BleedingLitresPerHour;
    }
    const TCHAR* ThermalSite = Body.CoreTemperatureC < 37.0 || Body.ColdExposureCPerHour > 0.0
        ? TEXT(" | systemic") : TEXT("");
    FString Result = FString::Printf(
        TEXT("%s  •  %.1f min since incident\n")
        TEXT("Pulse  %d bpm    Respiration  %d/min\nBP  %d/%d mmHg    Core  %.2f °C%s\n")
        TEXT("Perfusion index  %.3f    Pain  %.1f%%\nWalking  %.1f%%    Work  %.1f%%\n")
        TEXT("Blood  %.3f / %.3f L    Red cells  %.1f%%\nBleed rate  %.3f L/h    Lost  %.3f L\n")
        TEXT("Replaced  %.3f L    Plasma shift  %.3f L\nCompensation  %.3f    Low flow  %.1f s\n")
        TEXT("Exposure  %.2f °C/h    Rewarming  %s\n")
        TEXT("Mass  %.1f kg    Blood profile  %.1f mL/kg\nExertion  %.2f MET    Acute stress  %.2f\n")
        TEXT("Dead  %s    Cause  %s    Next injury ID  %d\n"),
        *EnumLabel(Vitals.Consciousness), Body.SimulatedSeconds / 60.0, Vitals.PulseBpm, Vitals.BreathsPerMinute,
        Vitals.SystolicMmHg, Vitals.DiastolicMmHg, Body.CoreTemperatureC, ThermalSite,
        Vitals.Perfusion, Vitals.Pain * 100.0, Vitals.WalkingCapacity * 100.0, Vitals.WorkCapacity * 100.0,
        Body.BloodLitres, Body.NormalBloodLitres, Body.RedCellFraction * 100.0,
        ActiveBleeding, Body.TotalBloodLostLitres, Body.BloodReplacedLitres, Body.PlasmaReplenishedLitres,
        Body.Compensation, Body.LowPerfusionSeconds, Body.ColdExposureCPerHour, Body.bRewarming ? TEXT("yes") : TEXT("no"),
        Patient.Profile.MassKg, Patient.Profile.BloodMlPerKg, Patient.ExertionMet, Patient.AcuteStress,
        Body.bDead ? TEXT("yes") : TEXT("no"), *Cause, Body.NextInjuryId);
    Result += FString::Printf(TEXT("Ventilation reserve  %.1f%%\nOxygen delivery index  %.3f\n"),
        100.0 * Vitals.VentilationReserve, Vitals.OxygenDeliveryIndex);
    Result += TEXT("\nINJURY MAP\n");
    if (Body.Injuries.IsEmpty())
    {
        Result += TEXT("No regional injuries.\n");
    }
    for (const FHumanInjuryRecord& Injury : Body.Injuries)
    {
        const int32 CaseIndex = Injury.Id - 1;
        const FString Region = EnumLabel(Injury.Region);
        const TCHAR* Site = Scenario.Injuries.IsValidIndex(CaseIndex) ? Scenario.Injuries[CaseIndex].Site : *Region;
        const FString Kind = EnumLabel(Injury.Kind);
        Result += FString::Printf(
            TEXT("\n#%d %s · %s\n%s\nSeverity  %.0f%%    Healed  %.2f%%    Bleed  %.3f L/h\n")
            TEXT("Contamination  %.0f%%    Infection burden  %.1f%%\n"),
            Injury.Id, Site, *Region, *Kind, Injury.Severity * 100.0, Injury.HealingFraction * 100.0,
            Injury.BleedingLitresPerHour, Injury.Contamination * 100.0, Injury.InfectionBurden * 100.0);
        Result += FString::Printf(TEXT("Blood lost at site  %.3f L\n"), Injury.BloodLostLitres);
        if (Injury.Kind == EHumanInjury::InternalBleeding && Injury.Region == EHumanRegion::Chest)
        {
            Result += FString::Printf(TEXT("Pleural collection  %.3f L\n"), Injury.PleuralBloodLitres);
        }
        TArray<FString> Flags;
        if (Injury.bDrainage) { Flags.Add(TEXT("Chest drainage")); }
        if (Injury.bStabilized) { Flags.Add(TEXT("Fracture stabilized")); }
        if (Injury.bPressure) { Flags.Add(TEXT("Pressure")); }
        if (Injury.bDressed) { Flags.Add(TEXT("Dressed")); }
        if (Injury.bSplinted) { Flags.Add(TEXT("Splinted")); }
        if (Injury.bDefinitiveControl) { Flags.Add(TEXT("Definitive control")); }
        if (Injury.bCooled) { Flags.Add(TEXT("Cooled")); }
        if (Injury.bRetainedObject) { Flags.Add(TEXT("Retained object")); }
        if (Injury.bObjectSupported) { Flags.Add(TEXT("Object supported")); }
        if (Injury.bTourniquet) { Flags.Add(TEXT("Tourniquet active")); }
        if (Injury.bCleaned) { Flags.Add(TEXT("Cleaned")); }
        if (Injury.bInfectionTreated) { Flags.Add(TEXT("Infection care")); }
        if (!Flags.IsEmpty())
        {
            Result += FString::Join(Flags, TEXT(" · ")) + TEXT("\n");
        }
    }
    Result += TEXT("\nTIMELINE\n");
    for (const FHumanClinicalEvent& Event : Patient.GetTimeline())
    {
        FString Name = Event.Event.ToString();
        Name.RemoveFromStart(TEXT("EHumanCare::"));
        Result += FString::Printf(TEXT("%.1f min · %s"), Event.SimulatedSeconds / 60.0, *FName::NameToDisplayString(Name, false));
        if (Event.InjuryId > 0)
        {
            Result += FString::Printf(TEXT(" · #%d"), Event.InjuryId);
        }
        Result += TEXT("\n");
    }
    return Result;
}
