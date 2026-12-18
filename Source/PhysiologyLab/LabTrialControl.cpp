#include "PhysiologyLabGameMode.h"

#include "HumanPhysiologyComponent.h"
#include "UnrealClient.h"
#include "Engine/World.h"
#include "GameFramework/WorldSettings.h"
#include "Widgets/Layout/SScrollBox.h"

bool APhysiologyLabGameMode::BeginTrial()
{
    TrialSettings = Settings;
    AuditStart = Monitor.Audit.Num();
    if (!Trial.Start(CaseIndex,Scenario,Monitor.GetAccess(),TrialMinutes))
    {
        ShowReview(false);
        return false;
    }
    Trial.Environment = SettingText();
    Trial.Tracks[0].Name=PatientName(0);
    if (Guided())
    {
        Trial.Tracks[1].Name=TEXT("Quinn B");
        Trial.Reference=CoreCase;
        if (CoreCase==0)
        {
            // Chaos caps its own delta on a hitch. Keep the trial timeout on the same clock.
            auto& MaxFrame=GetWorld()->GetWorldSettings()->MaxUndilatedFrameTime;
            SavedMaxFrameTime=MaxFrame;
            MaxFrame=MaxFrame>0 ? FMath::Min(MaxFrame,1.f/60.f) : 1.f/60.f;
        }
        Trial.Objective=CoreCase==0?TEXT("Compare the first contact, peak impulse and surface travel of both falls.") :
            CoreCase==1?TEXT("Compare external loss and rate after a simulated first aid response in lane B.") :
            TEXT("Compare temperature after a simulated first aid response in lane B. Both start after the same exposure.");
        if (CoreCase>0) { Trial.Environment+=TEXT(" / A untreated / B ")+Choice(CoreCase); }
    }
    if (CaseIndex==0)
    {
        Trial.Tracks[0].Name=PatientName(0);
        Trial.Environment+=FString::Printf(TEXT(" / %s / %s / A %s / B %s"),
            Settings.bPhysics?TEXT("Physics"):TEXT("Authored case"),LabFall::Request(Settings.Landing),
            *LabFall::Surface(Settings,0).Label(),*LabFall::Surface(Settings,1).Label());
        for (int32 I=0; I<2; ++I)
        {
            auto& F=Trial.Tracks[I].Fall;
            F.Height=Settings.Height;
            F.Requested=Settings.Landing;
            F.Pad=LabFall::Surface(Settings,I);
            F.bPhysics=Settings.bPhysics;
            if (!F.bPhysics)
            {
                F.Assigned=LabFall::KindName(Settings.AuthoredKind);
                if (Settings.AuthoredKind)
                {
                    F.Assigned+=TEXT(" / ");
                    F.Assigned+=LabFall::Site(EHumanRegion(Settings.AuthoredSite));
                }
            }
        }
    }
    if (Monitor.IsInstructor() && !Monitor.Restricted()) { Trial.Overrides.Add(TEXT("Instructor reveal active at start")); }
    for (int32 I=0; I<2; ++I)
    {
        auto& Track=Trial.Tracks[I];
        Track.Snapshot(*Subjects[I].Body);
        LastKit[I]=LabTrial::Equipment(Monitor,I);
        Track.Setup = Monitor.IsInstructor() && !Monitor.Restricted() ? TEXT("Observations suspended") : LastKit[I];
        SampleMonitor(I,true,false,true);
    }
    TrialEvent(-1,FString::Printf(TEXT("Started / automatic response %s / clock %.0fx / delay %.0f s"),
        bAutoMedic?TEXT("on"):TEXT("off"),ClinicalRate,ResponseDelay));
    return true;
}

bool APhysiologyLabGameMode::ResetTrial()
{
    if (Trial.Active()) { CloseTrial(LabTrial::EStatus::Interrupted,TEXT("Reset, replay or settings changed before the endpoint.")); }
    if (NeedsSave())
    {
        Settings=TrialSettings;
        ShowReview(Branch.Closed() && !Branch.bSaved);
        return false;
    }
    FirstDispatch=nullptr;
    Trial = LabTrial::FRun();
    Branch = LabTrial::FRun();
    bViewBranch=bDebrief=false;
    Elapsed[0]=Elapsed[1]=0;
    ReviewText.Reset();
    return true;
}

void APhysiologyLabGameMode::TrialEvent(int32 Patient, const FString& Text, bool bPrivate)
{
    if (Trial.Active())
    {
        Trial.Note(Patient,Subjects[Patient<0 ? 1 : Patient].Body->GetBodyState().SimulatedSeconds,Text,bPrivate);
    }
}

void APhysiologyLabGameMode::TrialStep(int32 Index, double Seconds)
{
    // The observation clock keeps running if a patient's model reaches its terminal state.
    const double Step=LabTrial::ClipStep(Seconds,Trial.Minutes,Elapsed[Index]);
    if (Step<=0) { return; }
    Elapsed[Index]+=Step;
    Subjects[Index].Body->AdvanceSimulation(Step);
    SampleMonitor(Index,false);
}

