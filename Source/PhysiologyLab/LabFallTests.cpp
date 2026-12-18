#include "LabTrial.h"

#include "HumanPhysiologyComponent.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS
namespace ImpactChecks
{
    using namespace LabFall;
    using namespace HumanPhysiology;
    static bool Balanced(const FHumanBodyState& B)
    {
        double Sites=0,Initial=0,External=0;
        for (const auto& I : B.Injuries)
        {
            Sites+=I.BloodLostLitres;
            Initial+=I.InitialLossLitres;
            if (I.bExternalLoss) {External+=I.BloodLostLitres;}
        }
        const double Expected=B.NormalBloodLitres+B.BloodReplacedLitres+B.PlasmaReplenishedLitres+B.RegeneratedLitres-Sites;
        return FMath::Abs(Expected-B.BloodLitres)<1.e-8 && FMath::Abs(Initial-B.InitialLossLitres)<1.e-8
            && FMath::Abs(Sites-B.TotalBloodLostLitres)<1.e-8 && FMath::Abs(External-B.ExternalLossLitres)<1.e-8
            && FMath::Abs(Sites-External-B.InternalLossLitres)<1.e-8;
    }

    IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFallSource,"PhysiologyLab.Physics.ContactEvidence",
        EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
    bool FFallSource::RunTest(const FString&)
    {
        FLabSettings S;
        FLabImpact Impact;
        auto Case=ConfigureLabCase(0,S,Impact,70);
        FHistory F;
        F.bPhysics=true;
        F.Requested=ELabLanding::LeftSide;
        FContact C;
        C.Bone=TEXT("foot_r");
        C.BeforeMps=FVector(0,0,-7);
        C.ImpulseNs=FVector(0,0,60);
        C.bVelocity=true;
        TestTrue(TEXT("Observed right foot overrides requested side"),F.Append(C,Case) &&
            Case.Injuries[0].Region==EHumanRegion::RightFoot && F.Match()==TEXT("Mismatch"));
        TestFalse(TEXT("Persistent contact cannot produce a second site"),F.Append(C,Case));
        C.Bone=TEXT("spine_05");
        C.Seconds=.12;
        TestTrue(TEXT("Follow-up contacts remain independent"),F.Append(C,Case) &&
            Case.Injuries.Last().Region==EHumanRegion::Chest && F.Hits.Last().SiteIndex==1);
        C.Bone=TEXT("pelvis");
        C.PadSpeed=-6.9;
        TestFalse(TEXT("Relative closing speed accounts for pad motion"),F.Append(C,Case));
        C.PadSpeed=0;
        C.bVelocity=false;
        TestFalse(TEXT("Missing velocity"),F.Append(C,Case));
        C.bVelocity=true;
        C.Bone=NAME_None;
        TestFalse(TEXT("Unknown bone"),F.Append(C,Case));
        C.Bone=TEXT("head");
        C.bOffPad=true;
        TestFalse(TEXT("Off-pad hit explicitly excluded"),F.Append(C,Case));
        F.bFallback=true;
        TestTrue(TEXT("Timeout stays visible"),F.Match().Contains(TEXT("Fallback")));
        return true;
    }

    IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFallMode,"PhysiologyLab.Physics.MatchedInputs",
        EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
    bool FFallMode::RunTest(const FString&)
    {
        FLabSettings S;
        FLabImpact A,B;
        S.LaneA=1;
        S.Surface=ELabSurface::CrashMat;
        auto Thin=ConfigureLabCase(0,S,A,70);
        const auto Pad=Surface(S,1);
        S.MatCm=30;
        const auto Thick=ConfigureLabCase(0,S,B,70);
        TestTrue(TEXT("Only pad parameters change"),A.Speed==B.Speed && A.Energy==B.Energy &&
            Surface(S,0).Cm==0 && Surface(S,1).StrokeCm()==3*Pad.StrokeCm() &&
            Surface(S,1).Stiffness()==Pad.Stiffness()/3.);
        TestTrue(TEXT("No contacts, no findings"),Thin.Injuries.IsEmpty() && Thick.Injuries.IsEmpty());
        S.bPhysics=false;
        S.AuthoredKind=0;
        auto Control=ConfigureLabCase(0,S,A,70);
        FHistory H;
        FContact C;
        C.Bone=TEXT("head");
        C.bVelocity=true;
        C.BeforeMps.Z=-7;
        C.ImpulseNs.Z=140;
        TestTrue(TEXT("Explicit no-injury control keeps solver evidence"),!H.Append(C,Control) && Control.Injuries.IsEmpty() && H.Hits.Num()==1);
        S.AuthoredKind=3;
        S.AuthoredSite=int32(EHumanRegion::RightArm);
        auto Assigned=ConfigureLabCase(0,S,A,70);
        TestTrue(TEXT("Deliberate site independent of contact"),!H.Append(C,Assigned) && Assigned.Injuries.Num()==1 &&
            Assigned.Injuries[0].Region==EHumanRegion::RightArm && Assigned.Injuries[0].Kind==EHumanInjury::Laceration);
        return true;
    }

    IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOnset,"PhysiologyLab.Physics.OnsetOnce",
        EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
    bool FOnset::RunTest(const FString&)
    {
        auto B=CreateBody({});
        const int32 Id=Injure(B,EHumanRegion::Chest,EHumanInjury::InternalBleeding,.5,1.);
        TestFalse(TEXT("Negative volume blocked"),InitialLoss(B,Id,-.1));
        TestTrue(TEXT("Post initial debit"),InitialLoss(B,Id,.1));
        TestFalse(TEXT("Duplicate event blocked"),InitialLoss(B,Id,.1));
        TestTrue(TEXT("Pleural collection is part of internal loss"),B.Injuries[0].PleuralBloodLitres==.1 &&
            B.InternalLossLitres==.1 && B.ExternalLossLitres==0 && Balanced(B));
        const int32 Delayed=Injure(B,EHumanRegion::RightArm,EHumanInjury::Laceration,.2,.1);
        Advance(B,10);
        TestFalse(TEXT("Cannot silently backdate onset"),InitialLoss(B,Delayed,.1));
        TestTrue(TEXT("Volume and sites reconcile"),Balanced(B));
        auto Limited=CreateBody({});
        const int32 Capped=Injure(Limited,EHumanRegion::LeftArm,EHumanInjury::Laceration,.5,.5);
        TestTrue(TEXT("Loss bounded by supply"),InitialLoss(Limited,Capped,20.) && Limited.bDead &&
            Limited.ExternalLossLitres==Limited.NormalBloodLitres && Balanced(Limited));
        return true;
    }

