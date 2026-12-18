#include "PhysiologyLabGameMode.h"

#include "Animation/SkeletalMeshActor.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "HumanPhysiologyComponent.h"
#include "PhysicsEngine/BodyInstance.h"
#include "PhysicsEngine/BodySetup.h"
#include "PhysicsEngine/PhysicsConstraintComponent.h"
#include "PhysicalMaterials/PhysicalMaterial.h"
#include "UnrealClient.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Engine/World.h"

FString APhysiologyLabGameMode::PatientName(int32 I) const
{
    return I==1 ? TEXT("Quinn") : CaseIndex==0 && Settings.bTwin ? TEXT("Quinn A") : TEXT("Manny");
}

void APhysiologyLabGameMode::PreparePad(FSubject& Subject)
{
    const auto Setup=LabFall::Surface(Settings,&Subject==&Subjects[0]?0:1);
    const bool Mat=Setup.Cm>0;
    const double Thickness=Mat ? Setup.Cm : 6;
    auto& Rig=*Subject.Apparatus;
    const FLinearColor Colors[]={FLinearColor(.34f,.37f,.40f),FLinearColor(.105f,.32f,.2f),FLinearColor(.055f,.30f,.55f)};
    const FVector Center(-145,0,-Thickness/2);
    // The top stays at world Z=0 for every trial. The recessed floor catches off-pad hits.
    auto* Pad=AddShape(Rig,Cube,Center,{430,385,Thickness},Colors[int32(Setup.Kind)]);
    Subject.Pad=Pad;
    Pad->SetCollisionProfileName(TEXT("BlockAll"));
    Pad->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
    Pad->SetNotifyRigidBodyCollision(true);
    auto* Material=NewObject<UPhysicalMaterial>(Pad);
    Material->Friction=Mat ? .90f : Setup.Kind==ELabSurface::Turf ? .83f : .63f;
    Material->Restitution=Mat ? .06f : .04f;
    Pad->SetPhysMaterialOverride(Material);
    AddShape(Rig,Cube,{-145,0,-35-Thickness/2},{425,380,70-Thickness},FLinearColor(.085f,.12f,.16f));
    if (!Mat) { return; }
    // Guided single-axis platform. The drive acts against a world anchor at the unloaded position.
    Pad->SetMassOverrideInKg(NAME_None,20.f,true);
    Pad->SetEnableGravity(false);
    Pad->SetSimulatePhysics(true);
    auto* Spring=NewObject<UPhysicsConstraintComponent>(&Rig);
    Rig.AddInstanceComponent(Spring);
    Spring->RegisterComponent();
    Spring->SetWorldLocation(Pad->GetComponentLocation());
    Spring->SetLinearXLimit(ELinearConstraintMotion::LCM_Locked,0);
    Spring->SetLinearYLimit(ELinearConstraintMotion::LCM_Locked,0);
    Spring->SetLinearZLimit(ELinearConstraintMotion::LCM_Limited,Setup.StrokeCm());
    Spring->SetAngularSwing1Limit(EAngularConstraintMotion::ACM_Locked,0);
    Spring->SetAngularSwing2Limit(EAngularConstraintMotion::ACM_Locked,0);
    Spring->SetAngularTwistLimit(EAngularConstraintMotion::ACM_Locked,0);
    Spring->SetLinearPositionDrive(false,false,true);
    Spring->SetLinearVelocityDrive(false,false,true);
    Spring->SetLinearDriveAccelerationMode(true);
    Spring->SetLinearDriveParams(Setup.Stiffness(),Setup.Damping(),0);
    Spring->SetConstrainedComponents(Pad,NAME_None,nullptr,NAME_None);
}

