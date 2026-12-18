#include "PhysiologyLabCases.h"

#include "HumanPhysiologyComponent.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLabComparisonTest, "PhysiologyLab.Comparison.CaseMatrix",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FLabComparisonTest::RunTest(const FString&)
{
    auto* Control = NewObject<UHumanPhysiologyComponent>();
    auto* Treated = NewObject<UHumanPhysiologyComponent>();
    for (const FLabCase& Scenario : GetLabCases())
    {
        StartLabCase(*Control, Scenario);
        StartLabCase(*Treated, Scenario);
        const FHumanBodyState Initial = Treated->GetBodyState();
        if (!TestEqual(Scenario.Name, Initial.Injuries.Num(), Scenario.Injuries.Num()))
        {
            continue;
        }
        TestEqual(TEXT("Matched baseline blood volume"), Initial.BloodLitres, Control->GetBodyState().BloodLitres);
        TestEqual(TEXT("Matched observation time"), Initial.SimulatedSeconds, Control->GetBodyState().SimulatedSeconds);
        const FString Readout = DescribeLabPatient(*Treated, Scenario);
        for (const FLabInjury& Injury : Scenario.Injuries)
        {
            TestTrue(TEXT("Readout identifies anatomical site"), Readout.Contains(Injury.Site));
        }
        ApplyLabCare(*Treated, ELabCareStage::FirstAid);
        ApplyLabCare(*Treated, ELabCareStage::Paramedic);
        Control->AdvanceSimulation(600.0);
        Treated->AdvanceSimulation(600.0);
        TestTrue(TEXT("Field care preserves at least as much circulating blood"),
            Treated->GetBodyState().BloodLitres >= Control->GetBodyState().BloodLitres - 1e-6);
        if (Scenario.CoolingCPerHour > 0.0)
        {
            TestTrue(TEXT("Field care reverses modeled cooling"),
                Treated->GetBodyState().CoreTemperatureC > Initial.CoreTemperatureC
                && Control->GetBodyState().CoreTemperatureC < Initial.CoreTemperatureC);
        }
        ApplyLabCare(*Treated, ELabCareStage::EmergencyDepartment);
        ApplyLabCare(*Treated, ELabCareStage::Surgery);
        for (const FHumanInjuryRecord& Injury : Treated->GetBodyState().Injuries)
        {
            TestFalse(TEXT("Definitive care resolves a retained object"), Injury.bRetainedObject);
            if (Injury.Kind == EHumanInjury::InternalBleeding)
            {
                TestEqual(TEXT("Internal bleeding definitively controlled"), Injury.BleedingLitresPerHour, 0.0);
            }
        }
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLabWoundCareTest, "PhysiologyLab.Comparison.WoundCare",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FLabWoundCareTest::RunTest(const FString&)
{
    const FLabCase* Bicycle = GetLabCases().FindByPredicate(
        [](const FLabCase& Scenario) { return FCString::Strcmp(Scenario.Name, TEXT("Bicycle crash")) == 0; });
    if (!TestNotNull(TEXT("Bicycle fixture"), Bicycle))
    {
        return false;
    }
    auto* Control = NewObject<UHumanPhysiologyComponent>();
    auto* Treated = NewObject<UHumanPhysiologyComponent>();
    StartLabCase(*Control, *Bicycle);
    StartLabCase(*Treated, *Bicycle);
    ApplyLabCare(*Treated, ELabCareStage::FirstAid);
    ApplyLabCare(*Treated, ELabCareStage::EmergencyDepartment);
    for (int32 Hour = 0; Hour < 48; ++Hour)
    {
        Control->AdvanceSimulation(3600.0);
        Treated->AdvanceSimulation(3600.0);
    }
    const double Established = Control->GetBodyState().Injuries[0].InfectionBurden;
    TestTrue(TEXT("Untreated contaminated wound develops modeled infection"), Established >= 0.2);
    TestTrue(TEXT("Early wound care reduces burden"), Treated->GetBodyState().Injuries[0].InfectionBurden < Established);
    ApplyLabCare(*Control, ELabCareStage::EmergencyDepartment);
    Control->AdvanceSimulation(3600.0);
    TestTrue(TEXT("Delayed treatment reduces modeled burden"), Control->GetBodyState().Injuries[0].InfectionBurden < Established);
    return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLabDropTest, "PhysiologyLab.Comparison.AdjustableImpact",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FLabDropTest::RunTest(const FString&)
{
    FLabSettings Settings;
    FLabImpact Hard, Soft, Higher;
    const FLabCase Concrete = ConfigureLabCase(0, Settings, Hard, 70);
    Settings.Surface = ELabSurface::CrashMat;
    const FLabCase Mat = ConfigureLabCase(0, Settings, Soft, 70);
    TestTrue(TEXT("Contact speed independent of stopping travel"), Hard.Speed == Soft.Speed);
    TestTrue(TEXT("Free fall conserves potential energy"), FMath::IsNearlyEqual(Hard.Energy, 35.0 * Hard.Speed * Hard.Speed, 1.e-5));
    TestTrue(TEXT("Longer stopping travel changes estimated deceleration"), Soft.AverageG < Hard.AverageG);
    TestTrue(TEXT("Mat changes the injury preset"), Concrete.Injuries.Num() > Mat.Injuries.Num());
    Settings.Height = 5.0;
    ConfigureLabCase(0, Settings, Higher, 70);
    TestTrue(TEXT("Doubling drop height doubles energy"), FMath::IsNearlyEqual(2.0 * Hard.Energy, Higher.Energy));
    Settings.Landing = ELabLanding::LeftSide;
    Settings.Surface = ELabSurface::Concrete;
    const FLabCase Side = ConfigureLabCase(0, Settings, Higher, 70);
    if (!TestTrue(TEXT("Multiple injury sites for the high side landing"), Side.Injuries.Num() >= 2)) { return false; }
    TestTrue(TEXT("Forearm marker follows the correct bone"), LabSiteBone(Side.Injuries[0]) == TEXT("lowerarm_l"));
    auto* Patient = NewObject<UHumanPhysiologyComponent>();
    StartLabCase(*Patient, Side);
    const double InitialPain = Patient->GetVitals().Pain;
    ApplyLabCare(*Patient, ELabCareStage::Paramedic);
    TestTrue(TEXT("Care targets the fracture"), Patient->GetBodyState().Injuries[0].bSplinted);
    TestTrue(TEXT("Pain does not increase after support"), Patient->GetVitals().Pain <= InitialPain);
    TestTrue(TEXT("Unresolved internal injury needs escalation"), LabCarePlan(Patient->GetBodyState()).Contains(TEXT("Internal bleeding")));
    ApplyLabCare(*Patient, ELabCareStage::Surgery);
    TestFalse(TEXT("Plan tracks resolution"), LabCarePlan(Patient->GetBodyState()).Contains(TEXT("Internal bleeding continues")));
    return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLabEscalationTest, "PhysiologyLab.Comparison.CareEscalation",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FLabEscalationTest::RunTest(const FString&)
{
    auto* Patient = NewObject<UHumanPhysiologyComponent>();
    StartLabCase(*Patient, GetLabCases()[3]);
    Patient->AdvanceSimulation(1200);
    const auto Before = Patient->GetBodyState();
    const double Reserve = Patient->GetVitals().VentilationReserve;
    TestTrue(TEXT("Chest collection reduces ventilation reserve"), Reserve < 1.0);
    TestTrue(TEXT("Tracked loss at the source"), FMath::IsNearlyEqual(
        Before.Injuries[1].BloodLostLitres, Before.TotalBloodLostLitres, 1.e-5));
    ApplyLabCare(*Patient, ELabCareStage::Paramedic);
    TestFalse(TEXT("Field intervention cannot drain the chest"), Patient->GetBodyState().Injuries[1].bDrainage);
    ApplyLabCare(*Patient, ELabCareStage::EmergencyDepartment);
    Patient->AdvanceSimulation(300);
    TestTrue(TEXT("Drainage relieves the collection"), Patient->GetVitals().VentilationReserve > Reserve);
    TestTrue(TEXT("Ongoing source persists after drainage"), Patient->GetBodyState().BloodLitres < Before.BloodLitres);
    ApplyLabCare(*Patient, ELabCareStage::Surgery);
    const double Loss = Patient->GetBodyState().TotalBloodLostLitres;
    Patient->AdvanceSimulation(600);
    TestEqual(TEXT("Source control stops the loss"), Patient->GetBodyState().TotalBloodLostLitres, Loss);
    StartLabCase(*Patient, GetLabCases()[6]);
    ApplyLabCare(*Patient, ELabCareStage::Paramedic);
    TestTrue(TEXT("Persistent severe external limb loss gets temporary control"), Patient->GetBodyState().Injuries[0].bTourniquet);
    ApplyLabCare(*Patient, ELabCareStage::Surgery);
    TestFalse(TEXT("Definitive control resolves temporary intervention"), Patient->GetBodyState().Injuries[0].bTourniquet);
    return true;
}
#endif
