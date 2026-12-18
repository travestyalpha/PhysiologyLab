#include "HumanPhysiologyComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/AutomationTest.h"
#include <limits>

#if WITH_DEV_AUTOMATION_TESTS
namespace
{
    FHumanGameInput SampleHit()
    {
        FHumanGameInput In;
        In.Sequence=41;
        In.Points=80;
        In.Region=EHumanRegion::LeftLeg;
        In.Injury=EHumanInjury::Laceration;
        In.ArmourFraction=.25;
        In.InitialLitres=.04;
        In.LitresPerHour=1.2;
        return In;
    }

    UHumanPhysiologyComponent* Resident(EHumanDetail Detail=EHumanDetail::Detailed)
    {
        auto* P=NewObject<UHumanPhysiologyComponent>();
        P->StartingDetail=Detail;
        P->ResetBody();
        P->ConfigureClock(false,1.);
        return P;
    }
}

#define PATIENT_CHECK(Class, Name) IMPLEMENT_SIMPLE_AUTOMATION_TEST(Class, "HumanPhysiology.Portable." Name, EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

PATIENT_CHECK(FPortableOnce,"Sequence")
bool FPortableOnce::RunTest(const FString&)
{
    auto* P=Resident();
    auto In=SampleHit();
    int32 Id;
    TestTrue(TEXT("First hit"),P->SubmitGameInput(In,Id)==EHumanResult::Applied && Id==1);
    TestTrue(TEXT("Duplicate"),P->SubmitGameInput(In,Id)==EHumanResult::DuplicateOrOld && !Id);
    --In.Sequence;
    TestTrue(TEXT("Stale"),P->SubmitGameInput(In,Id)==EHumanResult::DuplicateOrOld);
    In.Sequence=42;
    In.ArmourFraction=1.;
    TestTrue(TEXT("Armour blocks and consumes"),P->SubmitGameInput(In,Id)==EHumanResult::Blocked && P->GetLastSequence()==42);
    In.ArmourFraction=0.;
    TestTrue(TEXT("Blocked stays consumed"),P->SubmitGameInput(In,Id)==EHumanResult::DuplicateOrOld);
    const auto B=P->GetBodyState();
    TestTrue(TEXT("One site with armour applied once"),B.Injuries.Num()==1 && FMath::IsNearlyEqual(B.Injuries[0].Severity,.6)
        && FMath::IsNearlyEqual(B.InitialLossLitres,.03) && FMath::IsNearlyEqual(B.Injuries[0].BleedingLitresPerHour,.9));
    In.Sequence=43;
    In.Version=2;
    TestTrue(TEXT("Unknown version"),P->SubmitGameInput(In,Id)==EHumanResult::Rejected && P->GetLastSequence()==42);
    In.Version=1;
    In.Points=std::numeric_limits<double>::quiet_NaN();
    TestTrue(TEXT("Invalid points"),P->SubmitGameInput(In,Id)==EHumanResult::Rejected && P->GetLastSequence()==42);
    return true;
}

PATIENT_CHECK(FPortableSave,"RoundTrip")
bool FPortableSave::RunTest(const FString&)
{
    auto* A=Resident();
    A->Profile.MassKg=85.;
    A->ResetBody();
    A->ConfigureClock(false,5.);
    A->ExertionMet=4.;
    A->AcuteStress=.35;
    int32 Id;
    auto In=SampleHit();
    A->SubmitGameInput(In,Id);
    A->SetWoundContext(Id,.7,false);
    A->ApplyTreatment(Id,EHumanCare::Dressing);
    A->AdvanceSimulation(615);
    auto* Disk=NewObject<UHumanPatientSave>();
    Disk->Patient=A->CaptureSnapshot();
    TArray<uint8> Bytes;
    TestTrue(TEXT("Native save"),UGameplayStatics::SaveGameToMemory(Disk,Bytes));
    auto* Read=Cast<UHumanPatientSave>(UGameplayStatics::LoadGameFromMemory(Bytes));
    auto* B=Resident(EHumanDetail::Simple);
    if (!TestTrue(TEXT("Restore"),Read && B->RestoreSnapshot(Read->Patient))) {return false;}
    TestTrue(TEXT("Clock and identity"),!B->bAdvanceAutomatically && B->SimulationRate==5. && B->ExertionMet==4. &&
        B->AcuteStress==.35 && B->Profile.MassKg==85. && B->GetEffects().Detail==EHumanDetail::Detailed);
    TestTrue(TEXT("Never reapply after load"),B->SubmitGameInput(In,Id)==EHumanResult::DuplicateOrOld);
    A->AdvanceSimulation(3600);
    B->AdvanceSimulation(3600);
    auto Left=A->CaptureSnapshot(),Right=B->CaptureSnapshot();
    TestTrue(TEXT("Identical continuation and event log"),FHumanSnapshot::StaticStruct()->CompareScriptStruct(&Left,&Right,0));
    return true;
}