void APhysiologyLabGameMode::ReadFallMotion(int32 I)
{
    auto& S=Subjects[I];
    if (!S.bReleased || !S.Pad || (S.bContact && SceneSeconds-S.ContactTime>1.25)) {return;}
    auto& F=Trial.Tracks[I].Fall;
    // Capture the game interval even when the joint recorder skips a frame.
    F.Frames.Add(LabFall::FGameFrame{SceneSeconds,GetWorld()->GetDeltaSeconds(),bSlow?0.25:1.0});
    if (F.Pad.Cm>0)
    {
        const double Travel=-S.Pad->GetComponentLocation().Z-F.Pad.Cm/2;
        F.PeakTravel=FMath::Max(F.PeakTravel,Travel);
        F.PeakRebound=FMath::Max(F.PeakRebound,-Travel);
        S.BeforePadSpeed=S.Pad->GetPhysicsLinearVelocity().Z*.01;
    }
    if (F.Poses.IsEmpty() || SceneSeconds-F.Poses.Last().Seconds>=1./120.-1.e-6)
    {
        auto& Frame=F.Poses.AddDefaulted_GetRef();
        Frame.Seconds=SceneSeconds;
        Frame.Travel=F.Pad.Cm>0 ? -S.Pad->GetComponentLocation().Z-F.Pad.Cm/2 : 0;
        Frame.Points.Reserve(LabFall::Joints().Num());
        for (const auto& Joint : LabFall::Joints())
        {
            Frame.Points.Add(S.Actor->GetSkeletalMeshComponent()->GetSocketLocation(Joint)-S.Origin);
        }
    }
    // Post-physics values from this frame are the prior sample for next frame's callbacks.
    for (auto* Body : S.Actor->GetSkeletalMeshComponent()->Bodies)
    {
        if (Body && Body->IsInstanceSimulatingPhysics() && Body->GetBodySetup())
        {
            S.Velocities.Add(Body->GetBodySetup()->BoneName,Body->GetUnrealWorldVelocity()*.01);
        }
    }
}

void APhysiologyLabGameMode::RecordFallHit(int32 I,FName Bone,FVector Position,FVector Impulse,bool bOffPad)
{
    auto& S=Subjects[I];
    auto& Track=Trial.Tracks[I];
    if (S.bContact && SceneSeconds-S.ContactTime>1.25) {return;}
    auto& F=Track.Fall;
    LabFall::FContact Hit;
    Hit.Bone=Bone;
    Hit.PositionCm=Position;
    Hit.ImpulseNs=Impulse*.01;
    Hit.Seconds=SceneSeconds+GetWorld()->GetDeltaSeconds();
    Hit.bOffPad=bOffPad;
    if (const auto* V=S.Velocities.Find(Bone)) { Hit.BeforeMps=*V; Hit.bVelocity=true; }
    Hit.PadSpeed=bOffPad ? 0 : S.BeforePadSpeed;
    if (F.Pad.Cm>0 && !bOffPad) { Hit.CompressionCm=-S.Pad->GetComponentLocation().Z-F.Pad.Cm/2; }
    if (!S.bContact)
    {
        Contact(S,Bone,Impact.Speed);
        S.ContactTime=Hit.Seconds;
    }
    S.MaxImpulse=FMath::Max(S.MaxImpulse,Hit.ImpulseNs.Size());
    if (F.Append(Hit,S.LocalCase))
    {
        auto& Injury=S.LocalCase.Injuries.Last();
        if (const auto* Body=S.Actor->GetSkeletalMeshComponent()->GetBodyInstance(Bone))
        {
            // Anchor to the actual contact point as the articulated body moves.
            Injury.LocalOffset=Body->GetUnrealWorldTransform().InverseTransformPosition(Position).GetClampedToMaxSize(55.);
        }
        ApplyLabInjury(*S.Body,Injury);
        SampleMonitor(I);
        TrialEvent(I,FString::Printf(TEXT("Contact %d / %s / score %.1f"),F.Hits.Num(),*Bone.ToString(),Hit.Score()),true);
        Monitor.Mark(I,TEXT("Contact"));
    }
}