void APhysiologyLabGameMode::CheckEndpoint()
{
    using namespace LabTrial;
    if (!Trial.Active()) { return; }
    if (Trial.bOverflow) { CloseTrial(EStatus::Failed,TEXT("Capacity")); }
    else if (Trial.Minutes && FMath::Min(Elapsed[0],Elapsed[1])>=Trial.Minutes*60.0)
    {
        if (Trial.Reference==0)
        {
            for (const auto& Track:Trial.Tracks)
            {
                if (Track.Fall.bFallback || Track.Fall.Hits.IsEmpty())
                {
                    CloseTrial(EStatus::Failed,TEXT("Missing measured contact. Repeat the fall before comparing surfaces."));
                    return;
                }
            }
        }
        CloseTrial(EStatus::Completed,bResponding ? TEXT("Observation ended before care finished.") : TEXT("Observation window reached."));
    }
}

void APhysiologyLabGameMode::CloseTrial(LabTrial::EStatus Status, const FString& Reason)
{
    if (!Trial.Active()) { return; }
    Run(false);
    if (Trial.Reference==0) {GetWorld()->GetWorldSettings()->MaxUndilatedFrameTime=SavedMaxFrameTime;}
    for (int32 I=0; I<2; ++I)
    {
        const auto& S=Subjects[I];
        SampleMonitor(I);
        auto& Track=Trial.Tracks[I];
        Track.bOnset=S.bContact;
        Track.Finish(*S.Body);
        Track.ActualSites=S.LocalCase.Injuries;
        if (!S.bContact) { continue; }
        Track.Contact=CaseIndex==0 ? (S.HitBone.IsNone() ? FString(TEXT("Unresolved / possible fallback"))
            : TEXT("Solver bone ")+S.HitBone.ToString()) : CaseIndex==1 ? TEXT("Compressed exposure")
            : CaseIndex<=8 ? TEXT("Authored road contact") : TEXT("Authored case onset");
        Track.SceneTime=S.ContactTime;
        Track.Impulse=S.MaxImpulse;
        Track.Speed=S.ContactSpeed;
    }
    for (int32 I=AuditStart; I<Monitor.Audit.Num(); ++I) { Trial.Overrides.Add(Monitor.Audit[I]); }
    bResponding=false;
    Trial.Close(Status,Reason);
    Trial.Save();
    ShowReview(false);
    UE_LOG(LogTemp,Display,TEXT("Trial %s | %s | saved %d"),*Trial.Id,LabTrial::StatusName(Trial.Status),Trial.bSaved);
}

void APhysiologyLabGameMode::ShowReview(bool bBranch)
{
    bViewBranch=bBranch && Branch.Closed() && !Monitor.Restricted();
    bConfirmLeave=bFinishRequested=false;
    bDebrief=true;
    if (ReviewScroll) {ReviewScroll->ScrollToStart();}
    ReviewText=Reviewed().Review(Monitor.Restricted());
}

void APhysiologyLabGameMode::BranchTrial()
{
    if (Monitor.Restricted() || !FirstDispatch || NeedsSave()) { return; }
    Branch=LabTrial::FRun();
    LabTrial::CompareDelay(Trial,*FirstDispatch,OtherDelay,Branch);
    if (Branch.Closed()) { ShowReview(true); }
}

void APhysiologyLabGameMode::TrialSmoke()
{
#if WITH_DEV_AUTOMATION_TESTS
    static int32 Frame=0;
    ++Frame;
    auto Shot=[](const TCHAR* Name){ FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir()/Name,true,false); };
    if (Frame==32) { Shot(TEXT("TrialReady.png")); }
    if (Frame==40) { TrialMinutes=60; LoadCase(8); Run(true); }
    if (Frame==185 && CanTreat())
    {
        SampleMonitor(1,true,true);
        StepTime(600);
        Dispatch(ELabCareStage::Surgery);
    }
    if (Frame==350) { StepTime(86400); }
    if (Frame==368) { Shot(TEXT("TrialDebrief.png")); }
    if (Frame==380) { BranchTrial(); }
    if (Frame==403) { Shot(TEXT("TrialBranch.png")); }
    if (Frame==415) { TrialMinutes=0; LoadCase(0); Run(true); }
    if (Frame==560 && CanTreat()) { CloseTrial(LabTrial::EStatus::Completed,TEXT("Manual handoff.")); }
    if (Frame==581) { Shot(TEXT("TrialFall.png")); }
    if (Frame==587) { Replay(); }
    if (Frame==598) { LoadCase(1); Run(true); }
    if (Frame==610) { CloseTrial(LabTrial::EStatus::Stopped,TEXT("Stopped by operator.")); }
    if (Frame==621)
    {
        // A destination collision exercises the same UI as a read-only output directory.
        LoadCase(2);
        Run(true);
        Trial.Folder=LabTrial::Root()/TEXT("RetryTest");
        IFileManager::Get().MakeDirectory(*Trial.Bundle(Trial.Learner()),true);
        CloseTrial(LabTrial::EStatus::Stopped,TEXT("Save retry check"));
    }
    if (Frame==637) { Shot(TEXT("TrialWriteError.png")); }
    if (Frame==645) { Trial.Folder=LabTrial::Root(); Trial.Save(); }
    if (Frame==658) { Shot(TEXT("TrialRetry.png")); }
    if (Frame==668) { FPlatformMisc::RequestExit(false); }
#endif
}
