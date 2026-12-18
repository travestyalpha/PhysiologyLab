#include "PhysiologyLabGameMode.h"

#include "Animation/AnimSequence.h"
#include "Animation/SkeletalMeshActor.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Components/PoseableMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "Engine/SkeletalMesh.h"
#include "GameFramework/PlayerController.h"
#include "HumanPhysiologyComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "PhysicsEngine/BodyInstance.h"
#include "Widgets/Layout/SScrollBox.h"
#include "UnrealClient.h"

APhysiologyLabGameMode::APhysiologyLabGameMode()
{
    DefaultPawnClass = nullptr;
    PlayerControllerClass = ALabPlayerController::StaticClass();
    PrimaryActorTick.bCanEverTick = true;
    PrimaryActorTick.bTickEvenWhenPaused = true;
    PrimaryActorTick.TickGroup = TG_PostPhysics;
    bPauseable = true;
}

void APhysiologyLabGameMode::StartPlay()
{
    Super::StartPlay();
    bPairProfile=FParse::Param(FCommandLine::Get(),TEXT("LabPair"));
    bCoreSmoke=FParse::Param(FCommandLine::Get(),TEXT("CoreCheck"));
    bProfiling=FParse::Param(FCommandLine::Get(),TEXT("LabProfile"));
    if (FParse::Param(FCommandLine::Get(),TEXT("LabHeadless"))) {Headless();return;}
    BuildStage();
    CreateMannequins();
    Monitor.Initialize();
    if (bProfiling) { BeginProfile(); return; }
    const int32 Recovered = LabTrial::Recover(LabTrial::Root(),Monitor.GetAccess());
    RecoveredRuns=Recovered;
    const auto* Cmd=FCommandLine::Get();
    bLibrary=Monitor.GetAccess()==LabMonitor::EAccess::Sandbox && !FParse::Param(Cmd,TEXT("Sandbox")) &&
        !FCString::Stristr(Cmd,TEXT("Smoke"));
    if (Recovered) { UE_LOG(LogTemp,Display,TEXT("Recovered %d interrupted lab runs"),Recovered); }
    LoadCase(0);
    ConnectViewport();
    UE_LOG(LogTemp, Display, TEXT("Physiology Lab ready: %d scenarios, Manny and Quinn"), GetLabCases().Num());
}

void APhysiologyLabGameMode::ConnectViewport()
{
    UGameViewportClient* Viewport = GetWorld()->GetGameViewport();
    APlayerController* Controller = GetWorld()->GetFirstPlayerController();
    if (!Viewport || !Controller || !Controller->IsLocalController()) { return; }
    Controller->SetViewTarget(Camera);
    Controller->bShowMouseCursor = true;
    Overlay = BuildOverlay();
    Controller->SetInputMode(FInputModeGameAndUI().SetWidgetToFocus(Overlay).SetHideCursorDuringCapture(false)
        .SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock));
    Viewport->AddViewportWidgetContent(Overlay.ToSharedRef(), 10);
    UE_LOG(LogTemp, Display, TEXT("Physiology Lab attached the patient readout and treatment controls"));
}

void APhysiologyLabGameMode::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    if (Trial.Active()) { CloseTrial(LabTrial::EStatus::Interrupted,TEXT("Session closed before the endpoint.")); }
    if (NeedsSave()) { UE_LOG(LogTemp,Warning,TEXT("Lab report pending. Check local storage.")); }
    if (Overlay && GetWorld()->GetGameViewport())
    {
        GetWorld()->GetGameViewport()->RemoveViewportWidgetContent(Overlay.ToSharedRef());
    }
    Overlay.Reset();
    MonitorWidget.Reset();
    Readout.Reset();
    ReviewScroll.Reset();
    Super::EndPlay(EndPlayReason);
}

void APhysiologyLabGameMode::Run(bool bPlay)
{
    if (bPlay && Trial.Closed()) { ShowReview(false); return; }
    if (bPlay && !bStarted && !BeginTrial()) { return; }
    bStarted |= bPlay;
    bRunning = bPlay;
    UGameplayStatics::SetGamePaused(this, !bPlay && bStarted);
    UGameplayStatics::SetGlobalTimeDilation(this, bSlow ? 0.25f : 1.0f);
}

