#include "HumanPhysiologyHost.h"
#include "HumanPhysiologyComponent.h"

namespace
{
    bool Within(double V, double Min=0., double Max=1.)
    {
        return FMath::IsFinite(V) && V>=Min && V<=Max;
    }

    bool ValidPatient(const FHumanSnapshot& S)
    {
        const auto& B=S.State;
        const double N=B.NormalBloodLitres;
        if (S.Version!=1 || S.LastSequence<0 || B.Detail>EHumanDetail::Detailed ||
            !Within(S.Rate,0,3600) || !Within(S.Exertion,1,11.3) || !Within(S.Stress) ||
            !Within(S.Profile.MassKg,30,250) || !Within(S.Profile.BloodMlPerKg,45,100) ||
            !FMath::IsNearlyEqual(HumanPhysiology::CreateBody(S.Profile).NormalBloodLitres,N,1.e-8) ||
            !Within(B.BloodLitres,0,N+1.e-8) || !Within(B.RedCellFraction) ||
            !Within(B.CoreTemperatureC,29,37) || !Within(B.ColdExposureCPerHour,0,5) ||
            !Within(B.SimulatedSeconds,0,1.e12) || !Within(B.Compensation) ||
            !Within(B.LowPerfusionSeconds,0,B.SimulatedSeconds) || B.NextInjuryId!=B.Injuries.Num()+1 ||
            (!B.bDead && (B.BloodLitres<=.01 || B.LowPerfusionSeconds>=1800)) ||
            B.bDead==B.CauseOfDeath.IsNone()) { return false; }

        double Internal=0, External=0, Initial=0;
        int32 ExpectedId=1;
        for (const auto& I : B.Injuries)
        {
            const bool Surface=I.Kind==EHumanInjury::Burn || I.Kind==EHumanInjury::Laceration ||
                I.Kind==EHumanInjury::PenetratingWound || I.Kind==EHumanInjury::Abrasion;
            if (I.Id!=ExpectedId++ || I.Kind>EHumanInjury::PenetratingWound || I.Region>EHumanRegion::RightFoot ||
                I.bExternalLoss!=Surface || !Within(I.Severity) || !Within(I.HealingFraction) ||
                !Within(I.Contamination) || !Within(I.InfectionBurden) || !Within(I.BleedingLitresPerHour,0,20) ||
                !Within(I.OnsetSeconds,0,B.SimulatedSeconds) || !Within(I.BloodLostLitres,0,1.e12) ||
                !Within(I.InitialLossLitres,0,I.BloodLostLitres) || !Within(I.PleuralBloodLitres,0,I.BloodLostLitres) ||
                I.bInitialApplied!=(I.InitialLossLitres>0) ||
                (B.Detail==EHumanDetail::Simple && (I.BleedingLitresPerHour>0 || I.BloodLostLitres>0)) ||
                (B.Detail!=EHumanDetail::Detailed && (I.PleuralBloodLitres>0 || I.InfectionBurden>0 || I.Contamination>0)))
            { return false; }
            (I.bExternalLoss ? External : Internal)+=I.BloodLostLitres;
            Initial+=I.InitialLossLitres;
        }
        for (double V : {B.TotalBloodLostLitres,B.InitialLossLitres,B.InternalLossLitres,B.ExternalLossLitres,
            B.BloodReplacedLitres,B.RegeneratedLitres,B.PlasmaReplenishedLitres})
        {
            if (!Within(V,0,1.e12)) {return false;}
        }
        const double Remaining=N+B.BloodReplacedLitres+B.RegeneratedLitres+B.PlasmaReplenishedLitres-B.TotalBloodLostLitres;
        if (!FMath::IsNearlyEqual(Remaining,B.BloodLitres,1.e-6) ||
            !FMath::IsNearlyEqual(Initial,B.InitialLossLitres,1.e-6) ||
            !FMath::IsNearlyEqual(External,B.ExternalLossLitres,1.e-6) ||
            !FMath::IsNearlyEqual(Internal,B.InternalLossLitres,1.e-6) ||
            !FMath::IsNearlyEqual(External+Internal,B.TotalBloodLostLitres,1.e-6)) {return false;}
        double Previous=0;
        for (const auto& E:S.Timeline)
        {
            if (E.Event.IsNone() || E.InjuryId<0 || E.InjuryId>=B.NextInjuryId ||
                !Within(E.SimulatedSeconds,Previous,B.SimulatedSeconds)) {return false;}
            Previous=E.SimulatedSeconds;
        }
        return true;
    }
}

FHumanSnapshot UHumanPhysiologyComponent::CaptureSnapshot() const
{
    FHumanSnapshot S;
    S.Profile=Profile;
    S.State=Body;
    S.Timeline=Timeline;
    S.LastSequence=LastSequence;
    S.bAutomatic=bAdvanceAutomatically;
    S.Rate=SimulationRate;
    S.Exertion=ExertionMet;
    S.Stress=AcuteStress;
    return S;
}