PATIENT_CHECK(FPortableRollback,"RejectCorrupt")
bool FPortableRollback::RunTest(const FString&)
{
    auto* P=Resident();
    int32 Id;
    P->SubmitGameInput(SampleHit(),Id);
    auto Good=P->CaptureSnapshot();
    for (int32 I=0;I<7;++I)
    {
        auto Bad=Good;
        switch(I)
        {
            case 0: Bad.Version=9; break;
            case 1: Bad.State.BloodLitres+=.2; break;
            case 2: Bad.State.Compensation=std::numeric_limits<double>::infinity(); break;
            case 3: Bad.State.NextInjuryId=1; break;
            case 4: Bad.Timeline.Last().SimulatedSeconds+=1.; break;
            case 5: Bad.State.Injuries[0].Region=EHumanRegion(254); break;
            default: Bad.LastSequence=-1;
        }
        TestFalse(TEXT("Rejected"),P->RestoreSnapshot(Bad));
        auto After=P->CaptureSnapshot();
        TestTrue(TEXT("Atomic restore"),FHumanSnapshot::StaticStruct()->CompareScriptStruct(&Good,&After,0));
    }
    return true;
}

PATIENT_CHECK(FPortableLevels,"DetailRules")
bool FPortableLevels::RunTest(const FString&)
{
    for (int32 I=0;I<3;++I)
    {
        auto* P=Resident(EHumanDetail(I));
        int32 Id;
        P->SubmitGameInput(SampleHit(),Id);
        TestTrue(TEXT("Wound progression capability"),P->SetWoundContext(Id,.8,false)==(I==2));
        TestTrue(TEXT("Temperature capability"),P->SetColdExposure(.1)==(I!=0));
        P->AdvanceSimulation(600);
        const auto S=P->CaptureSnapshot();
        auto E=P->GetEffects();
        TestTrue(TEXT("Common function"),E.Mobility<1. && E.StaminaCapacity<1. && E.Pain>0.);
        TestTrue(TEXT("Infection rule"),(S.State.Injuries[0].InfectionBurden>0.)==(I==2) && E.bHasWoundProgression==(I==2));
        TestTrue(TEXT("Simple has no circulation"),E.bHasCirculation==(I!=0) && (S.State.TotalBloodLostLitres>0.)==(I!=0));
        TestTrue(TEXT("All modes persist"),P->RestoreSnapshot(S));
        auto Chest=SampleHit();
        Chest.Sequence++;
        Chest.Region=EHumanRegion::Chest;
        Chest.Injury=EHumanInjury::InternalBleeding;
        P->SubmitGameInput(Chest,Id);
        TestTrue(TEXT("Pleural rule"),(P->GetBodyState().Injuries.Last().PleuralBloodLitres>0.)==(I==2));
    }
    return true;
}

PATIENT_CHECK(FPortableCare,"GameHealing")
bool FPortableCare::RunTest(const FString&)
{
    auto* P=Resident();
    auto In=SampleHit();
    int32 Id;
    P->SubmitGameInput(In,Id);
    auto Before=P->GetEffects();
    auto Volume=P->GetBloodLitres();
    In.Sequence++;
    In.Action=EHumanAction::Heal;
    In.Points=25;
    In.TargetInjuryId=Id;
    TestTrue(TEXT("Partial"),P->SubmitGameInput(In,Id)==EHumanResult::Applied && P->GetEffects().Mobility>Before.Mobility);
    TestTrue(TEXT("No volume creation"),Volume==P->GetBloodLitres());
    TestTrue(TEXT("Duplicate heal"),P->SubmitGameInput(In,Id)==EHumanResult::DuplicateOrOld);
    ++In.Sequence;
    In.Points=100;
    TestTrue(TEXT("Full"),P->SubmitGameInput(In,Id)==EHumanResult::Applied && P->GetBodyState().Injuries[0].BleedingLitresPerHour==0.);
    P->ApplyTestIncident(EHumanIncident::CatastrophicTrauma);
    ++In.Sequence;
    TestTrue(TEXT("No revival"),P->SubmitGameInput(In,Id)==EHumanResult::Rejected && P->GetEffects().bIncapacitated);
    return true;
}

PATIENT_CHECK(FPortableSignal,"EventsAndTime")
bool FPortableSignal::RunTest(const FString&)
{
    auto* P=Resident();
    int32 Changes=0,Id=0;
    bool bSafe=true;
    auto H=P->ChangedNative.AddLambda([&](const FHumanChange& C){
        ++Changes;
        int32 Temp;
        auto In=SampleHit();
        In.Sequence++;
        bSafe&=C.Version==1 && C.LastSequence==41 && C.SimulatedSeconds==P->GetPatientTime() &&
            P->SubmitGameInput(In,Temp)==EHumanResult::Rejected;
    });
    P->SubmitGameInput(SampleHit(),Id);
    P->ApplyTreatment(Id,EHumanCare::DefinitiveBleedControl);
    P->AdvanceSimulation(7201.);
    P->ChangedNative.Remove(H);
    TestTrue(TEXT("Snapshot visible during callback and re-entry blocked"),bSafe && Changes==4);
    TestTrue(TEXT("Advance past one hour"),FMath::IsNearlyEqual(P->GetPatientTime(),7201.) && !P->ConfigureClock(true,-1));
    const double T=P->GetPatientTime();
    P->AdvanceSimulation(86401.);
    TestTrue(TEXT("Reject oversize request without partial advance"),T==P->GetPatientTime());
    return true;
}

#undef PATIENT_CHECK
#endif
