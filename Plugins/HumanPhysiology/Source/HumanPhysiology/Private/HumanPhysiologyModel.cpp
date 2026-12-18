#include "HumanPhysiologyModel.h"
#include <cmath>

namespace
{
    constexpr double SecondsPerHour = 3600.0;
    constexpr double SecondsPerDay = 24.0 * SecondsPerHour;

    double Unit(double Value)
    {
        return FMath::Clamp(Value, 0.0, 1.0);
    }

    double SafeClamp(double Value, double Minimum, double Maximum, double Default)
    {
        return FMath::IsFinite(Value) ? FMath::Clamp(Value, Minimum, Maximum) : Default;
    }

    struct FInjuryParameters
    {
        double Bleed;
        double Pain;
        double DaysToHeal;
    };

    FInjuryParameters Parameters(EHumanInjury Kind)
    {
        switch (Kind)
        {
        case EHumanInjury::Contusion:        return {0.0, 0.30, 5.0};
        case EHumanInjury::Sprain:           return {0.0, 0.45, 10.0};
        case EHumanInjury::Fracture:         return {0.05, 0.80, 42.0};
        case EHumanInjury::Laceration:       return {0.25, 0.45, 4.0};
        case EHumanInjury::Burn:             return {0.0, 0.60, 12.0};
        case EHumanInjury::InternalBleeding: return {1.5, 0.55, 21.0};
        case EHumanInjury::Abrasion:         return {0.02, 0.28, 7.0};
        case EHumanInjury::PenetratingWound: return {0.30, 0.52, 16.0};
        }
        return {0.0, 0.0, 1.0};
    }

    bool CanSplint(EHumanInjury Kind, EHumanRegion Region)
    {
        const bool bLimb = Region != EHumanRegion::Head && Region != EHumanRegion::Chest
            && Region != EHumanRegion::Abdomen;
        return bLimb && (Kind == EHumanInjury::Fracture || Kind == EHumanInjury::Sprain);
    }

    double BloodFraction(const FHumanBodyState& Body)
    {
        return FMath::Clamp(Body.BloodLitres / Body.NormalBloodLitres, 0.0, 1.0);
    }

    bool IsSurfaceWound(EHumanInjury Kind)
    {
        return Kind == EHumanInjury::Laceration || Kind == EHumanInjury::Abrasion
            || Kind == EHumanInjury::PenetratingWound || Kind == EHumanInjury::Burn;
    }

    bool IsLimb(EHumanRegion Region)
    {
        return Region != EHumanRegion::Head && Region != EHumanRegion::Chest && Region != EHumanRegion::Abdomen;
    }
}

FHumanBodyState HumanPhysiology::CreateBody(const FHumanProfile& Profile)
{
    FHumanBodyState Body;
    const double Mass = SafeClamp(Profile.MassKg, 30.0, 250.0, 70.0);
    const double BloodMl = SafeClamp(Profile.BloodMlPerKg, 45.0, 100.0, 70.0);
    Body.NormalBloodLitres = Mass * BloodMl / 1000.0;
    Body.BloodLitres = Body.NormalBloodLitres;
    return Body;
}

int32 HumanPhysiology::Injure(FHumanBodyState& Body, EHumanRegion Region, EHumanInjury Kind,
    double Severity, double BleedingOverride)
{
    if (Region>EHumanRegion::RightFoot || Kind>EHumanInjury::PenetratingWound || Body.bDead || !FMath::IsFinite(Severity) || Severity <= 0.0 || !FMath::IsFinite(BleedingOverride))
    {
        return 0;
    }
    FHumanInjuryRecord& Injury = Body.Injuries.AddDefaulted_GetRef();
    Injury.Id = Body.NextInjuryId++;
    Injury.Kind = Kind;
    Injury.Region = Region;
    Injury.bExternalLoss = IsSurfaceWound(Kind);
    Injury.OnsetSeconds = Body.SimulatedSeconds;
    Injury.Severity = Unit(Severity);
    const bool bSevereCut = Kind == EHumanInjury::Laceration && Injury.Severity > 0.85;
    Injury.BleedingLitresPerHour = BleedingOverride >= 0.0 ? FMath::Min(BleedingOverride, 20.0)
        : bSevereCut ? 4.0 : Parameters(Kind).Bleed * FMath::Pow(Injury.Severity, 1.5);
    if (Body.Detail==EHumanDetail::Simple) { Injury.BleedingLitresPerHour=0.; }
    return Injury.Id;
}