bool UHumanPhysiologyComponent::RestoreSnapshot(const FHumanSnapshot& S)
{
    if (bPublishing || !ValidPatient(S)) {return false;}
    const auto Before=GetVitals().Consciousness;
    Body=S.State;
    StartingDetail=Body.Detail;
    Profile=S.Profile;
    Timeline=S.Timeline;
    LastSequence=S.LastSequence;
    bAdvanceAutomatically=S.bAutomatic;
    SimulationRate=S.Rate;
    ExertionMet=S.Exertion;
    AcuteStress=S.Stress;
    bRestoredBeforePlay=!HasBegunPlay();
    Publish(TEXT("Restored"));
    NotifyConsciousnessChange(Before);
    return true;
}

bool UHumanPhysiologyComponent::ConfigureClock(bool bAutomatic,double Rate)
{
    if (bPublishing || !Within(Rate,0,3600)) {return false;}
    bAdvanceAutomatically=bAutomatic;
    SimulationRate=Rate;
    Publish(TEXT("Clock"));
    return true;
}

FHumanEffects UHumanPhysiologyComponent::GetEffects() const
{
    const auto V=GetVitals();
    FHumanEffects E;
    E.Detail=Body.Detail;
    E.bHasCirculation=Body.Detail!=EHumanDetail::Simple;
    E.bHasWoundProgression=Body.Detail==EHumanDetail::Detailed;
    E.Mobility=V.WalkingCapacity;
    E.StaminaCapacity=V.WorkCapacity;
    E.Pain=V.Pain;
    E.bDead=Body.bDead;
    E.bIncapacitated=E.bDead || V.Consciousness==EHumanConsciousness::Unresponsive;
    return E;
}

void UHumanPhysiologyComponent::Publish(FName Event,int32 InjuryId)
{
    if (!ChangedNative.IsBound() && !OnPhysiologyChanged.IsBound()) {return;}
    TGuardValue<bool> Lock(bPublishing,true);
    FHumanChange Change;
    Change.Event=Event;
    Change.LastSequence=LastSequence;
    Change.SimulatedSeconds=Body.SimulatedSeconds;
    Change.InjuryId=InjuryId;
    Change.Effects=GetEffects();
    ChangedNative.Broadcast(Change);
    OnPhysiologyChanged.Broadcast(Change);
}

EHumanResult UHumanPhysiologyComponent::SubmitGameInput(const FHumanGameInput& In,int32& InjuryId)
{
    using R=EHumanResult;
    InjuryId=0;
    if (bPublishing || In.Version!=1 || In.Sequence<=0) {return R::Rejected;}
    if (In.Sequence<=LastSequence) {return R::DuplicateOrOld;}
    if (Body.bDead || !Within(In.Points,0.,100.) || In.Points<=0. ||
        !Within(In.ArmourFraction) || In.Action>EHumanAction::Heal) {return R::Rejected;}
    const auto Previous=GetVitals().Consciousness;
    if (In.Action==EHumanAction::Heal)
    {
        auto* Site=Body.Injuries.FindByPredicate([&](const FHumanInjuryRecord& I){return I.Id==In.TargetInjuryId;});
        if (!Site || Site->bRetainedObject || Site->bTourniquet || Site->HealingFraction>=1.) {return R::Rejected;}
        const double Fraction=FMath::Min(1.,In.Points/100./(1.-Site->HealingFraction));
        Site->HealingFraction=FMath::Min(1.,Site->HealingFraction+In.Points/100.);
        Site->BleedingLitresPerHour*=1.-Fraction;
        if (Site->HealingFraction>=1.) {Site->BleedingLitresPerHour=0.;}
        InjuryId=Site->Id;
        LastSequence=In.Sequence;
        Record(TEXT("GameHeal"),InjuryId);
    }
    else
    {
        if (In.Region>EHumanRegion::RightFoot || In.Injury>EHumanInjury::PenetratingWound ||
            !Within(In.InitialLitres,0.,25.) || (In.LitresPerHour!=-1. && !Within(In.LitresPerHour,0.,20.)))
        {return R::Rejected;}
        const double Pass=1.-In.ArmourFraction;
        if (Pass<=0.)
        {
            LastSequence=In.Sequence;
            Record(TEXT("ArmourBlocked"));
            return R::Blocked;
        }
        const double Rate=In.LitresPerHour<0.?-1.:In.LitresPerHour*Pass;
        InjuryId=HumanPhysiology::Injure(Body,In.Region,In.Injury,In.Points*.01*Pass,Rate);
        if (!InjuryId) {return R::Rejected;}
        LastSequence=In.Sequence;
        const bool Lost=In.InitialLitres>0. && HumanPhysiology::InitialLoss(Body,InjuryId,In.InitialLitres*Pass);
        Record(TEXT("GameDamage"),InjuryId);
        if (Lost) { Record(TEXT("InitialLoss"),InjuryId); }
        if (Body.bDead) { Record(Body.CauseOfDeath); }
    }
    NotifyConsciousnessChange(Previous);
    return R::Applied;
}

int64 UHumanPhysiologyComponent::GetPatientBytes() const
{
    return sizeof(FHumanSnapshot)+Body.Injuries.Num()*sizeof(FHumanInjuryRecord)+Timeline.Num()*sizeof(FHumanClinicalEvent);
}