void APhysiologyLabGameMode::Replay()
{
    LoadCase(CaseIndex);
    Run(true);
}

void APhysiologyLabGameMode::LoadCase(int32 Index)
{
    if (!ResetTrial()) { return; }
    ResetMonitor();
    CaseIndex = Index;
    FocusSite=INDEX_NONE;
    Ground->SetActorLocation(FVector(0,0,Index==0?-70.:0.));
    SceneSeconds = 0.0;
    CareSeconds = 0.0;
    bStarted = bRunning = bResponding = bAutoSent = false;
    Run(false);
    Scenario = ConfigureLabCase(Index, Settings, Impact, Subjects[1].Body->Profile.MassKg);
    CareFeedback.Reset();
    CareStage = ELabCareStage::FirstAid;
    CareId = 0;
    Responder->SetActorHiddenInGame(true);
    Dressing->SetVisibility(false);
    for (FSubject& Subject : Subjects)
    {
        Subject.bReleased = Subject.bContact = false;
        Subject.ContactTime = Subject.MaxImpulse = Subject.ContactSpeed = 0.0;
        Subject.HitBone = NAME_None;
        Subject.LocalCase=Scenario;
        Subject.Velocities.Reset();
        Subject.Pad=nullptr;
        Subject.BeforePadSpeed=0;
        for (auto& Highlight : Subject.Highlights)
        {
            Highlight.Glow->SetVisibility(false);
            Highlight.Skin->SetVisibility(false);
        }
        Subject.Body->ResetBody();
        USkeletalMeshComponent* Mesh = Subject.Actor->GetSkeletalMeshComponent();
        Mesh->SetVisibility(true);
        Subject.SeatedPose->SetVisibility(false);
        Mesh->SetSimulatePhysics(false);
        Mesh->SetAllBodiesSimulatePhysics(false);
        Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Mesh->SetAllBodiesPhysicsBlendWeight(0.0f);
        auto* Asset=(&Subject==&Subjects[1] || (Settings.bTwin))?QuinnAsset.Get():MannyAsset.Get();
        if (Mesh->GetSkeletalMeshAsset()!=Asset)
        {
            Mesh->SetSkeletalMesh(Asset);
            Subject.SeatedPose->SetSkinnedAssetAndUpdate(Asset);
            for (auto& H : Subject.Highlights)
            {
                H.Skin->SetSkeletalMesh(Asset);
                H.Skin->SetLeaderPoseComponent(Mesh,true);
            }
        }
        Mesh->SetWorldTransform(FTransform(FRotator(0, 90, 0), Subject.Origin), false, nullptr, ETeleportType::ResetPhysics);
        SetClip(*Mesh, Idle);
        PrepareApparatus(Subject);
        PoseScene(Subject);
    }
    for (int32 I=0; I<2; ++I) { SampleMonitor(I); }
    if (Readout) { Readout->ScrollToStart(); }
    RefreshPatients();
    AimCamera(true);
}

void APhysiologyLabGameMode::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    if (bProfiling) { RunProfile(); return; }
    if (!Overlay) { ConnectViewport(); }
    if (!bStarted && CaseIndex >= 2 && CaseIndex <= 7)
    {
        for (FSubject& Subject : Subjects) { PoseRider(Subject, 0); }
    }
    if (bRunning && DeltaSeconds > 0.0f)
    {
        SceneSeconds += DeltaSeconds;
        for (FSubject& Subject : Subjects)
        {
            const bool bPreviouslyInjured = Subject.bContact;
            PoseScene(Subject);
            if (CaseIndex==0) { ReadFallMotion(&Subject==&Subjects[0]?0:1); }
            if (bPreviouslyInjured && SceneSeconds>Subject.ContactTime+1.e-6)
            {
                const bool bSettled = SceneSeconds >= Subject.ContactTime + 2.5;
                const double Rate = bSettled && !bResponding ? ClinicalRate : 1.0;
                TrialStep(&Subject == &Subjects[0] ? 0 : 1,DeltaSeconds*Rate);
            }
        }
        CheckEndpoint();
        if (bRunning && bAutoMedic && !bAutoSent && CanTreat())
        {
            bAutoSent = true;
            Dispatch(Guided()?ELabCareStage::FirstAid:ELabCareStage::Paramedic);
        }
        if (bRunning && bResponding) { AnimateMedic(DeltaSeconds); }
        RefreshPatients();
    }
    if (bFinishRequested && CanTreat() && (!bAutoMedic || bAutoSent)) {FinishCore();}
    AimCamera();
    UpdateGlows();
    if (bCoreSmoke) { CoreSmoke(); }
    if (bPairProfile) {ProfilePair();}