namespace
{
    void DebitSite(FHumanBodyState& Body,FHumanInjuryRecord& Injury,double Litres)
    {
        Injury.BloodLostLitres+=Litres;
        if (Injury.bExternalLoss) { Body.ExternalLossLitres+=Litres; }
        else { Body.InternalLossLitres+=Litres; }
        if (Body.Detail==EHumanDetail::Detailed && Injury.Kind==EHumanInjury::InternalBleeding && Injury.Region==EHumanRegion::Chest)
        {
            Injury.PleuralBloodLitres+=Litres;
        }
    }

    void DebitBody(FHumanBodyState& Body,double Litres)
    {
        const double Before=Body.BloodLitres;
        Body.BloodLitres=FMath::Max(0.,Before-Litres);
        Body.TotalBloodLostLitres+=FMath::Min(Before,Litres);
        if (Before>0.) {Body.RedCellFraction*=Body.BloodLitres/Before;}
    }
}

bool HumanPhysiology::InitialLoss(FHumanBodyState& Body, int32 InjuryId, double Litres)
{
    if (Body.Detail==EHumanDetail::Simple || Body.bDead || !FMath::IsFinite(Litres) || Litres<=0) { return false; }
    for (auto& Injury : Body.Injuries)
    {
        if (Injury.Id!=InjuryId) { continue; }
        if (Injury.bInitialApplied || Body.SimulatedSeconds!=Injury.OnsetSeconds) { return false; }
        const double Accepted=FMath::Min(Litres,Body.BloodLitres);
        Injury.bInitialApplied=true;
        Injury.InitialLossLitres=Accepted;
        Body.InitialLossLitres+=Accepted;
        DebitSite(Body,Injury,Accepted);
        DebitBody(Body,Accepted);
        if (Body.BloodLitres<=0.01) {Body.bDead=true; Body.CauseOfDeath=TEXT("BloodLoss");}
        return true;
    }
    return false;
}