void APhysiologyLabGameMode::AccountSurface(int32 I,const FHumanBodyState& State)
{
    const auto& S=Subjects[I];
    for (const auto& Injury : State.Injuries)
    {
        if (!Injury.bExternalLoss || !S.LocalCase.Injuries.IsValidIndex(Injury.Id-1)) {continue;}
        FVector Point=InjuryPoint(I,S.LocalCase.Injuries[Injury.Id-1]);
        // Vertical transfer to an exposed floor is a display assumption. Vehicle interiors are excluded.
        const bool bClear=!(CaseIndex>=2 && CaseIndex<=5) && FMath::Abs(Point.X)<1500 && FMath::Abs(Point.Y)<1500;
        Point.Z=Ground->GetActorLocation().Z+1;
        if (S.Pad && S.Pad->Bounds.GetBox().IsInsideXY(Point))
        {
            Point.Z=S.Pad->Bounds.GetBox().Max.Z+1;
        }
        Trial.Tracks[I].Surface.Update(Injury,State.SimulatedSeconds,Point,bClear);
    }
}

void APhysiologyLabGameMode::SelectSite(int32 I,int32 Site)
{
    if (Monitor.Restricted() || !Subjects[I].LocalCase.Injuries.IsValidIndex(Site)) {return;}
    if (Selected!=I) {Select(I);}
    FocusSite=Site;
    bShowRecords=true;
    bShowStats=false;
    if (Readout) {Readout->ScrollToStart();}
}

FString APhysiologyLabGameMode::EvidenceText() const
{
    const auto& F=Trial.Tracks[Selected].Fall;
    const auto& S=Subjects[Selected];
    if (!S.bContact)
    {
        return FString::Printf(TEXT("%s  /  %s\nRequested  %s\nIdeal vertical speed %.2f m/s\n%s"),
            Settings.bPhysics?TEXT("Physics"):TEXT("Authored case"),*LabFall::Surface(Settings,Selected).Label(),
            LabFall::Request(Settings.Landing),Impact.Speed, Settings.bPhysics ? TEXT("Waiting for solver contacts.") : TEXT("Injury selected by operator."));
    }
    FString Text=F.Summary();
    if (!F.bPhysics) {Text+=TEXT("\nAuthored finding / independent of contact");}
    if (F.Pad.Cm>0)
    {
        Text+=FString::Printf(TEXT("\nTravel %.2f cm  /  rebound %.2f cm"),F.PeakTravel,F.PeakRebound);
    }
    Text+=FString::Printf(TEXT("\n%d callbacks  /  peak %.1f N·s"),F.Hits.Num(),S.MaxImpulse);
    if (F.Omitted) { Text+=TEXT("  /  truncated"); }
    const int32 Pick=FocusSite<0?0:FocusSite;
    const auto* H=F.Hits.FindByPredicate([Pick](const auto& E){return E.SiteIndex==Pick;});
    if (!H && F.Hits.Num()) {H=&F.Hits[0];}
    if (H)
    {
        Text+=FString::Printf(TEXT("\n%s  /  %.3f s  /  %.2f N·s\n%s"),
            *H->Bone.ToString(),H->Seconds,H->ImpulseNs.Size(),H->bVelocity?
            *FString::Printf(TEXT("Approach %.2f m/s  /  score %.1f"),H->Approach(),H->Score()):TEXT("Velocity unavailable"));
    }
    if (F.bPhysics) {Text+=TEXT("\nGame score = ½ vertical impulse × closing speed. First score ≥55 per region. See report for rules.");}
    return Text;
}