#if WITH_DEV_AUTOMATION_TESTS
    if (FParse::Param(FCommandLine::Get(),TEXT("EvidenceSmoke"))) { EvidenceSmoke(); }
    if (FParse::Param(FCommandLine::Get(),TEXT("FallSmoke"))) { FallSmoke(); }
    if (FParse::Param(FCommandLine::Get(),TEXT("TrialSmoke"))) { TrialSmoke(); }
    if (FParse::Param(FCommandLine::Get(), TEXT("MonitorSmoke")) &&
        !FParse::Param(FCommandLine::Get(), TEXT("LabLearner")) &&
        !FParse::Param(FCommandLine::Get(), TEXT("LabInstructor"))) { MonitorSmoke(); }
    if (FParse::Param(FCommandLine::Get(), TEXT("LabSmoke")))
    {
        static int32 Frame = 0;
        ++Frame;
        auto Capture = [](const TCHAR* Name)
        {
            FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() / Name, true, false);
        };
        if (Frame == 60) { Capture(TEXT("LabReady.png")); }
        if (Frame == 70) { Run(true); }
        if (Frame == 107) { Capture(TEXT("LabDrop.png")); }
        if (Frame == 180) { Capture(TEXT("LabAfter.png")); }
        if (Frame == 186) { bShowPins = false; Zoom = 0.79; }
        if (Frame == 201) { Capture(TEXT("LabSkin.png")); }
        if (Frame == 208) { bShowPins = true; Zoom = 1; }
        if (Frame == 213) { Dispatch(ELabCareStage::Paramedic); }
        if (Frame == 320) { Capture(TEXT("LabMedic.png")); }
        if (Frame == 365)
        {
            UE_LOG(LogTemp, Display, TEXT("Care check %s | events %d"), *CareFeedback, Subjects[1].Body->GetTimeline().Num());
            Settings.Landing = ELabLanding::LeftSide;
            Replay();
        }
        if (Frame == 500)
        {
            Capture(TEXT("LabReplay.png"));
            UE_LOG(LogTemp, Display, TEXT("Replay check %s"), *Findings());
        }
        if (Frame == 511 && FParse::Param(FCommandLine::Get(), TEXT("DropOnly"))) { FPlatformMisc::RequestExit(false); }
        if (Frame == 515) { LoadCase(2); Run(true); }
        if (Frame == 535) { Capture(TEXT("LabCar.png")); }
        if (Frame == 605) { Capture(TEXT("LabCrash.png")); }
        if (Frame == 625) { LoadCase(7); Run(true); }
        if (Frame == 640) { Capture(TEXT("LabBike.png")); }
        if (Frame == 712) { LoadCase(9); Run(true); }
        if (Frame == 812) { Capture(TEXT("LabBurn.png")); }
        if (Frame == 823) { FPlatformMisc::RequestExit(false); }
    }
#endif
}

void APhysiologyLabGameMode::StepTime(double Seconds)
{
    if (!CanTreat()) { return; }
    Run(false);
    const double Before=Elapsed[1];
    AdvancePair(Seconds);
    TrialEvent(-1,FString::Printf(TEXT("Time jump / %.2f s advanced / %.0f s requested"),Elapsed[1]-Before,Seconds));
    for (int32 I=0; I<2; ++I) { Monitor.Mark(I, TEXT("Time jump")); }
    CheckEndpoint();
    RefreshPatients();
}