bool HumanPhysiology::Treat(FHumanBodyState& Body, int32 InjuryId, EHumanCare Care)
{
    if (Body.bDead || InjuryId <= 0)
    {
        return false;
    }
    FHumanInjuryRecord* Injury = Body.Injuries.FindByPredicate(
        [InjuryId](const FHumanInjuryRecord& Item) { return Item.Id == InjuryId; });
    if (!Injury || Injury->HealingFraction >= 1.0)
    {
        return false;
    }
    if (Body.Detail!=EHumanDetail::Detailed && (Care==EHumanCare::TreatInfection ||
        Care==EHumanCare::WoundCare || Care==EHumanCare::ChestDrainage)) { return false; }
    if (Body.Detail==EHumanDetail::Simple && Care!=EHumanCare::Splint &&
        Care!=EHumanCare::FractureStabilization && Care!=EHumanCare::CoolBurn) { return false; }
    const bool bSurfaceWound = IsSurfaceWound(Injury->Kind);
    switch (Care)
    {
    case EHumanCare::Pressure:
        if (!bSurfaceWound || Injury->Kind == EHumanInjury::Burn || Injury->bRetainedObject
            || Injury->bPressure || Injury->BleedingLitresPerHour <= 0.0)
        {
            return false;
        }
        Injury->bPressure = true;
        Injury->BleedingLitresPerHour *= 0.30;
        return true;
    case EHumanCare::Dressing:
        if (!bSurfaceWound || Injury->bRetainedObject || Injury->bDressed)
        {
            return false;
        }
        Injury->bDressed = true;
        Injury->BleedingLitresPerHour *= 0.40;
        return true;
    case EHumanCare::Splint:
        if (Injury->bSplinted || !CanSplint(Injury->Kind, Injury->Region))
        {
            return false;
        }
        Injury->bSplinted = true;
        return true;
    case EHumanCare::DefinitiveBleedControl:
        if (Injury->bDefinitiveControl || Injury->bRetainedObject
            || (Injury->BleedingLitresPerHour <= 0.0 && !Injury->bTourniquet))
        {
            return false;
        }
        Injury->bDefinitiveControl = true;
        Injury->bTourniquet = false;
        Injury->BleedingLitresPerHour = 0.0;
        return true;
    case EHumanCare::CoolBurn:
        if (Injury->Kind != EHumanInjury::Burn || Injury->bCooled)
        {
            return false;
        }
        Injury->bCooled = true;
        return true;
    case EHumanCare::SupportObject:
        if (!Injury->bRetainedObject || Injury->bObjectSupported)
        {
            return false;
        }
        Injury->bObjectSupported = true;
        return true;
    case EHumanCare::Tourniquet:
        if (!bSurfaceWound || Injury->Kind == EHumanInjury::Burn || !IsLimb(Injury->Region)
            || Injury->bTourniquet || Injury->BleedingLitresPerHour < 0.45)
        {
            return false;
        }
        Injury->bTourniquet = true;
        Injury->BleedingLitresPerHour = 0.0;
        return true;
    case EHumanCare::WoundCare:
        if (!bSurfaceWound || Injury->bCleaned || Injury->bRetainedObject || Injury->BleedingLitresPerHour > 0.15)
        {
            return false;
        }
        Injury->bCleaned = true;
        Injury->Contamination *= 0.25;
        return true;
    case EHumanCare::TreatInfection:
        if (!bSurfaceWound || !Injury->bCleaned || Injury->bInfectionTreated || Injury->InfectionBurden < 0.2)
        {
            return false;
        }
        Injury->bInfectionTreated = true;
        return true;
    case EHumanCare::SurgicalWoundCare:
        if (!Injury->bRetainedObject)
        {
            return false;
        }
        Injury->bRetainedObject = false;
        Injury->bObjectSupported = false;
        Injury->bTourniquet = false;
        Injury->bDefinitiveControl = true;
        Injury->BleedingLitresPerHour = 0.0;
        Injury->bCleaned = true;
        Injury->Contamination *= 0.25;
        return true;
    case EHumanCare::ChestDrainage:
        if (Injury->Kind != EHumanInjury::InternalBleeding || Injury->Region != EHumanRegion::Chest
            || Injury->bDrainage || Injury->PleuralBloodLitres <= 0.0)
        {
            return false;
        }
        Injury->bDrainage = true;
        return true;
    case EHumanCare::FractureStabilization:
        if (Injury->Kind != EHumanInjury::Fracture || !IsLimb(Injury->Region) || Injury->bStabilized)
        {
            return false;
        }
        Injury->bStabilized = true;
        Injury->bSplinted = true;
        return true;
    }
    return false;
}

bool HumanPhysiology::ReplaceBlood(FHumanBodyState& Body, double Litres)
{
    if (Body.Detail==EHumanDetail::Simple || Body.bDead || !FMath::IsFinite(Litres) || Litres <= 0.0)
    {
        return false;
    }
    const double Replaced = FMath::Min(Body.NormalBloodLitres - Body.BloodLitres, Litres);
    if (Replaced <= 0.0001)
    {
        return false;
    }
    Body.BloodLitres += Replaced;
    Body.BloodReplacedLitres += Replaced;
    Body.RedCellFraction = Unit(Body.RedCellFraction + Replaced / Body.NormalBloodLitres);
    return true;
}

