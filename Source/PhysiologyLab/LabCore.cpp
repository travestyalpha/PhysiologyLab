#include "PhysiologyLabGameMode.h"
#include "HumanPhysiologyComponent.h"
#include "Engine/World.h"
#include "InputKeyEventArgs.h"
#include "Framework/Application/SlateApplication.h"
#include "Widgets/Layout/SScrollBox.h"

namespace
{
    const int32 Minutes[]={10,10,60};
    const double Delays[]={0.,120.,300.};
}

bool ALabPlayerController::InputKey(const FInputKeyEventArgs& Params)
{
    if (Params.Event==IE_Pressed && GetWorld())
    {
        auto* Lab=GetWorld()->GetAuthGameMode<APhysiologyLabGameMode>();
        if (Lab && Lab->CoreKey(Params.Key)) {return true;}
    }
    return Super::InputKey(Params);
}

FString APhysiologyLabGameMode::Choice(int32 Index) const
{
    if (Index<0 || Index>2) {return FString();}
    const int32 V=Options[Index];
    if (!Index)
    {
        const TCHAR* Pads[]={TEXT("30 cm mat"),TEXT("10 cm mat"),TEXT("Concrete")};
        return Pads[V];
    }
    const TCHAR* Times[]={TEXT("First aid on arrival"),TEXT("First aid after 2 min"),TEXT("First aid after 5 min")};
    return Times[V];
}

void APhysiologyLabGameMode::ChangeOption(int32 Index)
{
    if (bLibrary && Index>=0 && Index<3) {Options[Index]=(Options[Index]+1)%3;}
}

void APhysiologyLabGameMode::StartCore(int32 Index)
{
    if (Index<0 || Index>2 || Monitor.GetAccess()!=LabMonitor::EAccess::Sandbox || Trial.Active() || NeedsSave()) {return;}
    if (ReviewScroll) {ReviewScroll->ScrollToStart();}
    CoreCase=Index;
    bLibrary=bSlow=bShowStats=bConfirmLeave=bFinishRequested=false;
    bShowMonitor=bShowPins=true;
    bShowRecords=!bFocusMode;
    bShowSurface=false;
    TrialMinutes=Minutes[Index];
    Settings={};
    Settings.bTwin=true;
    const int32 Value=Options[Index];
    if (!Index)
    {
        Settings.LaneA=1;
        Settings.Surface=Value==2?ELabSurface::Concrete:ELabSurface::CrashMat;
        Settings.MatCm=Value==0?30:10;
    }
    bAutoMedic=Index!=0;
    ResponseDelay=Index?Delays[Value]:0.;
    ClinicalRate=60.;
    Yaw=-24;
    Pitch=13;
    LoadCase(Index==1?14:Index==2?1:0);
    SetupTrends(Index);
    Select(1,true);
    Run(true);
}

void APhysiologyLabGameMode::ToLibrary()
{
    if (Monitor.GetAccess()!=LabMonitor::EAccess::Sandbox || NeedsSave()) {return;}
    if (Trial.Active() && !bConfirmLeave)
    {
        Run(false);
        bConfirmLeave=true;
        return;
    }
    if (Trial.Active()) { CloseTrial(LabTrial::EStatus::Stopped,TEXT("Returned to reference cases before the endpoint.")); }
    if (NeedsSave()) {return;}
    bLibrary=true;
    CoreCase=INDEX_NONE;
    bDebrief=bConfirmLeave=bFinishRequested=false;
    Run(false);
}

void APhysiologyLabGameMode::Sandbox()
{
    if (!bLibrary || NeedsSave()) {return;}
    CoreCase=INDEX_NONE;
    bLibrary=bAutoMedic=bSlow=bShowSurface=bShowStats=false;
    bShowMonitor=bShowRecords=bShowPins=true;
    TrialMinutes=0;
    Settings={};
    ResponseDelay=0.;
    ClinicalRate=1.;
    LoadCase(0);
    SetupTrends(INDEX_NONE);
    Select(1);
}

void APhysiologyLabGameMode::OpenHistory()
{
    const auto Path=LabTrial::History(LabTrial::Root(),Monitor.GetAccess());
    if (!Path.IsEmpty()) {FPlatformProcess::LaunchFileInDefaultExternalApplication(*Path);}
    else {Monitor.Notice=TEXT("Cannot write the saved list. Check free space and permissions.");}
}

