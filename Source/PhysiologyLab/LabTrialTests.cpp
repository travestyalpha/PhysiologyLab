#include "LabTrial.h"

#include "HumanPhysiologyComponent.h"
#include "JsonObjectConverter.h"
#include "Misc/AutomationTest.h"
#include "Misc/FileHelper.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

#if WITH_DEV_AUTOMATION_TESTS
namespace TrialTests
{
    using namespace LabMonitor;
    using namespace LabTrial;
    static FString Temp()
    {
        return FPaths::ProjectSavedDir()/TEXT("Automation/Trials")/FGuid::NewGuid().ToString(EGuidFormats::Digits);
    }
    static TSharedPtr<FJsonObject> Read(const FString& Path)
    {
        FString Text;
        TSharedPtr<FJsonObject> Object;
        if (!FFileHelper::LoadFileToString(Text,*Path) || !FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text),Object)) {return nullptr;}
        return Object;
    }

    IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTrialRecord,"PhysiologyLab.Trial.RoundTrip",
        EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
    bool FTrialRecord::RunTest(const FString&)
    {
        const auto Directory=Temp();
        auto* Patient=NewObject<UHumanPhysiologyComponent>();
        for (int32 Case=0; Case<GetLabCases().Num(); ++Case)
        {
            FRun Run;
            FMonitor M;
            if (!TestTrue(TEXT("Start"),Run.Start(Case,GetLabCases()[Case],EAccess::Sandbox,10,Directory))) { return false; }
            for (int32 I=0; I<2; ++I)
            {
                auto Capture=[&]{
                    M.Capture(I,Patient->GetBodyState(),Patient->GetVitals(),true);
                    Run.Sample(I,M);
                };
                auto& Track=Run.Tracks[I];
                Patient->ResetBody();
                Track.Snapshot(*Patient);
                Capture();
                StartLabCase(*Patient,Run.Scenario);
                Track.bOnset=true;
                Capture();
                for (int32 Step=0; Step<120; ++Step) { Patient->AdvanceSimulation(5); Capture(); }
                Track.Finish(*Patient);
                double Sites=0;
                for (const auto& Injury : Track.Final.Injuries) { Sites+=Injury.BloodLostLitres; }
                TestTrue(TEXT("Site totals reconcile"),FMath::IsNearlyEqual(Sites,Track.Final.TotalBloodLostLitres,1.e-8));
            }
            Run.Close(EStatus::Completed,TEXT("Planned end"));
            if (!TestTrue(TEXT("Publish"),Run.Save())) {return false;}
            Run.Close(EStatus::Interrupted,TEXT("Must be ignored"));
            TestTrue(TEXT("Endpoint immutable"),Run.Save() && Run.Status==EStatus::Completed);
            auto Saved=Read(Run.Bundle(false)/TEXT("record.json"));
            if (!TestTrue(TEXT("Offline JSON"),Saved.IsValid())) {return false;}
            TestTrue(TEXT("Study and identity"),Saved->GetNumberField(TEXT("pmid"))>0 &&
                Saved->GetStringField(TEXT("id"))==Run.Id && Saved->GetStringField(TEXT("reason"))==TEXT("Planned end"));
            for (int32 I=0; I<2; ++I)
            {
                const auto& Rows=Saved->GetArrayField(TEXT("tracks"))[I]->AsObject()->GetArrayField(TEXT("rows"));
                if (!TestEqual(TEXT("Rows"),Rows.Num(),M.Num(I))) { return false; }
                for (int32 J=0; J<Rows.Num(); ++J)
                {
                    const auto& Cells=Rows[J]->AsArray();
                    if (Cells.Num()!=4+Count || !FMath::IsNearlyEqual(Cells[0]->AsNumber(),M.Stamp(I,J),1.e-8)) {return false;}
                    for (int32 C=0; C<Count; ++C)
                    {
                        double V=0;
                        ESource Kind;
                        bool Gap;
                        if (!M.Sample(I,J,C,V,Kind,Gap) || !FMath::IsNearlyEqual(V,Cells[4+C]->AsNumber(),1.e-8))
                        {
                            AddError(TEXT("Recorded replay diverged from the monitor")); return false;
                        }
                    }
                }
            }
        }
        return true;
    }

    IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTrialAudience,"PhysiologyLab.Trial.LearnerProjection",
        EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
    bool FTrialAudience::RunTest(const FString&)
    {
        FRun Run;
        FMonitor M;
        M.SetAccess(EAccess::Instructor,FirstAid);
        if (!Run.Start(8,GetLabCases()[8],M.GetAccess(),0,Temp())) {return false;}
        FHumanBodyState State;
        FHumanVitals V;
        State.BloodLitres=3.456789;
        V.PulseBpm=198;
        auto Sample=[&](bool Manual){M.Capture(1,State,V,true,Manual); Run.Sample(1,M);};
        Sample(false);
        State.SimulatedSeconds=10;
        V.PulseBpm=0;
        Sample(true);
        M.Override(true);
        M.SetProfile(ICU);
        State.SimulatedSeconds=20;
        V.PulseBpm=197;
        Sample(true);
        M.Override(false);
        Run.Overrides=M.Audit;
        Run.Note(1,20,TEXT("HiddenSentinel"),true);
        Run.Note(1,20,TEXT("Check"));
        Run.Close(EStatus::Completed,TEXT("Handoff"));
        if (!TestTrue(TEXT("Two separate bundles"),Run.Save())) {return false;}
        for (const TCHAR* Name : {TEXT("record.json"),TEXT("samples.csv"),TEXT("report.html")})
        {
            FString Text;
            TestTrue(Name,FFileHelper::LoadFileToString(Text,*(Run.Bundle(true)/Name)));
            TestFalse(TEXT("No private values or override observations"), Text.Contains(TEXT("3.45678")) ||
                Text.Contains(TEXT("HiddenSentinel")) || Text.Contains(TEXT("198,")) || Text.Contains(TEXT("197,")) ||
                Text.Contains(TEXT("Cumulative loss")) || Text.Contains(TEXT("Instructor reveal")) ||
                Text.Contains(TEXT("bloodMlPerKg")) || Text.Contains(TEXT("InternalBleeding")));
        }
        const auto Private=Read(Run.Bundle(false)/TEXT("record.json"));
        const auto Public=Read(Run.Bundle(true)/TEXT("record.json"));
        if (!Private || !Public) {return false;}
        TestEqual(TEXT("Override audit"),Private->GetArrayField(TEXT("overrides")).Num(),2);
        const auto Track=Public->GetArrayField(TEXT("tracks"))[1]->AsObject();
        TestTrue(TEXT("No secret keys"),!Track->HasField(TEXT("final")) && !Public->HasField(TEXT("overrides")));
        const auto& Rows=Track->GetArrayField(TEXT("rows"));
        TestTrue(TEXT("Unknown, measured zero, override gap"),Rows.Num()==3 && Rows[0]->AsArray()[4]->IsNull()
            && Rows[1]->AsArray()[4]->AsNumber()==0 && !Rows[1]->AsArray()[4]->IsNull() && Rows[2]->AsArray()[4]->IsNull());
        FRun Learner;
        Learner.Start(8,Run.Scenario,EAccess::Learner,0,Temp());
        Learner.Close(EStatus::Stopped,TEXT("Stopped"));
        TestTrue(TEXT("Learner only"),Learner.Save() && !IFileManager::Get().DirectoryExists(*(Learner.Folder/TEXT("Instructor"))));
        return true;
    }

    IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTrialBranch,"PhysiologyLab.Trial.SnapshotDelay",
        EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
    bool FTrialBranch::RunTest(const FString&)
    {
        FRun Parent,Child;
        const auto Folder=Temp();
        auto* Quinn=NewObject<UHumanPhysiologyComponent>();
        StartLabCase(*Quinn,GetLabCases()[8]);
        Quinn->AdvanceSimulation(123);
        Parent.Start(8,GetLabCases()[8],EAccess::Sandbox,0,Folder);
        Parent.Stage=ELabCareStage::Surgery;
        Parent.DispatchState=Quinn->GetBodyState();
        Parent.Close(EStatus::Completed,TEXT("Handoff"));
        if (!Parent.Save()) {return false;}
        TArray<uint8> Before,After;
        const double BeforeTime=Quinn->GetBodyState().SimulatedSeconds;
        const double BeforeLoss=Quinn->GetBodyState().TotalBloodLostLitres;
        const auto File=Parent.Bundle(false)/TEXT("record.json");
        FFileHelper::LoadFileToArray(Before,*File);
        TestFalse(TEXT("Reject unchanged delay"),CompareDelay(Parent,*Quinn,0,Child,Folder));
        if (!TestTrue(TEXT("Paired snapshot"),CompareDelay(Parent,*Quinn,300,Child,Folder))) {return false;}
        FFileHelper::LoadFileToArray(After,*File);
        TestTrue(TEXT("Parent unchanged"),Before==After && !Before.IsEmpty() && Parent.Id==Child.Parent &&
            Parent.Id!=Child.Id && Quinn->GetBodyState().SimulatedSeconds==BeforeTime &&
            Quinn->GetBodyState().TotalBloodLostLitres==BeforeLoss);
        const auto& A=Child.Tracks[0];
        const auto& B=Child.Tracks[1];
        TestTrue(TEXT("Identical baseline and endpoint"),A.Initial.TotalBloodLostLitres==B.Initial.TotalBloodLostLitres &&
            A.Final.SimulatedSeconds==4323 && B.Final.SimulatedSeconds==4323 && A.Samples.Num()==B.Samples.Num());
        for (int32 I=0; I<FMath::Min(A.Samples.Num(),B.Samples.Num()); ++I)
        {
            if (A.Samples[I].Seconds!=B.Samples[I].Seconds) {AddError(TEXT("Mismatched times")); return false;}
        }
        TestTrue(TEXT("Only delay changed"),FMath::IsNearlyEqual(B.Final.TotalBloodLostLitres-A.Final.TotalBloodLostLitres,2.*300/3600,1.e-7)
            && A.Care.Num()>0 && B.Care.Num()>0 && B.Care.Last().SimulatedSeconds-A.Care.Last().SimulatedSeconds==300);
        return true;
    }

    IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTrialLifecycle,"PhysiologyLab.Trial.Endpoints",
        EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
    bool FTrialLifecycle::RunTest(const FString&)
    {
        TestEqual(TEXT("Clamp jump"),ClipStep(86400,10,598.75),1.25);
        TestEqual(TEXT("Terminal horizon"),ClipStep(5,10,600),0.);
        TestEqual(TEXT("Manual stays open"),ClipStep(86400,0,600),86400.);
        FString Original;
        const FString Path=Temp();
        for (EStatus Status : {EStatus::Stopped,EStatus::Interrupted,EStatus::Failed,EStatus::Completed})
        {
            FRun Trial;
            Trial.Start(0,GetLabCases()[0],EAccess::Sandbox,10,Path);
            if (Status==EStatus::Completed)
            {
                Trial.Tracks[0].Final.bDead=true;
                Trial.Tracks[0].bOnset=true;
                Trial.Tracks[0].Samples.AddDefaulted();
            }
            Trial.Close(Status,TEXT("Endpoint rule"));
            if (!Trial.Save()) {return false;}
            auto Saved=Read(Trial.Bundle(false)/TEXT("record.json"));
            TestTrue(TEXT("Status independent of patient outcome"),Saved.IsValid() &&
                Saved->GetStringField(TEXT("status"))==StatusName(Status) && Trial.Id!=Original);
            Original=Trial.Id;
        }
        return true;
    }

    IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTrialRecovery,"PhysiologyLab.Trial.SaveRecovery",
        EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
    bool FTrialRecovery::RunTest(const FString&)
    {
        const FString Folder=Temp();
        FRun Run;
        Run.Start(0,GetLabCases()[0],EAccess::Sandbox,10,Folder);
        TestEqual(TEXT("Live process ignored"),Recover(Folder,EAccess::Sandbox),0);
        Run.Close(EStatus::Completed,TEXT("Observation complete"));
        // An unrelated directory at the destination must block publication and must not be overwritten.
        const FString Blocked=Temp();
        Run.Folder=Blocked;
        IFileManager::Get().MakeDirectory(*Run.Bundle(false),true);
        TestTrue(TEXT("Surface storage failure"),!Run.Save() && !Run.SaveError.IsEmpty());
        Run.Folder=Folder;
        TestTrue(TEXT("Retry same record"),Run.Save() && Run.SaveError.IsEmpty());
        FRun Aborted;
        Aborted.Start(1,GetLabCases()[1],EAccess::Learner,10,Folder);
        FFileHelper::SaveStringToFile(TEXT("0\n1\n10\n2026-12-18T13:00:00.000Z"),*Aborted.Journal);
        TestEqual(TEXT("One stale receipt"),Recover(Folder,EAccess::Learner),1);
        TestEqual(TEXT("No repeat"),Recover(Folder,EAccess::Learner),0);
        FString Index;
        TestTrue(TEXT("Audience-specific offline history"),FFileHelper::LoadFileToString(Index,*History(Folder,EAccess::Learner))
            && Index.Contains(Aborted.Id) && !Index.Contains(Run.Id));
        auto Record=Read(Aborted.Bundle(true)/TEXT("record.json"));
        TestTrue(TEXT("Interrupted without invented data"),Record && Record->GetStringField(TEXT("status"))==TEXT("Interrupted")
            && Record->GetArrayField(TEXT("tracks"))[0]->AsObject()->GetArrayField(TEXT("rows")).IsEmpty());
        return true;
    }
}
#endif
