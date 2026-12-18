#include "PhysiologyLabCases.h"

namespace
{
    constexpr double Gravity = 9.81;

    void ConfigureDrop(FLabCase& Scenario, const FLabSettings& Setup, FLabImpact& Impact, double MassKg)
    {
        using I = EHumanInjury;
        using R = EHumanRegion;
        const double Height = FMath::Clamp(Setup.Height, 0.25, 6.0);
        Impact.Speed = FMath::Sqrt(2.0 * Gravity * Height);
        Impact.FlightSeconds = Impact.Speed / Gravity;
        Impact.Energy = MassKg * Gravity * Height;

        // Effective stopping travel combines body flexion and a tunable surface allowance.
        // The resulting whole-body average is distinct from a local peak or a tissue tolerance.
        const double Flexion = Setup.Landing == ELabLanding::Feet ? 0.21 : 0.10;
        const double Compression[] = { 0.005, 0.055, 0.30 };
        Impact.StoppingDistance = Flexion + Compression[static_cast<int32>(Setup.Surface)];
        Impact.AverageG = Height / Impact.StoppingDistance;
        const double Load = FMath::Clamp(Impact.AverageG / 19.0, 0.0, 1.0);
        Scenario.Injuries.Reset();
        Scenario.Brief = TEXT("Drop test");
        if (Load < 0.085)
        {
            return;
        }
        // Authored response curves for comparison across runs, pending biomechanical calibration.
        if (Setup.Landing == ELabLanding::Feet)
        {
            if (Load >= 0.46)
            {
                Scenario.Injuries.Add({R::RightLeg, I::Fracture, TEXT("Right lower leg"), Load, 0.0});
            }
            else
            {
                Scenario.Injuries.Add({R::RightFoot, I::Sprain, TEXT("Right ankle"), Load, 0.0});
            }
            if (Load >= 0.55)
            {
                Scenario.Injuries.Add({R::LeftFoot, I::Sprain, TEXT("Left ankle"), Load * 0.55, 0.0});
            }
        }
        else if (Setup.Landing == ELabLanding::LeftSide)
        {
            Scenario.Injuries.Add({R::LeftArm, Load >= 0.44 ? I::Fracture : I::Contusion,
                TEXT("Left forearm"), Load, 0.0});
            if (Load > 0.28)
            {
                Scenario.Injuries.Add({R::Chest, I::Contusion, TEXT("Left chest wall"), Load * 0.54, 0.0});
            }
        }
        else
        {
            Scenario.Injuries.Add({R::Chest, I::Contusion, TEXT("Upper back"), Load * 0.72, 0.0});
            if (Load > 0.56)
            {
                Scenario.Injuries.Add({R::Head, I::Contusion, TEXT("Back of head"), Load * 0.47, 0.0});
            }
        }
        if (Impact.AverageG > 22.0)
        {
            Scenario.Injuries.Add({R::Abdomen, I::InternalBleeding, TEXT("Abdomen, internal"),
                0.65, FMath::Min(2.3, (Impact.AverageG - 22.0) * 0.12)});
        }
    }
}

FLabCase ConfigureLabCase(int32 Index, const FLabSettings& Settings, FLabImpact& Impact, double MassKg)
{
    FLabCase Result = GetLabCases()[Index];
    Impact = {};
    if (Index == 0)
    {
        ConfigureDrop(Result, Settings, Impact, MassKg);
    }
    else if (Index == 1)
    {
        Result.InitialSeconds = Settings.ExposureMinutes * 60.0;
    }
    else
    {
        const bool bRoad = Index >= 2 && Index <= 8;
        double Scale = Settings.Intensity;
        if (bRoad)
        {
            Impact.Speed = Settings.RoadSpeedKmh / 3.6;
            Impact.Energy = 0.5 * MassKg * FMath::Square(Impact.Speed);
            Scale = FMath::Square(Settings.RoadSpeedKmh / 40.0);
        }
        for (FLabInjury& Injury : Result.Injuries)
        {
            Injury.Severity = FMath::Clamp(Injury.Severity * Scale, 0.02, 1.0);
            Injury.Bleeding *= Scale;
            if (bRoad && Injury.Kind == EHumanInjury::Fracture && Injury.Severity < 0.25)
            {
                Injury.Kind = EHumanInjury::Contusion;
            }
        }
        if (bRoad && Scale < 0.35)
        {
            Result.Injuries.RemoveAll([](const FLabInjury& Injury) { return Injury.Kind == EHumanInjury::InternalBleeding; });
        }
    }
    return Result;
}

FName LabSiteBone(const FLabInjury& Injury)
{
    const FString Site(Injury.Site);
    switch (Injury.Region)
    {
    case EHumanRegion::Head: return TEXT("head");
    case EHumanRegion::Chest: return TEXT("spine_04");
    case EHumanRegion::Abdomen: return TEXT("spine_02");
    case EHumanRegion::LeftArm: return Site.Contains(TEXT("upper")) ? TEXT("upperarm_l") : TEXT("lowerarm_l");
    case EHumanRegion::RightArm: return Site.Contains(TEXT("wrist")) ? TEXT("hand_r") : TEXT("lowerarm_r");
    case EHumanRegion::LeftLeg: return Site.Contains(TEXT("thigh")) ? TEXT("thigh_l") : TEXT("calf_l");
    case EHumanRegion::RightLeg: return Site.Contains(TEXT("thigh")) ? TEXT("thigh_r") : TEXT("calf_r");
    case EHumanRegion::LeftFoot: return TEXT("foot_l");
    case EHumanRegion::RightFoot: return TEXT("foot_r");
    }
    return TEXT("pelvis");
}

