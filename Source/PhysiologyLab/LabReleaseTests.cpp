#include "LabTrial.h"
#include "HumanPhysiologyComponent.h"
#include "Misc/AutomationTest.h"
#include "Misc/FileHelper.h"

#if WITH_DEV_AUTOMATION_TESTS
namespace ReleaseChecks
{
    using namespace LabTrial;
    using namespace LabMonitor;
    static FString FreshPath()
    {
        return FPaths::ProjectSavedDir()/TEXT("Automation/Release")/FGuid::NewGuid().ToString(EGuidFormats::Digits);
    }

    IMPLEMENT_SIMPLE_AUTOMATION_TEST(FReferenceChecks,"PhysiologyLab.Release.MatchedCare",
        EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
    bool FReferenceChecks::RunTest(const FString&)
    {
        auto* A=NewObject<UHumanPhysiologyComponent>();
        auto* B=NewObject<UHumanPhysiologyComponent>();
        for (int32 Index:{14,1})
        {
            FLabImpact Metrics;
            const auto Case=ConfigureLabCase(Index,FLabSettings(),Metrics,A->Profile.MassKg);
            for (auto* Patient:{A,B}) { Patient->ResetBody(); StartLabCase(*Patient,Case); }
            const auto Start=A->GetBodyState();
            if (Index==14)
            {
                TestEqual(TEXT("One external site"),Start.Injuries.Num(),1);
                TestTrue(TEXT("Synthetic onset"),FMath::IsNearlyEqual(Start.ExternalLossLitres,.020,.000001));
            }
            else { TestTrue(TEXT("One prior hour"),FMath::IsNearlyEqual(Start.SimulatedSeconds,3600.,.01)); }
            const double Window=Index==14?600.:3600.;
            for (auto* Patient:{A,B}) {Patient->AdvanceSimulation(120.);}
            TestTrue(TEXT("Matching loss"),A->GetBodyState().ExternalLossLitres==B->GetBodyState().ExternalLossLitres);
            TestTrue(TEXT("Matching temperature"),A->GetBodyState().CoreTemperatureC==B->GetBodyState().CoreTemperatureC);
            TestTrue(TEXT("Care changes B"),ApplyLabCare(*B,ELabCareStage::FirstAid)>0);
            for (auto* Patient:{A,B}) {for (int32 I=0;I<int32((Window-120.)/10.);++I) {Patient->AdvanceSimulation(10.);}}
            const auto Left=A->GetBodyState(), Right=B->GetBodyState();
            TestTrue(TEXT("One time window"),Left.SimulatedSeconds==Right.SimulatedSeconds &&
                FMath::IsNearlyEqual(Left.SimulatedSeconds,Start.SimulatedSeconds+Window,.01));
            TestTrue(TEXT("Configured model response"),Index==14 ? Left.ExternalLossLitres>Right.ExternalLossLitres :
                Left.CoreTemperatureC<Right.CoreTemperatureC);
        }
        return true;
    }

    IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPublishRetry,"PhysiologyLab.Release.PartialPublish",
        EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
    bool FPublishRetry::RunTest(const FString&)
    {
        FRun Run;
        if (!Run.Start(14,GetLabCases()[14],EAccess::Instructor,10,FreshPath())) {return false;}
        Run.Note(1,1.,TEXT("Private-Release-Check"),true);
        Run.Close(EStatus::Stopped,TEXT("Early stop"));
        const FString Conflict=Run.Bundle(true);
        auto& Files=IFileManager::Get();
        Files.MakeDirectory(*Conflict,true);
        TestTrue(TEXT("One audience pending"),!Run.Save() && Files.FileExists(*(Run.Bundle(false)/TEXT("record.json"))));
        const FString Damaged=Run.Bundle(false)/TEXT("samples.csv");
        FString Original;
        if (!FFileHelper::LoadFileToString(Original,*Damaged)) {return false;}
        FFileHelper::SaveStringToFile(TEXT("truncated"),*Damaged);
        Files.DeleteDirectory(*Conflict,false,false);
        TestTrue(TEXT("Even a matching receipt cannot mask a corrupted file"),!Run.Save() && !Run.bSaved);
        FFileHelper::SaveStringToFile(Original,*Damaged,FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
        TestTrue(TEXT("Retry never duplicates the first audience"),Run.Save() && Run.bSaved && Run.SaveError.IsEmpty());
        FString Copy;
        TestTrue(TEXT("Second audience still restricted"),FFileHelper::LoadFileToString(Copy,*(Run.Bundle(true)/TEXT("record.json")))
            && !Copy.Contains(TEXT("Private-Release-Check")));
        return true;
    }

    IMPLEMENT_SIMPLE_AUTOMATION_TEST(FReleaseLabels,"PhysiologyLab.Release.ReferenceLabels",
        EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
    bool FReleaseLabels::RunTest(const FString&)
    {
        const int32 Indices[]={0,14,1};
        for (int32 I=0;I<3;++I)
        {
            FRun Run;
            Run.Start(Indices[I],GetLabCases()[Indices[I]],EAccess::Sandbox,I==2?60:10,FreshPath());
            Run.Close(EStatus::Stopped,TEXT("Stopped before contact"));
            FString Json,Csv,Html;
            Run.Export(false,Json,Csv,Html);
            TestTrue(TEXT("Free setup always experimental"),Json.Contains(TEXT("Sandbox / experimental")) && !Json.Contains(TEXT("referenceId")));
            Run.Reference=I;
            Run.Export(false,Json,Csv,Html);
            TestTrue(TEXT("Guided provenance"),Json.Contains(TEXT("referenceId")) && Json.Contains(TEXT("variable"))
                && Json.Contains(TEXT("PhysiologyLab 1.0.0")) && Json.Contains(TEXT("Stopped")));
            TestFalse(TEXT("No outcome for an early stop"),Run.Review(false).Contains(TEXT("B − A")));
            TestTrue(TEXT("Stopped trial still exportable"),Run.Save());
        }
        return true;
    }
}
#endif