void APhysiologyLabGameMode::SampleMonitor(int32 Index, bool bForce, bool bCheck, bool bGap)
{
    const auto* Body = Subjects[Index].Body;
    const auto State=Body->GetBodyState();
    if (Monitor.Capture(Index, State, Body->GetVitals(), bForce, bCheck, bGap) && Trial.Active())
    {
        Trial.Sample(Index,Monitor);
        if (State.ExternalLossLitres>0 && !Trial.Learner()) {AccountSurface(Index,State);}
        if (bCheck) { TrialEvent(Index,TEXT("Manual check"),Monitor.IsInstructor() && !Monitor.Restricted()); }
        if (bForce)
        {
            const FString Kit = LabTrial::Equipment(Monitor,Index);
            if (Kit!=LastKit[Index])
            {
                TrialEvent(Index,Kit,Monitor.IsInstructor() && !Monitor.Restricted());
                LastKit[Index]=Kit;
            }
        }
    }
}

void APhysiologyLabGameMode::AdvancePair(double Seconds)
{
    // Match the existing five-second integration steps on whole-minute jumps.
    for (double Remaining = Seconds; Remaining > 0.0; Remaining -= 5.0)
    {
        for (int32 I=0; I<2; ++I)
        {
            TrialStep(I,FMath::Min(Remaining,5.0));
        }
        if (Trial.Minutes && FMath::Min(Elapsed[0],Elapsed[1])>=Trial.Minutes*60.0) { break; }
    }
}

void APhysiologyLabGameMode::RefreshPatients()
{
    for (int32 Index = 0; Index < 2; ++Index)
    {
        PatientText[Index] = DescribeLabPatient(*Subjects[Index].Body, Subjects[Index].LocalCase);
    }
}

APhysiologyLabGameMode::FHighlight APhysiologyLabGameMode::MakeHighlight(FSubject& Subject)
{
    auto* Light = NewObject<UPointLightComponent>(Subject.Actor);
    Subject.Actor->AddInstanceComponent(Light);
    Light->SetMobility(EComponentMobility::Movable);
    Light->SetCastShadows(false);
    Light->SetLightColor(FLinearColor(1.0f, 0.008f, 0.005f));
    Light->SetAttenuationRadius(28.0f);
    Light->SetSourceRadius(3.5f);
    Light->RegisterComponent();
    auto* Source = Subject.Actor->GetSkeletalMeshComponent();
    auto* Skin = NewObject<USkeletalMeshComponent>(Subject.Actor);
    Subject.Actor->AddInstanceComponent(Skin);
    Skin->SetupAttachment(Source);
    Skin->SetSkeletalMesh(Source->GetSkeletalMeshAsset());
    Skin->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Skin->SetCastShadow(false);
    Skin->SetGenerateOverlapEvents(false);
    Skin->SetLeaderPoseComponent(Source);
    auto* Material = UMaterialInstanceDynamic::Create(InjuryOverlay, Skin);
    for (int32 Slot = 0; Slot < Skin->GetNumMaterials(); ++Slot) { Skin->SetMaterial(Slot, Material); }
    Skin->RegisterComponent();
    return {Light, Skin, Material};
}