FHumanVitals HumanPhysiology::EstimateVitals(const FHumanBodyState& Body, double ExertionMet, double AcuteStress)
{
    FHumanVitals Vitals;
    if (Body.bDead)
    {
        Vitals.Consciousness = EHumanConsciousness::Dead;
        Vitals.PulseBpm = Vitals.BreathsPerMinute = Vitals.SystolicMmHg = Vitals.DiastolicMmHg = 0;
        Vitals.Perfusion = Vitals.WalkingCapacity = Vitals.WorkCapacity = 0.0;
        Vitals.VentilationReserve = Vitals.OxygenDeliveryIndex = 0.0;
        return Vitals;
    }

    if (Body.Detail==EHumanDetail::Simple)
    {
        // Only functional effects are exposed. Instrument fields have no reading in this mode.
        Vitals.PulseBpm=Vitals.BreathsPerMinute=Vitals.SystolicMmHg=Vitals.DiastolicMmHg=0;
        Vitals.Perfusion=Vitals.VentilationReserve=Vitals.OxygenDeliveryIndex=0.;
        for (const auto& I : Body.Injuries)
        {
            const double Load=I.Severity*(1.-I.HealingFraction);
            const bool Break=I.Kind==EHumanInjury::Fracture;
            const double PainScale=I.bStabilized?.82:Break&&!I.bSplinted?1.4:I.bCooled?.65:1.;
            Vitals.Pain=Unit(Vitals.Pain+Load*Parameters(I.Kind).Pain*PainScale);
            const double Penalty=Load*(Break?(I.bSplinted?.7:1.):.5);
            if (I.Region>=EHumanRegion::LeftLeg) { Vitals.WalkingCapacity*=1.-Penalty; }
            if (I.Region==EHumanRegion::LeftArm || I.Region==EHumanRegion::RightArm) { Vitals.WorkCapacity*=1.-Penalty; }
            if (I.Region==EHumanRegion::Head && Load>=.9) { Vitals.Consciousness=EHumanConsciousness::Unresponsive; }
        }
        const double Drive=Vitals.Consciousness==EHumanConsciousness::Unresponsive?0.:1.-.5*Vitals.Pain;
        Vitals.WalkingCapacity*=Drive;
        Vitals.WorkCapacity*=Drive;
        return Vitals;
    }

    const double Volume = BloodFraction(Body);
    const double Reserve = Unit((Volume - 0.60) / 0.18);
    const double Drive = Body.Compensation;
    const double Stress = SafeClamp(AcuteStress, 0.0, 1.0, 0.0);
    const double Workload = SafeClamp(ExertionMet - 1.3, 0.0, 10.0, 0.0);
    Vitals.Perfusion = Volume * (1.0 + 0.12 * Drive * Reserve);
    const double Resistance = 1.0 + 0.24 * Drive * Reserve + 0.16 * Stress;
    const double Diastolic = 78.0 * Vitals.Perfusion * Resistance;
    const double PulsePressure = 42.0 * FMath::Clamp(Volume - 0.12 * Drive * Reserve + 0.08 * Stress, 0.05, 1.3);
    Vitals.DiastolicMmHg = FMath::RoundToInt(Diastolic);
    Vitals.SystolicMmHg = FMath::RoundToInt(Diastolic + PulsePressure);
    const double Cold = FMath::Max(0.0, 35.0 - Body.CoreTemperatureC);
    Vitals.PulseBpm = FMath::RoundToInt(72.0 + 9.0 * Workload + 24.0 * Stress + 40.0 * Drive - 4.0 * Cold);
    Vitals.BreathsPerMinute = FMath::RoundToInt(14.0 + 2.5 * Workload + 9.0 * Stress + 12.0 * Drive - Cold);

    double LegCapacity = 1.0;
    double ArmCapacity = 1.0;
    double ChestCollection = 0.0;
    for (const FHumanInjuryRecord& Injury : Body.Injuries)
    {
        const double Active = Injury.Severity * (1.0 - Injury.HealingFraction);
        ChestCollection += Injury.PleuralBloodLitres;
        double Impact = Active * 0.5;
        if (Injury.Kind == EHumanInjury::Fracture)
        {
            Impact = Active * (Injury.bSplinted ? 0.7 : 1.0);
        }
        const bool bLeg = Injury.Region == EHumanRegion::LeftLeg || Injury.Region == EHumanRegion::RightLeg
            || Injury.Region == EHumanRegion::LeftFoot || Injury.Region == EHumanRegion::RightFoot;
        if (bLeg)
        {
            LegCapacity *= 1.0 - Impact;
        }
        else if (Injury.Region == EHumanRegion::LeftArm || Injury.Region == EHumanRegion::RightArm)
        {
            ArmCapacity *= 1.0 - Impact;
        }

        double Support = Injury.Kind == EHumanInjury::Fracture && !Injury.bSplinted ? 1.4 : 1.0;
        if (Injury.bStabilized) { Support = 0.82; }
        const double BurnRelief = Injury.bCooled ? 0.65 : 1.0;
        Vitals.Pain += Active * Parameters(Injury.Kind).Pain * Support * BurnRelief + 0.15 * Injury.InfectionBurden;
    }

    // Dimensionless game indices. Pleural collection limits expansion even after bleeding stops.
    Vitals.VentilationReserve = FMath::Clamp(1.0 - ChestCollection / 3.0, 0.25, 1.0);
    Vitals.OxygenDeliveryIndex = Unit(Vitals.Perfusion * Vitals.VentilationReserve
        * Unit(Body.RedCellFraction / FMath::Max(Volume, 0.01)));
    Vitals.BreathsPerMinute += FMath::RoundToInt(18.0 * (1.0 - Vitals.VentilationReserve));
    Vitals.Pain = Unit(Vitals.Pain);
    const double Base = Unit((Vitals.Perfusion - 0.60) / 0.35) * (0.5 + 0.5 * Body.RedCellFraction)
        * (1.0 - 0.5 * Vitals.Pain) * Unit(1.0 - 0.15 * Cold) * Vitals.VentilationReserve;
    if (Vitals.Perfusion < 0.60 || Cold >= 4.0 || Vitals.OxygenDeliveryIndex < 0.38)
    {
        Vitals.Consciousness = EHumanConsciousness::Unresponsive;
    }
    else if (Vitals.Perfusion < 0.70 || Cold >= 2.0 || Vitals.OxygenDeliveryIndex < 0.52)
    {
        Vitals.Consciousness = EHumanConsciousness::Confused;
    }
    else if (Vitals.Perfusion < 0.85 || Vitals.Pain >= 0.60 || Cold > 0.0)
    {
        Vitals.Consciousness = EHumanConsciousness::Impaired;
    }
    if (Vitals.Consciousness == EHumanConsciousness::Unresponsive)
    {
        Vitals.WalkingCapacity = Vitals.WorkCapacity = 0.0;
        return Vitals;
    }
    Vitals.WalkingCapacity = Unit(Base * LegCapacity);
    Vitals.WorkCapacity = Unit(Base * ArmCapacity);
    return Vitals;
}

