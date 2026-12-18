#pragma once

#include "LabMonitor.h"
#include "LabFall.h"
#include "PhysiologyLabCases.h"

// One recorder per run. Sample independently of the monitor's rolling display window.
// A branch owns two fresh tracks and cannot append to its parent.
namespace LabTrial
{
    enum class EStatus : uint8 { Ready, Recording, Completed, Stopped, Interrupted, Failed };
    const TCHAR* StatusName(EStatus Status);
    const TCHAR* Team(ELabCareStage Stage);
    FString Root();
    FString History(const FString& Directory, LabMonitor::EAccess Role);
    FString Equipment(const LabMonitor::FMonitor& Monitor, int32 Patient);
    FString Endpoint(int32 Minutes);
    double ClipStep(double Requested, int32 Minutes, double SinceOnset);

    struct FEvent
    {
        int32 Patient;
        double Seconds;
        FString Action;
        bool bPrivate;
    };

    struct FDeposit
    {
        int32 SiteId;
        FVector Point;
        double Litres;
        double FirstS;
        double LastS;
    };

    struct FSurfaceLoss
    {
        TMap<int32,double> Accounted;
        TArray<FDeposit> Cells;
        double Reached = 0;
        void Update(const FHumanInjuryRecord& Site, double Seconds, FVector GroundPoint, bool bClear);
    };

    struct FTrack
    {
        FString Name;
        FHumanProfile Profile;
        LabFall::FHistory Fall;
        FSurfaceLoss Surface;
        TArray<FLabInjury> ActualSites;
        FHumanBodyState Initial, Final;
        TArray<FHumanClinicalEvent> Care;
        TArray<LabMonitor::FPoint> Samples;
        FString Setup, Contact = TEXT("Awaiting incident");
        double SceneTime = 0, Impulse = 0, Speed = 0;
        double Stress = 0, Exertion = 1.3;
        bool bOnset = false;
        void Snapshot(const UHumanPhysiologyComponent& Body);
        void Finish(const UHumanPhysiologyComponent& Body);
    };

    struct FRun
    {
        EStatus Status = EStatus::Ready;
        LabMonitor::EAccess Role = LabMonitor::EAccess::Sandbox;
        FString Id, Parent, StartUTC, EndUTC, Reason, Objective, Plan, Environment;
        FString Folder, Journal, SaveError;
        FLabCase Scenario = {};
        int32 CaseIndex = 0, Minutes = 0, Reference = INDEX_NONE;
        int32 Seed = 0; // The authored model makes no random draws. Chaos runs separately.
        double Delay = 0, Alternative = 0, Cut = 0;
        bool bBranch = false, bSaved = false, bOverflow = false, bAbandoned = false;
        ELabCareStage Stage = ELabCareStage::FirstAid;
        FTrack Tracks[2];
        TArray<FEvent> Events;
        TArray<FString> Overrides;
        TOptional<FHumanBodyState> DispatchState;

        bool Active() const { return Status == EStatus::Recording; }
        bool Closed() const { return Status >= EStatus::Completed; }
        bool Learner() const { return Role == LabMonitor::EAccess::Learner; }
        bool Start(int32 Case, const FLabCase& Definition, LabMonitor::EAccess Access, int32 Duration,
            const FString& Directory = Root());
        void Sample(int32 Patient, const LabMonitor::FMonitor& Monitor);
        void Note(int32 Patient, double Time, const FString& Text, bool bPrivate = false);
        void Close(EStatus Outcome, const FString& Why);
        bool Save();
        FString Bundle(bool bLearner) const;
        FString Review(bool bLearner) const;
        void Export(bool bLearner, FString& Json, FString& Csv, FString& Html) const;
    };

    // Only the first pre-dispatch state is used. Each arm uses the same integration boundaries.
    bool CompareDelay(const FRun& Parent, UHumanPhysiologyComponent& Snapshot, double OtherDelay,
        FRun& Out, const FString& Directory = Root());
    int32 Recover(const FString& Directory, LabMonitor::EAccess Role);
}
