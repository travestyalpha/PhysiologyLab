#include "LabTrial.h"

#include "HumanPhysiologyComponent.h"
#include "HAL/FileManager.h"
#include "HAL/PlatformFileManager.h"
#include "Misc/FileHelper.h"

namespace LabTrial
{
    const TCHAR* StatusName(EStatus Status)
    {
        static const TCHAR* Names[] = {TEXT("Ready"),TEXT("Recording"),TEXT("Completed"),
            TEXT("Stopped"),TEXT("Interrupted"),TEXT("Failed")};
        return Names[int32(Status)];
    }

    const TCHAR* Team(ELabCareStage Stage)
    {
        static const TCHAR* Names[] = {TEXT("First aid"),TEXT("Paramedic"),TEXT("ER trauma"),TEXT("Surgery")};
        return Names[int32(Stage)];
    }

    FString Root() { return FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()/TEXT("Trials")); }

    static FString Shelf(LabMonitor::EAccess Access)
    {
        return Access == LabMonitor::EAccess::Instructor ? TEXT("Instructor") :
            Access == LabMonitor::EAccess::Learner ? TEXT("Learner") : TEXT("Sandbox");
    }

    FString Equipment(const LabMonitor::FMonitor& M, int32 Patient)
    {
        using namespace LabMonitor;
        const TCHAR* Regions[] = {TEXT("Metro"),TEXT("Rural"),TEXT("Remote")};
        const TCHAR* Eras[] = {TEXT("Historic"),TEXT("Modern"),TEXT("Future")};
        FString Text = FString::Printf(TEXT("%s / %s / %s / %d s"), ProfileName(M.Layout.Profile),
            Regions[M.Region], Eras[M.Era], M.Interval);
        for (int32 Id : {Pulse, Temperature, Systolic, Breathing, Awareness})
        {
            if (!M.Connected(Patient,Id)) { Text += FString(TEXT(" / disconnected ")) +
                (Id==Systolic ? TEXT("cuff") : Channel(Id).Name); }
        }
        return Text;
    }

    FString Endpoint(int32 Minutes)
    {
        return Minutes ? FString::Printf(TEXT("%d min after onset"), Minutes) : TEXT("Manual handoff after onset");
    }

    double ClipStep(double Requested, int32 Minutes, double SinceOnset)
    {
        return Minutes ? FMath::Clamp(Minutes*60.0-SinceOnset,0.0,Requested) : Requested;
    }

    void FSurfaceLoss::Update(const FHumanInjuryRecord& Site,double Seconds,FVector GroundPoint,bool bClear)
    {
        if (!Site.bExternalLoss) {return;}
        double& Last=Accounted.FindOrAdd(Site.Id);
        const double Added=Site.BloodLostLitres-Last;
        if (Added<=0) {return;}
        Last=Site.BloodLostLitres;
        if (!bClear || Site.bDressed || Site.bPressure || Site.bTourniquet || GroundPoint.ContainsNaN()) {return;}
        // External volume that did not reach the floor is never deposited later.
        auto* Cell=Cells.FindByPredicate([&](const FDeposit& D){
            return D.SiteId==Site.Id && FVector::DistSquaredXY(D.Point,GroundPoint)<400.;
        });
        if (!Cell)
        {
            Cells.Add({Site.Id,GroundPoint,Added,Seconds,Seconds});
        }
        else
        {
            Cell->Litres+=Added;
            Cell->LastS=Seconds;
        }
        Reached+=Added;
    }

    void FTrack::Snapshot(const UHumanPhysiologyComponent& Body)
    {
        Profile = Body.Profile;
        Initial = Body.GetBodyState();
        Exertion = Body.ExertionMet;
        Stress = Body.AcuteStress;
    }

    void FTrack::Finish(const UHumanPhysiologyComponent& Body)
    {
        Final = Body.GetBodyState();
        Care = Body.GetTimeline();
    }

    static bool Write(const FString& File, const FString& Text)
    {
        return FFileHelper::SaveStringToFile(Text,*File,FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
    }


    FString History(const FString& Directory, LabMonitor::EAccess Role)
    {
        const FString Base=Directory/Shelf(Role);
        auto& Files=IFileManager::Get();
        TArray<FString> Folders,Rows;
        Files.FindFiles(Folders,*(Base/TEXT("*")),false,true);
        for (const FString& Id : Folders)
        {
            FGuid Key;
            TArray<FString> Fields;
            FDateTime Started;
            if (!FGuid::ParseExact(Id,EGuidFormats::Digits,Key) ||
                !FFileHelper::LoadFileToStringArray(Fields,*(Base/Id/TEXT("complete.txt"))) ||
                Fields.Num()!=5 || Fields[0]!=Id || !FDateTime::ParseIso8601(*Fields[1],Started)) { continue; }
            const int32 Case=FCString::Atoi(*Fields[2]), End=FCString::Atoi(*Fields[3]);
            if (!GetLabCases().IsValidIndex(Case) || End<int32(EStatus::Completed) || End>int32(EStatus::Failed)) { continue; }
            // Construct labels only from the case catalogue, enums and parsed timestamps.
            Rows.Add(FString::Printf(TEXT("<tr><td>%s</td><td><a href='%s/report.html'>%s%s</a></td><td>%s</td><td>%s</td></tr>"),
                *Started.ToString(TEXT("%Y-%m-%d %H:%M:%S")),*Id,GetLabCases()[Case].Name,
                Fields[4]==TEXT("1") ? TEXT(" / Delay comparison") : TEXT(""),StatusName(EStatus(End)),*Id.Left(10)));
        }
        Rows.Sort([](const FString& A,const FString& B){ return A>B; });
        FString Html=TEXT("<!doctype html><meta charset=utf-8><title>Saved trials</title><style>body{background:#f4f7fa;color:#152e40;font:16px Segoe UI,sans-serif;max-width:1050px;margin:5% auto;padding:20px}a{color:#046e67;font-weight:600}table{background:white;width:100%;border-collapse:collapse}th,td{padding:14px;text-align:left;border-bottom:1px solid #dbe7ec}th{background:#11293a;color:white}</style><h1>Saved trials · ");
        Html+=Shelf(Role)+TEXT("</h1><p>Open a case to replay recorded samples. Times are UTC. All patients are simulated.</p>");
        Html+=Rows.Num() ? TEXT("<table><tr><th>Started</th><th>Case</th><th>Endpoint status</th><th>Run</th></tr>")+FString::Join(Rows,TEXT("\n"))+TEXT("</table>")
            : FString(TEXT("<p>No saved trials for this view yet. Run a case and finish the handoff or a timed observation.</p>"));
        const FString Index=Base/TEXT("index.html");
        return Files.MakeDirectory(*Base,true) && Write(Index,Html) ? Index : FString();
    }

    bool FRun::Start(int32 Case, const FLabCase& Definition, LabMonitor::EAccess Access,
        int32 Duration, const FString& Directory)
    {
        if (Status != EStatus::Ready) { return false; }
        Id = FGuid::NewGuid().ToString(EGuidFormats::Digits);
        StartUTC = FDateTime::UtcNow().ToIso8601();
        CaseIndex = Case;
        Scenario = Definition;
        Role = Access;
        Minutes = Duration;
        Plan = Endpoint(Minutes);
        Folder = Directory;
        Tracks[0].Name = TEXT("Manny");
        Tracks[1].Name = TEXT("Quinn");
        Objective = TEXT("Compare changes in both patients and document decisions before handoff.");
        if (Minutes) { Objective = TEXT("Compare both patients over the planned observation period."); }
        Status = EStatus::Recording;
        const FString Pending = Folder/TEXT("Pending")/Shelf(Role);
        Journal = Pending/(Id+TEXT(".open"));
        // A tiny, observation-free start receipt survives abrupt process termination.
        const FString Receipt = FString::Printf(TEXT("%u\n%d\n%d\n%s"),FPlatformProcess::GetCurrentProcessId(),
            CaseIndex, Minutes, *StartUTC);
        if (!IFileManager::Get().MakeDirectory(*Pending,true) || !Write(Journal,Receipt))
        {
            Close(EStatus::Failed,TEXT("Could not create the start receipt. Fix write access and retry saving."));
            SaveError = TEXT("Start receipt failed. Check permissions or free space.");
            return false;
        }
        return true;
    }

    void FRun::Sample(int32 Patient, const LabMonitor::FMonitor& Monitor)
    {
        if (!Active()) { return; }
        auto& Samples = Tracks[Patient].Samples;
        if (Samples.Num() >= 65536) { bOverflow = true; return; }
        LabMonitor::FPoint& Point = Samples.Add_GetRef(Monitor.Latest(Patient));
        // Override-only readings can never become learner observations, even after reveal ends.
        if ((Monitor.IsInstructor() && !Monitor.Restricted()) || (Learner() && !Monitor.Restricted()))
        {
            Point.Observed = 0;
            for (auto& Source : Point.Sources) { Source = LabMonitor::ESource::None; }
        }
        if (Learner())
        {
            for (int32 C=0; C<LabMonitor::Count; ++C)
            {
                if (!(Point.Observed & LabMonitor::Bit(C))) { Point.Values[C] = 0; }
            }
        }
    }

    void FRun::Note(int32 Patient, double Time, const FString& Text, bool bPrivate)
    {
        if (Active() && !(Learner() && bPrivate)) { Events.Add({Patient,Time,Text,bPrivate}); }
    }

    void FRun::Close(EStatus Outcome, const FString& Why)
    {
        if (!Active() || Outcome < EStatus::Completed) { return; }
        EndUTC = FDateTime::UtcNow().ToIso8601();
        Status = bOverflow ? EStatus::Failed : Outcome;
        Reason = bOverflow ? TEXT("Recording capacity reached. Samples are incomplete.") : Why;
    }

    FString FRun::Bundle(bool bLearner) const
    {
        return Folder/(bLearner ? FString(TEXT("Learner")) : Shelf(Role))/Id;
    }

    bool FRun::Save()
    {
        if (!Closed()) { return false; }
        if (bSaved) { return true; }
        auto& Files = IFileManager::Get();
        auto& Platform = FPlatformFileManager::Get().GetPlatformFile();
        SaveError = TEXT("Save failed. Check disk space and write access, then retry.");
        // Publish each audience atomically. A retry may find the first audience already complete.
        const FString Manifest = FString::Printf(TEXT("%s\n%s\n%d\n%d\n%d"),*Id,*StartUTC,CaseIndex,int32(Status),bBranch?1:0);
        for (bool bLearner : {false,true})
        {
            const bool Both = Role==LabMonitor::EAccess::Instructor && !bBranch;
            if (!Both && bLearner!=Learner()) { continue; }
            const FString To = Bundle(bLearner);
            const FString From = Folder/TEXT("Pending")/(bLearner ? TEXT("Learner") : *Shelf(Role))/(Id+TEXT(".writing"));
            FString Json,Csv,Html;
            Export(bLearner,Json,Csv,Html);
            if (Files.DirectoryExists(*To))
            {
                auto Matches=[&To](const TCHAR* Name,const FString& Expected)
                {
                    FString Data;
                    return FFileHelper::LoadFileToString(Data,*(To/Name)) && Data.Equals(Expected,ESearchCase::CaseSensitive);
                };
                if (!Matches(TEXT("complete.txt"),Manifest) || !Matches(TEXT("record.json"),Json)
                    || !Matches(TEXT("samples.csv"),Csv) || !Matches(TEXT("report.html"),Html))
                {
                    SaveError=TEXT("A different or incomplete bundle already exists. Move it aside and retry.");
                    return false;
                }
                continue;
            }
            if (!Files.MakeDirectory(*From,true) || !Files.MakeDirectory(*FPaths::GetPath(To),true)
                || !Write(From/TEXT("record.json"),Json) || !Write(From/TEXT("samples.csv"),Csv)
                || !Write(From/TEXT("report.html"),Html) || !Write(From/TEXT("complete.txt"),Manifest)
                || !Platform.MoveFile(*To,*From)) { return false; }
        }
        bSaved = true;
        SaveError.Reset();
        if (!Journal.IsEmpty()) { Files.Delete(*Journal); }
        return true;
    }

    int32 Recover(const FString& Directory, LabMonitor::EAccess Role)
    {
        auto& Files = IFileManager::Get();
        const FString Pending = Directory/TEXT("Pending")/Shelf(Role);
        TArray<FString> Names;
        Files.FindFiles(Names,*(Pending/TEXT("*.open")),true,false);
        int32 Count = 0;
        for (const auto& File : Names)
        {
            const FString Path = Pending/File;
            const FString Id = FPaths::GetBaseFilename(File);
            TArray<FString> Fields;
            FGuid Guid;
            FDateTime Start;
            if (!FGuid::ParseExact(Id,EGuidFormats::Digits,Guid) || !FFileHelper::LoadFileToStringArray(Fields,*Path)
                || Fields.Num()!=4 || !FDateTime::ParseIso8601(*Fields[3],Start)) { continue; }
            const uint32 Pid = FCString::Atoi(*Fields[0]);
            const int32 Case = FCString::Atoi(*Fields[1]);
            if ((Pid && FPlatformProcess::IsApplicationRunning(Pid)) || !GetLabCases().IsValidIndex(Case)) { continue; }
            FRun Lost;
            Lost.Id = Id;
            Lost.Role = Role;
            Lost.CaseIndex = Case;
            Lost.Scenario = GetLabCases()[Case];
            Lost.StartUTC = Start.ToIso8601();
            Lost.Minutes = FCString::Atoi(*Fields[2]);
            Lost.Plan = Endpoint(Lost.Minutes);
            Lost.Journal = Path;
            Lost.Folder = Directory;
            Lost.bAbandoned = true;
            Lost.Status = EStatus::Recording;
            Lost.Tracks[0].Name = TEXT("A");
            Lost.Tracks[1].Name = TEXT("B");
            Lost.Close(EStatus::Interrupted,TEXT("Process ended before the report closed. Only the start receipt survived. End time is recovery time."));
            if (Lost.Save()) { ++Count; }
        }
        return Count;
    }

    bool CompareDelay(const FRun& Parent, UHumanPhysiologyComponent& Snapshot, double OtherDelay,
        FRun& Out, const FString& Directory)
    {
        if (Parent.Learner() || Parent.Status!=EStatus::Completed || !Parent.bSaved || Parent.bBranch
            || !Parent.DispatchState.IsSet() || OtherDelay==Parent.Delay || OtherDelay<0 || OtherDelay>3600
            || !FMath::IsFinite(OtherDelay) || Out.Status!=EStatus::Ready) { return false; }
        if (!Out.Start(Parent.CaseIndex,Parent.Scenario,Parent.Role,70,Directory)) { return false; }
        Out.bBranch = true;
        Out.Plan = TEXT("70 min from first dispatch");
        Out.Parent = Parent.Id;
        Out.Seed = Parent.Seed;
        Out.Cut = Snapshot.GetBodyState().SimulatedSeconds;
        Out.Stage = Parent.Stage;
        Out.Delay = Parent.Delay;
        Out.Alternative = OtherDelay;
        Out.Objective = TEXT("Change only the response delay. Compare two copies of Quinn at the same clinical times.");
        Out.Environment = Parent.Environment;
        Out.Overrides = Parent.Overrides;
        LabMonitor::FMonitor Monitor;
        UHumanPhysiologyComponent* Arms[2];
        const double Arrival[] = {Parent.Delay,OtherDelay};
        for (int32 I=0; I<2; ++I)
        {
            Arms[I] = DuplicateObject<UHumanPhysiologyComponent>(&Snapshot,GetTransientPackage());
            auto& Track = Out.Tracks[I];
            Track.ActualSites=Parent.Tracks[1].ActualSites;
            Track.Name = FString::Printf(TEXT("Quinn / %.0f min"),Arrival[I]/60);
            Track.Contact = TEXT("Inherited from parent at dispatch");
            Track.Setup = TEXT("Model replay / all channels");
            Track.bOnset = true;
            Track.Snapshot(*Arms[I]);
            Out.Note(I,Out.Cut,FString::Printf(TEXT("%s dispatched / %.0f s delay"),Team(Out.Stage),Arrival[I]));
        }

        // Keep the step grid identical for both copies, including the 4.5 s responder animation.
        double T = 0;
        for (;;)
        {
            double Next = FMath::Min(4200.0,T+5.0);
            for (int32 I=0; I<2; ++I)
            {
                for (double Boundary : {Arrival[I],Arrival[I]+4.5})
                {
                    if (Boundary>T) { Next = FMath::Min(Next,Boundary); }
                }
                auto& Body = *Arms[I];
                if (T==Arrival[I]) { Out.Note(I,Out.Cut+T,TEXT("Arrival")); }
                if (T==Arrival[I]+4.5)
                {
                    if (!Body.GetBodyState().bDead)
                    {
                        const int32 Changes = ApplyLabCare(Body,Out.Stage);
                        Out.Note(I,Out.Cut+T,FString::Printf(TEXT("Care / %d changes"),Changes));
                    }
                    else { Out.Note(I,Out.Cut+T,TEXT("Care unavailable at arrival")); }
                }
                if (Monitor.Capture(I,Body.GetBodyState(),Body.GetVitals())) { Out.Sample(I,Monitor); }
            }
            if (T>=4200) { break; }
            for (auto* Body : Arms) { Body->AdvanceSimulation(Next-T); }
            T = Next;
        }
        for (int32 I=0; I<2; ++I)
        {
            auto& Track = Out.Tracks[I];
            Track.Finish(*Arms[I]);
            const int32 Old = Snapshot.GetTimeline().Num();
            Track.Care.RemoveAt(0,FMath::Min(Old,Track.Care.Num()));
        }
        Out.Close(EStatus::Completed,TEXT("Paired observation window ended. Each model stops sampling at its own terminal state."));
        return Out.Save();
    }
}