void HumanPhysiology::Advance(FHumanBodyState& Body, double Seconds)
{
    if (Body.bDead || !FMath::IsFinite(Seconds) || Seconds <= 0.0)
    {
        return;
    }

    const double Duration = FMath::Min(Seconds, SecondsPerHour);
    if (Body.Detail==EHumanDetail::Simple)
    {
        for (auto& I : Body.Injuries)
        {
            I.HealingFraction=Unit(I.HealingFraction + Duration / (SecondsPerDay*Parameters(I.Kind).DaysToHeal));
        }
        Body.SimulatedSeconds+=Duration;
        return;
    }
    const int32 Steps = FMath::CeilToInt(Duration / (Body.Detail==EHumanDetail::Standard ? 30.0 : 5.0));
    const double Dt = Duration / Steps;
    const double DtHours = Dt / SecondsPerHour;
    for (int32 Step = 0; Step < Steps; ++Step)
    {
        if (Body.ColdExposureCPerHour > 0.0)
        {
            Body.CoreTemperatureC = FMath::Max(29.0, Body.CoreTemperatureC - Body.ColdExposureCPerHour * DtHours);
        }
        else if (Body.bRewarming)
        {
            Body.CoreTemperatureC = FMath::Min(37.0, Body.CoreTemperatureC + 1.0 * DtHours);
            Body.bRewarming = Body.CoreTemperatureC < 37.0;
        }
        double LostLitres = 0.0;
        for (FHumanInjuryRecord& Injury : Body.Injuries)
        {
            if (Body.Detail==EHumanDetail::Detailed && (Injury.Contamination > 0.0 || Injury.InfectionBurden > 0.0))
            {
                // Deterministic scenario proxy. Local wound burden is not a diagnosis or sepsis model.
                if (Injury.bInfectionTreated || Injury.HealingFraction >= 1.0)
                {
                    Injury.InfectionBurden = FMath::Max(0.0, Injury.InfectionBurden - DtHours / 40.0);
                }
                else if (Injury.Contamination >= 0.3)
                {
                    Injury.InfectionBurden = Unit(Injury.InfectionBurden
                        + (Injury.Contamination - 0.25) * DtHours / 48.0);
                }
                else if (Injury.InfectionBurden < 0.2)
                {
                    Injury.InfectionBurden = FMath::Max(0.0, Injury.InfectionBurden - DtHours / 120.0);
                }
            }
            if (Injury.HealingFraction >= 1.0)
            {
                continue;
            }
            double VolumeDue=Injury.BleedingLitresPerHour*DtHours;
            if (Injury.bExternalLoss && Injury.BleedingLitresPerHour>0.)
            {
                // Integrate the same declining rate curve for live frames and five-second skips.
                const double Rate=Injury.BleedingLitresPerHour;
                const double Floor=Injury.Kind==EHumanInjury::Laceration && Injury.Severity>0.85
                    && !Injury.bDressed && !Injury.bDefinitiveControl ? FMath::Min(Rate,0.4) : 0.;
                const double Active=Floor>0 ? DtHours : FMath::Clamp(1.5*std::log(Rate/0.002),0.,DtHours);
                const double Change=(Rate-Floor)*(-std::expm1(-Active/1.5));
                VolumeDue=Floor*Active+1.5*Change;
                Injury.BleedingLitresPerHour=Active<DtHours ? 0. : Rate-Change;
            }
            const double Loss=FMath::Min(FMath::Max(0.,Body.BloodLitres-LostLitres),VolumeDue);
            DebitSite(Body,Injury,Loss);
            LostLitres+=Loss;
            if (Injury.PleuralBloodLitres>0.)
            {
                const double Clearance=Injury.bDrainage ? 6.0*DtHours : 0.005*DtHours;
                Injury.PleuralBloodLitres=FMath::Max(0.,Injury.PleuralBloodLitres-Clearance);
            }
            if (Injury.BleedingLitresPerHour <= 0.0 && !Injury.bRetainedObject && !Injury.bTourniquet)
            {
                const double Support = CanSplint(Injury.Kind, Injury.Region) && !Injury.bSplinted ? 0.4 : 1.0;
                const double Days = Parameters(Injury.Kind).DaysToHeal * (0.5 + Injury.Severity);
                const double Recovery = Support * (1.0 - 0.75 * Injury.InfectionBurden);
                Injury.HealingFraction = Unit(Injury.HealingFraction + Recovery * Dt / (Days * SecondsPerDay));
            }
        }

        DebitBody(Body,LostLitres);

        // Bounded plasma shift. The prototype has no systemic water-balance model.
        const double Missing = Body.NormalBloodLitres - Body.BloodLitres;
        const double PlasmaBudget = FMath::Max(0.0, Body.NormalBloodLitres * 0.12 - Body.PlasmaReplenishedLitres);
        const double Refill = FMath::Min3(Missing, PlasmaBudget, Missing * 0.06 * DtHours);
        Body.PlasmaReplenishedLitres += Refill;
        Body.BloodLitres += Refill;
        if (LostLitres == 0.0)
        {
            Body.RedCellFraction = FMath::Min(1.0, Body.RedCellFraction + 0.01 * Dt / SecondsPerDay);
            const double Recovery=FMath::Min(Body.NormalBloodLitres-Body.BloodLitres,0.01*Body.NormalBloodLitres*Dt/SecondsPerDay);
            Body.RegeneratedLitres+=Recovery;
            Body.BloodLitres+=Recovery;
        }

        const double Target = Unit((0.98 - BloodFraction(Body)) / 0.24);
        const double TauHours = Target > Body.Compensation ? 0.015 : 0.07;
        Body.Compensation += (Target - Body.Compensation) * (1.0 - FMath::Exp(-DtHours / TauHours));
        const double Volume = BloodFraction(Body);
        const double Flow = Volume * (1.0 + 0.12 * Body.Compensation * Unit((Volume - 0.60) / 0.18));
        Body.LowPerfusionSeconds = Flow < 0.55 ? Body.LowPerfusionSeconds + Dt : 0.0;
        Body.SimulatedSeconds += Dt;
        if (Body.LowPerfusionSeconds >= 1800.0 || Body.BloodLitres <= 0.01)
        {
            Body.bDead = true;
            Body.CauseOfDeath = TEXT("BloodLoss");
            break;
        }
    }
}