void APhysiologyLabGameMode::UpdateGlows()
{
    for (int32 Index = 0; Index < 2; ++Index)
    {
        auto& Subject = Subjects[Index];
        if (Monitor.Restricted())
        {
            for (auto& H : Subject.Highlights) { H.Glow->SetVisibility(false); H.Skin->SetVisibility(false); }
            continue;
        }
        if (!Subject.bContact) { continue; }
        const auto State = Subject.Body->GetBodyState();
        for (int32 Site = 0; Site < State.Injuries.Num() && Subject.LocalCase.Injuries.IsValidIndex(Site); ++Site)
        {
            if (!Subject.Highlights.IsValidIndex(Site))
            {
                Subject.Highlights.Add(MakeHighlight(Subject));
            }
            const auto& Record = State.Injuries[Site];
            auto& Highlight = Subject.Highlights[Site];
            auto* Glow = Highlight.Glow;
            Glow->SetVisibility(Record.HealingFraction < 1.0);
            Highlight.Skin->SetVisibility(Record.HealingFraction < 1.0);
            if (Record.HealingFraction >= 1.0) { continue; }
            USkinnedMeshComponent* Leader = Subject.SeatedPose->IsVisible()
                ? static_cast<USkinnedMeshComponent*>(Subject.SeatedPose) : Subject.Actor->GetSkeletalMeshComponent();
            if (Highlight.Skin->LeaderPoseComponent.Get() != Leader)
            {
                Highlight.Skin->SetLeaderPoseComponent(Leader);
            }
            const FLabInjury& Location = Subject.LocalCase.Injuries[Site];
            const FVector Point = InjuryPoint(Index, Location);
            const FVector TowardsCamera = (Camera->GetActorLocation() - Point).GetSafeNormal();
            Glow->SetWorldLocation(Point + TowardsCamera * 13.0);
            const double Pulse = 0.8 + 0.2 * FMath::Sin(FPlatformTime::Seconds() * 3.5);
            const double Active = (0.35 + Record.Severity) * (1.0 - Record.HealingFraction);
            Glow->SetIntensity(8.0 * Pulse * Active);
            const bool bTorso = Record.Region == EHumanRegion::Chest || Record.Region == EHumanRegion::Abdomen;
            const bool bArm = Record.Region == EHumanRegion::LeftArm || Record.Region == EHumanRegion::RightArm;
            const double Radius = bTorso ? 24.0 : bArm ? 12.0 : 15.0;
            const FVector Joint = Leader->GetSocketLocation(LabSiteBone(Location));
            Glow->SetLightColor(Site==FocusSite && Selected==Index ? FLinearColor(1.f,.3f,.02f) : FLinearColor(1.f,.008f,.005f));
            FVector Axis = (Point - Joint).GetClampedToMaxSize(16.) * 0.52;
            if (Axis.SizeSquared() < 1.0) { Axis = FVector::UpVector * 1.5; }
            auto* Material = Highlight.Material;
            Material->SetVectorParameterValue(TEXT("SegmentStart"), FLinearColor(Point - Axis));
            Material->SetVectorParameterValue(TEXT("SegmentEnd"), FLinearColor(Point + Axis));
            Material->SetScalarParameterValue(TEXT("Radius"), Radius);
            Material->SetScalarParameterValue(TEXT("Strength"), FMath::Min(0.95, (0.63 + 0.30 * Pulse) * Active));
            Material->SetVectorParameterValue(TEXT("Emission"), FLinearColor(2.8f + Pulse, 0.004f, 0.002f));
        }
    }
}

void APhysiologyLabGameMode::Contact(FSubject& Subject, FName Bone, double Speed)
{
    if (Subject.bContact) { return; }
    Subject.bContact = true;
    Subject.ContactTime = SceneSeconds;
    Subject.HitBone = Bone;
    Subject.ContactSpeed = Speed;
    StartLabCase(*Subject.Body, Subject.LocalCase);
    const int32 Patient = &Subject == &Subjects[0] ? 0 : 1;
    // The scenario initializes the patient's clinical clock here. Start a new
    // segment and acquire the first fitted instrument readings after onset.
    SampleMonitor(Patient, true, false, true);
    Monitor.Mark(Patient, CaseIndex == 1 ? TEXT("Exposure") : TEXT("Incident"));
    TrialEvent(Patient,CaseIndex==1 ? TEXT("Exposure history ends / observation begins") : TEXT("Incident"));
    UE_LOG(LogTemp, Display, TEXT("Incident %d | %s | contact %.3f s | %s | %.2f m/s | %d findings"),
        CaseIndex, *Subject.Actor->GetName(), SceneSeconds, *Bone.ToString(), Speed, Subject.LocalCase.Injuries.Num());
}