FString LabCarePlan(const FHumanBodyState& Body)
{
    if (Body.bDead)
    {
        return TEXT("No further intervention available. Replay to change the timing of care.");
    }
    TArray<FString> Actions;
    if (Body.ColdExposureCPerHour > 0.0 || Body.CoreTemperatureC < 36.5)
    {
        Actions.Add(Body.bRewarming ? TEXT("Rewarming in progress. Monitor core temperature.")
            : TEXT("First aid  /  Shelter and insulate. The core temperature responds gradually."));
    }
    for (const auto& Injury : Body.Injuries)
    {
        if (Injury.HealingFraction >= 1.0) { continue; }
        if (Injury.Kind == EHumanInjury::InternalBleeding)
        {
            if (Injury.Region == EHumanRegion::Chest && Injury.PleuralBloodLitres > 0.0)
            {
                Actions.AddUnique(Injury.bDrainage ? TEXT("Chest drainage active. Monitor ventilation and ongoing loss.")
                    : TEXT("ER  /  Blood is collecting around the lung. Modeled drainage can improve ventilation. It leaves the bleeding source active."));
            }
            if (Injury.BleedingLitresPerHour > 0.0)
            {
                Actions.Insert(TEXT("Urgent transfer  /  Internal bleeding continues through field care. Surgery provides source control in this case."), 0);
            }
            else { Actions.AddUnique(TEXT("Internal source controlled. Recheck blood volume and perfusion.")); }
        }
        else if (Injury.bRetainedObject)
        {
            Actions.AddUnique(Injury.bObjectSupported ? TEXT("Object stabilized. Surgery for controlled removal.")
                : TEXT("First aid  /  Stabilize the retained object. Definitive care requires surgery."));
        }
        else if (Injury.bTourniquet)
        {
            Actions.AddUnique(TEXT("Temporary bleeding control. Urgent surgical reassessment required."));
        }
        else if (Injury.BleedingLitresPerHour > 0.0 && Injury.Kind != EHumanInjury::Burn)
        {
            if (!Injury.bDressed) { Actions.AddUnique(TEXT("First aid  /  Control external bleeding and cover the wound.")); }
            else if (Injury.BleedingLitresPerHour > 0.4) { Actions.AddUnique(TEXT("Persistent limb bleed. Escalate to paramedic control and urgent transfer.")); }
            else { Actions.AddUnique(TEXT("Bleeding reduced. Track residual loss and reassess the wound.")); }
        }
        if (Injury.Kind == EHumanInjury::Fracture || Injury.Kind == EHumanInjury::Sprain)
        {
            Actions.AddUnique(Injury.bSplinted ? TEXT("Limb supported. Pain may improve before healing. Reassess movement limitations.")
                : TEXT("Support the limb. Paramedic splinting limits movement and reduces modeled pain."));
            if (Injury.Kind == EHumanInjury::Fracture && !Injury.bStabilized)
            {
                Actions.AddUnique(Injury.Severity >= 0.70
                    ? TEXT("Surgery  /  This preset models an unstable fracture requiring definitive fixation.")
                    : TEXT("ER  /  Assess circulation and alignment. Stabilization is available for this fracture."));
            }
            if (Injury.bStabilized) { Actions.AddUnique(TEXT("Fracture stabilized. Bone healing still takes time.")); }
        }
        if (Injury.Kind == EHumanInjury::Burn && !Injury.bCooled)
        {
            Actions.AddUnique(TEXT("First aid  /  Cool and cover the local burn. Check the wound over time."));
        }
        if (Injury.Kind == EHumanInjury::Contusion)
        {
            Actions.AddUnique(TEXT("Monitor pain and function. A bruise alone has no corrective procedure here."));
        }
        if (Injury.InfectionBurden >= 0.2)
        {
            Actions.AddUnique(Injury.bInfectionTreated ? TEXT("Infection care underway. Follow the burden over hours.")
                : TEXT("ER  /  Wound assessment and treatment for modeled infection."));
        }
        else if (Injury.Contamination >= 0.3 && !Injury.bRetainedObject)
        {
            Actions.AddUnique(TEXT("ER  /  Clean the wound once bleeding is controlled. Check infection burden over days."));
        }
    }
    if (Body.BloodLitres <= 0.80 * Body.NormalBloodLitres)
    {
        Actions.AddUnique(TEXT("ER  /  Volume support is available. Ongoing blood loss can reverse the improvement."));
    }
    return Actions.IsEmpty() ? TEXT("Monitor for change. No active treatment indicated by the model.") : FString::Join(Actions, TEXT("\n\n"));
}