void APhysiologyLabGameMode::FinishCore()
{
    if (!Guided() || !Trial.Active() || bConfirmLeave) {return;}
    if (!CanTreat() || (bAutoMedic && !bAutoSent))
    {
        bFinishRequested=true;
        Run(true);
        return;
    }
    bFinishRequested=false;
    StepTime(TrialMinutes*60.);
}

FString APhysiologyLabGameMode::CoreStatus() const
{
    if (bConfirmLeave) {return TEXT("End this trial early? Press Esc again to save as stopped, or Space to resume.");}
    if (bFinishRequested) {return TEXT("Finishing the animation before advancing both clocks and exporting.");}
    if (!bRunning) {return TEXT("Paused   /   Space resumes   /   F finishes the observation");}
    if (!Subjects[1].bContact) {return CoreCase==0?TEXT("Watch the first contact on each surface."):TEXT("Watch for the start of the observation.");}
    if (bResponding) {return TEXT("First aid in progress on B. A continues without care.");}
    if (!CanTreat()) {return TEXT("Recording onset and the initial response.");}
    return FString::Printf(TEXT("Observing at 60×    /    %.1f of %d min    /    F saves the completed comparison"),
        FMath::Min(Elapsed[0],Elapsed[1])/60.,TrialMinutes);
}

bool APhysiologyLabGameMode::CoreKey(FKey Key)
{
    if (Monitor.GetAccess()!=LabMonitor::EAccess::Sandbox || bProfiling) {return false;}
    if (bLibrary)
    {
        if (Key==EKeys::One || Key==EKeys::Two || Key==EKeys::Three)
        { StartCore(Key==EKeys::One?0:Key==EKeys::Two?1:2); return true; }
        if (Key==EKeys::Q || Key==EKeys::W || Key==EKeys::E)
        { ChangeOption(Key==EKeys::Q?0:Key==EKeys::W?1:2); return true; }
        if (Key==EKeys::S) {Sandbox(); return true;}
        if (Key==EKeys::H) {OpenHistory(); return true;}
        if (Key==EKeys::X) {bFocusMode=!bFocusMode; return true;}
        return false;
    }
    if (bDebrief)
    {
        if (Key==EKeys::O && Reviewed().bSaved)
        {FPlatformProcess::LaunchFileInDefaultExternalApplication(*(Reviewed().Bundle(false)/TEXT("report.html")));return true;}
        if (Key==EKeys::T && NeedsSave()) {Reviewed().Save(); return true;}
        if (Key==EKeys::R && Guided() && !NeedsSave()) {StartCore(CoreCase); return true;}
        if (Key==EKeys::Escape && !NeedsSave()) {ToLibrary(); return true;}
        if (Key==EKeys::PageDown || Key==EKeys::PageUp)
        {
            if (ReviewScroll) {ReviewScroll->SetScrollOffset(FMath::Max(0.f,ReviewScroll->GetScrollOffset()+(Key==EKeys::PageDown?200.f:-200.f)));}
            return true;
        }
        return false;
    }
    if (!Guided()) {return false;}
    if (Key==EKeys::Escape) {ToLibrary();return true;}
    if (Key==EKeys::SpaceBar) {bConfirmLeave=false; Run(!bRunning);return true;}
    if (Key==EKeys::F) {FinishCore();return true;}
    if (Key==EKeys::X) {bFocusMode=!bFocusMode;bShowRecords=!bFocusMode;bShowMonitor=true;return true;}
    if (Key==EKeys::M) {bShowMonitor=!bShowMonitor; return true;}
    if (Key==EKeys::A || Key==EKeys::B || Key==EKeys::V) { Select(Key==EKeys::A?0:1,Key==EKeys::V); return true;}
    if (Key==EKeys::Left || Key==EKeys::Right) {Yaw+=Key==EKeys::Left?-15:15;return true;}
    if (Key==EKeys::Up || Key==EKeys::Down) {Pitch=FMath::Clamp(Pitch+(Key==EKeys::Up?8.:-8.),-10.,78.);return true;}
    return false;
}