void APhysiologyLabGameMode::BodyHit(UPrimitiveComponent* HitComponent, AActor* OtherActor,
    UPrimitiveComponent* OtherComp, FVector NormalImpulse, const FHitResult& Hit)
{
    if (!bRunning || (CaseIndex!=0 && OtherActor!=Ground)) {return;}
    for (FSubject& Subject : Subjects)
    {
        if (HitComponent != Subject.Actor->GetSkeletalMeshComponent() || !Subject.bReleased) { continue; }
        if (CaseIndex==0)
        {
            if (OtherActor==Ground || OtherComp==Subject.Pad)
            {
                RecordFallHit(&Subject==&Subjects[0]?0:1,Hit.MyBoneName.IsNone()?Hit.BoneName:Hit.MyBoneName,
                    Hit.ImpactPoint,NormalImpulse,OtherComp!=Subject.Pad);
            }
            continue;
        }
        // UE impulses use centimetres. Record the largest solver contact, not a tissue force.
        Subject.MaxImpulse = FMath::Max(Subject.MaxImpulse, NormalImpulse.Size() * 0.01);
        if (!Subject.bContact)
        {
            Contact(Subject, Hit.MyBoneName.IsNone() ? Hit.BoneName : Hit.MyBoneName, Impact.Speed);
        }
    }
}

void APhysiologyLabGameMode::Release(FSubject& Subject, FVector Velocity, FVector Spin)
{
    USkeletalMeshComponent* Mesh = Subject.Actor->GetSkeletalMeshComponent();
    Mesh->SetCollisionProfileName(TEXT("Ragdoll"));
    Mesh->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
    Mesh->SetAllBodiesNotifyRigidBodyCollision(true);
    Mesh->SetAllBodiesSimulatePhysics(true);
    Mesh->SetSimulatePhysics(true);
    Mesh->SetAllBodiesPhysicsBlendWeight(1.0f);
    const FVector Pivot = Mesh->GetSocketLocation(TEXT("pelvis"));
    const FVector Omega = Spin * (UE_PI / 180.0);
    for (FBodyInstance* Body : Mesh->Bodies)
    {
        if (!Body || !Body->IsInstanceSimulatingPhysics()) { continue; }
        // Start from a coherent whole-body rotation, including each segment's tangential speed.
        Body->SetLinearVelocity(Velocity + FVector::CrossProduct(Omega, Body->GetCOMPosition() - Pivot), false);
        Body->SetAngularVelocityInRadians(Omega, false);
    }
    Mesh->WakeAllRigidBodies();
    Subject.bReleased = true;
    if (CaseIndex==0)
    {
        auto& F=Trial.Tracks[&Subject==&Subjects[0]?0:1].Fall;
        F.LaunchMps=Velocity*.01;
        F.SpinDeg=Spin;
        F.ReleaseTime=SceneSeconds;
    }
}

void APhysiologyLabGameMode::SetClip(USkeletalMeshComponent& Mesh, UAnimSequence* Clip, bool bLoop)
{
    if (!Clip) { return; }
    Mesh.PlayAnimation(Clip, bLoop);
    Mesh.SetPosition(0.0f, false);
}