    IMPLEMENT_SIMPLE_AUTOMATION_TEST(FClockComparison,"PhysiologyLab.Physics.LiveAndSkip",
        EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
    bool FClockComparison::RunTest(const FString&)
    {
        auto Live=CreateBody({});
        const int32 Skin=Injure(Live,EHumanRegion::LeftArm,EHumanInjury::Laceration,.91,2.0);
        const int32 Trunk=Injure(Live,EHumanRegion::Abdomen,EHumanInjury::InternalBleeding,.5,.6);
        InitialLoss(Live,Skin,.02);
        InitialLoss(Live,Trunk,.05);
        auto Skip=Live;
        for (int32 Stage=0;Stage<3;++Stage)
        {
            for (int32 Frame=0;Frame<36000;++Frame) {Advance(Live,1./60.);}
            Advance(Skip,600);
            const double LossMl=1000*FMath::Abs(Live.TotalBloodLostLitres-Skip.TotalBloodLostLitres);
            const double VolumeMl=1000*FMath::Abs(Live.BloodLitres-Skip.BloodLitres);
            const int32 PulseDelta=FMath::Abs(EstimateVitals(Live).PulseBpm-EstimateVitals(Skip).PulseBpm);
            AddInfo(FString::Printf(TEXT("Step %d / loss difference %.8f mL / volume %.6f mL / pulse %d"),Stage,LossMl,VolumeMl,PulseDelta));
            TestTrue(TEXT("Live and skip within 0.001 mL loss, 0.2 mL circulation and one bpm"),
                LossMl<.001 && VolumeMl<.2 && PulseDelta<=1 && Balanced(Live) && Balanced(Skip));
            for (auto* B : {&Live,&Skip})
            {
                if (Stage==0) {Treat(*B,Skin,EHumanCare::Dressing);}
                if (Stage==1)
                {
                    Treat(*B,Trunk,EHumanCare::DefinitiveBleedControl);
                    Treat(*B,Skin,EHumanCare::DefinitiveBleedControl);
                    ReplaceBlood(*B,.15);
                }
            }
        }
        TestTrue(TEXT("Onset stays fixed"),FMath::IsNearlyEqual(Skip.InitialLossLitres,.07) && Balanced(Skip));
        return true;
    }

    IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTransfer,"PhysiologyLab.Physics.ExternalTransfer",
        EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
    bool FTransfer::RunTest(const FString&)
    {
        LabTrial::FSurfaceLoss Floor;
        auto B=CreateBody({});
        const int32 Closed=Injure(B,EHumanRegion::Abdomen,EHumanInjury::InternalBleeding,.5,1.);
        const int32 Open=Injure(B,EHumanRegion::LeftArm,EHumanInjury::Laceration,.4,.5);
        InitialLoss(B,Closed,.2);
        InitialLoss(B,Open,.02);
        auto Update=[&](double X,bool Clear)
        {
            for (auto& Site:B.Injuries) {Floor.Update(Site,B.SimulatedSeconds,FVector(X,0,0),Clear);}
        };
        Update(0,true);
        Update(0,true);
        TestTrue(TEXT("Only one external deposit"),Floor.Cells.Num()==1 && Floor.Reached==.02);
        Advance(B,600);
        Update(80,true);
        TestTrue(TEXT("Movement leaves previous cell intact"),Floor.Cells.Num()==2 && Floor.Cells[0].Litres==.02 &&
            FMath::IsNearlyEqual(Floor.Reached,B.ExternalLossLitres));
        Advance(B,60);
        Update(160,false);
        const double Before=Floor.Reached;
        Update(160,true);
        Treat(B,Open,EHumanCare::Dressing);
        Advance(B,600);
        Update(240,true);
        TestTrue(TEXT("Blocked or covered loss stays off floor"),Floor.Reached==Before &&
            B.ExternalLossLitres>Before && Floor.Cells.Num()==2 && Balanced(B));
        return true;
    }

    IMPLEMENT_SIMPLE_AUTOMATION_TEST(FReplayProjection,"PhysiologyLab.Physics.ReplayPrivacy",
        EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
    bool FReplayProjection::RunTest(const FString&)
    {
        LabTrial::FRun Run;
        Run.Role=LabMonitor::EAccess::Instructor;
        Run.Scenario=GetLabCases()[0];
        Run.Status=LabTrial::EStatus::Recording;
        LabMonitor::FMonitor M;
        M.SetAccess(Run.Role,LabMonitor::FirstAid);
        auto* B=NewObject<UHumanPhysiologyComponent>();
        StartLabCase(*B,GetLabCases()[10]);
        auto& T=Run.Tracks[0];
        T.Fall.Height=2.5;
        T.Fall.bPhysics=true;
        T.Fall.Hits.AddDefaulted_GetRef().Bone=TEXT("private_bone");
        T.Fall.Poses.AddDefaulted_GetRef().Seconds=1.;
        T.Fall.Frames.Add(LabFall::FGameFrame{1.,1./240.,.25});
        T.Finish(*B);
        M.Capture(0,T.Final,B->GetVitals(),true,true);
        Run.Sample(0,M);
        Run.Close(LabTrial::EStatus::Completed,TEXT("Handoff"));
        FString J,C,H;
        Run.Export(false,J,C,H);
        TestTrue(TEXT("Full record includes source and history"),J.Contains(TEXT("private_bone")) &&
            J.Contains(TEXT("gameFrames")) && C.Contains(TEXT("Internal loss")) && C.Contains(TEXT("External loss")) && H.Contains(TEXT("Replay impact")));
        Run.Export(true,J,C,H);
        for (const FString* File : {&J,&C,&H})
        {
            TestFalse(TEXT("Learner excludes solver and private loss data"),File->Contains(TEXT("private_bone")) ||
                File->Contains(TEXT("Internal loss")) || File->Contains(TEXT("externalLossLitres")) ||
                File->Contains(TEXT("gameFrames")) || File->Contains(TEXT("floorDeposits")) || File->Contains(TEXT("impactPlay")));
        }
        const auto& Sample=M.Latest(0);
        TestTrue(TEXT("Initial measurement reaches all totals"),Sample.Values[LabMonitor::ExternalLoss]==.02 &&
            Sample.Values[LabMonitor::InternalLoss]==.05 &&
            FMath::IsNearlyEqual(Sample.Values[LabMonitor::InitialLoss],Sample.Values[LabMonitor::TotalLoss]));
        LabMonitor::FLayout Layout;
        TestTrue(TEXT("M2 saved channel order migrates"),Layout.Decode(TEXT("1,6,16383,1,0,1,2,3,4,5,6,7,8,9,10,11,12,13"))
            && Layout.Order.Num()==LabMonitor::Count && Layout.Pinned==1);
        return true;
    }
}
#endif