void APhysiologyLabGameMode::FallSmoke()
{
#if WITH_DEV_AUTOMATION_TESTS
    static int32 Frame=0,RunId=0;
    ++Frame;
    if (Frame==30)
    {
        Settings=FLabSettings();
        Settings.bTwin=true;
        Settings.LaneA=1;
        Settings.Surface=RunId%3==0?ELabSurface::Concrete:ELabSurface::CrashMat;
        Settings.MatCm=RunId%3==1?10:30;
        if (RunId==9) { Settings.bPhysics=false; Settings.AuthoredKind=0; }
        if (RunId==10) {Settings.Landing=ELabLanding::Back; Settings.LaneA=0;}
        if (RunId==11) {Settings.Height=0.5; Settings.LaneA=3;}
        LoadCase(0);
        Select(1,true);
    }
    if (Frame==40) { Run(true); }
    if (Frame==300)
    {
        for (int32 I=0; I<2; ++I)
        {
            const auto& F=Trial.Tracks[I].Fall;
            const auto& S=Subjects[I];
            FString Top;
            int32 Kept=0;
            for (const auto& H : F.Hits)
            {
                if (Kept++>=4 && H.SiteIndex<0) {continue;}
                Top+=FString::Printf(TEXT(" %s %.2f/%.2f/%.1f"),*H.Bone.ToString(),H.Approach(),H.ImpulseNs.Size(),H.Score());
            }
            UE_LOG(LogTemp,Display,TEXT("DROP%02d %d %s hit=%d F=%d travel=%.2f peak=%.2f sites=%d %s"),
                RunId,I,*F.Pad.Label(),F.Hits.Num(),F.bFallback,F.PeakTravel,S.MaxImpulse,S.LocalCase.Injuries.Num(),*Top);
        }
        if (CanTreat()) {StepTime(600); CloseTrial(LabTrial::EStatus::Completed,TEXT("Benchmark handoff."));}
        else { CloseTrial(LabTrial::EStatus::Failed,TEXT("Endpoint missed.")); }
    }
    if (Frame==306)
    {
        Frame=0;
        ++RunId;
        if (RunId>11) { FPlatformMisc::RequestExit(false); }
    }
#endif
}

void APhysiologyLabGameMode::EvidenceSmoke()
{
#if WITH_DEV_AUTOMATION_TESTS
    static int32 Frame=0;
    ++Frame;
    auto Shot=[](const TCHAR* File){ FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir()/File,true,false); };
    if (Frame==34)
    {
        Settings=FLabSettings();
        Settings.LaneA=3;
        Settings.bTwin=true;
        bSlow=true;
        LoadCase(0);
        Select(1,true);
    }
    if (Frame==48) { Shot(TEXT("Setup.png")); }
    if (Frame==54) { Run(true); }
    if (Frame==358) { Shot(TEXT("Flight.png")); }
    if (Frame==454) { Shot(TEXT("Contact.png")); }
    if (Frame==555)
    {
        SelectSite(1,0);
        Select(1);
        Zoom=0.88;
    }
    if (Frame==584) { Shot(TEXT("Evidence.png")); }
    if (Frame==1070)
    {
        bSlow=false;
        Run(false);
        StepTime(600);
        Dispatch(ELabCareStage::Surgery);
    }
    if (Frame==1360) { ShowLossTrends(); }
    if (Frame==1367) { Shot(TEXT("Loss.png")); }
    if (Frame==1370)
    {
        StepTime(600);
        CloseTrial(LabTrial::EStatus::Completed,TEXT("Care handoff."));
    }
    if (Frame==1388) { Shot(TEXT("Outcome.png")); }
    if (Frame==1395) { BranchTrial(); }
    if (Frame==1415) { Shot(TEXT("Comparison.png")); }
    if (Frame==1425)
    {
        Settings=FLabSettings();
        Settings.bPhysics=false;
        Settings.AuthoredKind=3;
        bShowSurface=true;
        LoadCase(0);
        Select(1);
        Run(true);
    }
    if (Frame==1700) {StepTime(600);}
    if (Frame==1724) { Shot(TEXT("Surface.png")); }
    if (Frame==1735) { Dispatch(ELabCareStage::FirstAid); }
    if (Frame==2035)
    {
        StepTime(600);
        CloseTrial(LabTrial::EStatus::Completed,TEXT("External loss handoff."));
    }
    if (Frame==2045)
    {
        LoadCase(10);
        Run(true);
    }
    if (Frame==2315) {StepTime(600); Dispatch(ELabCareStage::FirstAid);}
    if (Frame==2615)
    {
        StepTime(600);
        CloseTrial(LabTrial::EStatus::Completed,TEXT("Mixed-source handoff."));
    }
    if (Frame==2630) { FPlatformMisc::RequestExit(false); }
#endif
}