void APhysiologyLabGameMode::PoseScene(FSubject& Subject)
{
    USkeletalMeshComponent* Mesh = Subject.Actor->GetSkeletalMeshComponent();
    const FVector Base = Subject.Origin;
    const double T = SceneSeconds;
    if (CaseIndex == 0)
    {
        constexpr double EdgeTime = 0.84;
        const double Height = Settings.Height * 100.0;
        if (!Subject.bReleased && !Subject.bContact)
        {
            const double Forward = 85.0 - 125.0 * FMath::Min(T, EdgeTime);
            Mesh->SetWorldLocation(Base + FVector(Forward, 0, Height), false, nullptr, ETeleportType::TeleportPhysics);
            if (T <= 0.001) { SetClip(*Mesh, Walk); Mesh->SetPlayRate(0.0f); }
            else { Mesh->SetPlayRate(1.0f); }
            if (T >= EdgeTime)
            {
                SetClip(*Mesh, Falling);
                const double SpinRate = 84.0 / FMath::Sqrt(2.0 * (Settings.Height + 0.68) / 9.81);
                FVector Spin(0, -12, 0);
                if (Settings.Landing == ELabLanding::LeftSide) { Spin = FVector(-SpinRate, -8, 0); }
                if (Settings.Landing == ELabLanding::Back) { Spin = FVector(0, SpinRate, 0); }
                Release(Subject, FVector(-125, 0, 0), Spin);
            }
        }
        // The skeletal solver can suppress callbacks on sleeping contacts. Keep a bounded backup.
        if (Subject.bReleased && !Subject.bContact && T >= EdgeTime + Impact.FlightSeconds + 0.55)
        {
            Trial.Tracks[&Subject==&Subjects[0]?0:1].Fall.bFallback=true;
            Contact(Subject, NAME_None, Impact.Speed);
            TrialEvent(&Subject==&Subjects[0]?0:1,TEXT("Missing contact / timeout fallback"),true);
        }
        return;
    }
    if (CaseIndex >= 2 && CaseIndex <= 8)
    {
        const bool bPedestrian = CaseIndex == 8;
        const bool bCar = CaseIndex <= 5;
        const double Speed = Impact.Speed * 100.0;
        const double ContactAt = 0.35 + 540.0 / Speed;
        const double Travel = FMath::Clamp((T - 0.35) * Speed, 0.0, 540.0);
        const double Since = FMath::Max(0.0, T - ContactAt);
        const double Stop = FMath::Min(Since, 0.12);
        const double CarX = 540.0 - Travel - Speed * (Stop - Stop * Stop / 0.24);
        Subject.Apparatus->SetActorLocation(Base + FVector(CarX + (bPedestrian ? 155.0 : 0.0), 0, 0));
        if (bCar)
        {
            Mesh->SetWorldLocation(Base + FVector(CarX, 0, 0));
            PoseRider(Subject, Since);
            if (T >= ContactAt && !Subject.bContact) { Contact(Subject, NAME_None, Impact.Speed); }
            return;
        }
        if (!Subject.bReleased)
        {
            Mesh->SetWorldLocation(Base + FVector(bPedestrian ? 0.0 : CarX, 0, 0));
            if (!bPedestrian) { PoseRider(Subject, 0.0); }
            if (T >= ContactAt)
            {
                Contact(Subject, NAME_None, Impact.Speed);
                Subject.SeatedPose->SetVisibility(false);
                Mesh->SetVisibility(true);
                const double TravelSpeed = Speed * (bPedestrian ? 0.45 : 0.42);
                Release(Subject, FVector(-TravelSpeed, 0, bPedestrian ? 130 : 35),
                    FVector(25, bPedestrian ? 85 : -115, 12));
            }
        }
        return;
    }
    if (CaseIndex == 1)
    {
        // The exposure history is compressed into the lead-in. Subsequent time uses the clinical clock.
        const double Sway = bStarted ? FMath::Sin(T * 21.0) * 1.3 : 0.0;
        Mesh->SetWorldRotation(FRotator(0, 90 + Sway, 0));
        if (T >= 2.0 && !Subject.bContact) { Contact(Subject, NAME_None, 0.0); }
        return;
    }
    if (!Subject.bContact)
    {
        const double Progress = FMath::Clamp(T / 1.2, 0.0, 1.0);
        Mesh->SetWorldLocation(Base + FVector(75.0 * (1.0 - Progress), 0, 0));
        if (T == 0.0) { SetClip(*Mesh, Walk); Mesh->SetPlayRate(0.0f); }
        else { Mesh->SetPlayRate(0.6f); }
        if (Progress >= 1.0)
        {
            Contact(Subject, NAME_None, 0.0);
            SetClip(*Mesh, Landing, false);
        }
    }
    else if (T - Subject.ContactTime >= 0.8 && !Mesh->IsPlaying())
    {
        SetClip(*Mesh, Idle);
    }
}

FVector APhysiologyLabGameMode::InjuryPoint(int32 Index, const FLabInjury& Injury) const
{
    const auto* Mesh = Subjects[Index].Actor->GetSkeletalMeshComponent();
    const FName Bone = LabSiteBone(Injury);
    if (!Injury.EvidenceBone.IsNone()) { return Mesh->GetSocketTransform(Bone).TransformPosition(Injury.LocalOffset); }
    if (Subjects[Index].SeatedPose->IsVisible())
    {
        return Subjects[Index].SeatedPose->GetBoneLocationByName(Bone, EBoneSpaces::WorldSpace);
    }
    const FVector Start = Mesh->GetSocketLocation(Bone);
    const FString Site(Injury.Site);
    if (Site.Contains(TEXT("knee")) || Site.Contains(TEXT("wrist"))) { return Start; }
    FName End;
    if (Bone == TEXT("calf_l")) { End = TEXT("foot_l"); }
    if (Bone == TEXT("calf_r")) { End = TEXT("foot_r"); }
    if (Bone == TEXT("thigh_l")) { End = TEXT("calf_l"); }
    if (Bone == TEXT("thigh_r")) { End = TEXT("calf_r"); }
    if (Bone == TEXT("lowerarm_l")) { End = TEXT("hand_l"); }
    if (Bone == TEXT("lowerarm_r")) { End = TEXT("hand_r"); }
    if (Bone == TEXT("upperarm_l")) { End = TEXT("lowerarm_l"); }
    return End.IsNone() ? Start : (Start + Mesh->GetSocketLocation(End)) * 0.5;
}

void APhysiologyLabGameMode::Select(int32 Index, bool bBoth)
{
    if (Index!=Selected) {FocusSite=INDEX_NONE;}
    Selected = Index;
    bWide = bBoth;
    Zoom = 1.0;
    Pan = FVector::ZeroVector;
    if (Readout) { Readout->ScrollToStart(); }
    AimCamera(true);
}

void APhysiologyLabGameMode::AimCamera(bool bSnap)
{
    if (!Camera || !Subjects[1].Actor) { return; }
    const FSubject& Subject = Subjects[Selected];
    const auto Pelvis = [](const FSubject& Person)
    {
        return Person.Actor->GetSkeletalMeshComponent()->GetSocketLocation(TEXT("pelvis"));
    };
    FVector Target = Pelvis(Subject);
    if (bWide) { Target = (Pelvis(Subjects[0]) + Pelvis(Subjects[1])) * 0.5; }
    double Span = bWide ? 735.0 : 325.0;
    if (CaseIndex == 0 && !Subject.bContact)
    {
        Target.Z = 86.0 + Settings.Height * 44.0;
        Target.X = 0;
        Span = FMath::Max(Span, 150.0 + Settings.Height * 100.0);
    }
    else if (CaseIndex >= 2 && CaseIndex <= 8 && !Subject.bContact)
    {
        Target.X = 240;
        Target.Z = 100;
        Span = FMath::Max(Span, 880.0);
    }
    else if (Subject.bContact)
    {
        Target.Z = FMath::Max(Target.Z, 29.0);
        if (bResponding) { Target.Z += 28; }
    }
    if (bSnap) { Focus = Target; }
    else { Focus = FMath::VInterpTo(Focus, Target, FApp::GetDeltaTime(), 7.5f); }
    const double Usable = FMath::Max(280.0, ViewSize.X - PanelWidth);
    const double Height = FMath::Max(230.0, ViewSize.Y - 180.0);
    const double Aspect = ViewSize.X / FMath::Max(1.0, ViewSize.Y);
    double Distance = Span * FMath::Max(ViewSize.X / Usable, 0.84 * ViewSize.X / Height) * Zoom;
    if (CaseIndex == 0 && !Subject.bContact)
    {
        Distance = FMath::Max(Distance, (Settings.Height * 100.0 + 275.0) * ViewSize.X / Height * Zoom);
    }
    const double LookDown = Pitch + (Subject.bReleased && Subject.bContact ? 20.0 : 0.0);
    const FRotator View(-FMath::Clamp(LookDown, -8.0, 83.0), Yaw, 0);
    UCameraComponent* Lens = Camera->GetCameraComponent();
    Lens->SetFieldOfView(53.13f);
    Lens->SetAspectRatio(Aspect);
    Lens->bOverrideAspectRatioAxisConstraint = true;
    Lens->AspectRatioAxisConstraint = AspectRatio_MaintainXFOV;
    const FVector Right = View.RotateVector(FVector::RightVector);
    const FVector Center = Focus + Pan + Right * (0.5 * PanelWidth * Distance / ViewSize.X);
    Camera->SetActorLocationAndRotation(Center - View.Vector() * Distance, View);
}
