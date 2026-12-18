#include "HumanPhysiologyComponent.h"
#include "Misc/AutomationTest.h"
#include "GameFramework/Character.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHumanPhysiologyMobility,
    "HumanPhysiology.Incidents.Mobility", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FHumanPhysiologyMobility::RunTest(const FString&)
{
    FHumanBodyState Body = HumanPhysiology::CreateBody({});
    const int32 Id = HumanPhysiology::Injure(Body, EHumanRegion::RightLeg, EHumanInjury::Fracture, 0.55, 0.0);
    const FHumanVitals Before = HumanPhysiology::EstimateVitals(Body);
    TestTrue(TEXT("A painful leg fracture reduces walking capacity"), Before.WalkingCapacity < 0.75 && Before.Pain > 0.3);
    TestTrue(TEXT("Splint is applied once"), HumanPhysiology::Treat(Body, Id, EHumanCare::Splint));
    TestFalse(TEXT("Duplicate splint"), HumanPhysiology::Treat(Body, Id, EHumanCare::Splint));
    const FHumanVitals After = HumanPhysiology::EstimateVitals(Body);
    TestTrue(TEXT("Support improves capacity and pain but leaves a limitation"),
        After.WalkingCapacity > Before.WalkingCapacity && After.WalkingCapacity < 1.0 && After.Pain < Before.Pain);
    HumanPhysiology::Advance(Body, 3600.0);
    TestTrue(TEXT("Fracture heals over time"), Body.Injuries[0].HealingFraction > 0.0 && Body.Injuries[0].HealingFraction < 0.01);
    TestEqual(TEXT("Isolated fracture retains blood volume"), Body.BloodLitres, Body.NormalBloodLitres);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHumanPhysiologyBleeding,
    "HumanPhysiology.Incidents.Bleeding", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FHumanPhysiologyBleeding::RunTest(const FString&)
{
    FHumanBodyState Untreated = HumanPhysiology::CreateBody({});
    const int32 Id = HumanPhysiology::Injure(Untreated, EHumanRegion::LeftLeg, EHumanInjury::Laceration, 0.90, -1.0);
    FHumanBodyState Treated = Untreated;
    HumanPhysiology::Advance(Treated, 180.0);
    const double BloodBeforeCare = Treated.BloodLitres;
    TestTrue(TEXT("External pressure accepted"), HumanPhysiology::Treat(Treated, Id, EHumanCare::Pressure));
    TestTrue(TEXT("Dressing accepted"), HumanPhysiology::Treat(Treated, Id, EHumanCare::Dressing));
    TestEqual(TEXT("Care does not restore lost blood"), Treated.BloodLitres, BloodBeforeCare);

    HumanPhysiology::Advance(Untreated, 3600.0);
    HumanPhysiology::Advance(Treated, 3420.0);
    TestTrue(TEXT("Treated patient has better perfusion"),
        HumanPhysiology::EstimateVitals(Treated).Perfusion > HumanPhysiology::EstimateVitals(Untreated).Perfusion);
    TestTrue(TEXT("Red cell loss is retained"), Treated.RedCellFraction < 1.0);
    HumanPhysiology::Advance(Untreated, 3600.0);
    TestTrue(TEXT("Untreated severe loss can be fatal"), Untreated.bDead && Untreated.CauseOfDeath == TEXT("BloodLoss"));
    TestFalse(TEXT("Treated injury survives the observation"), Treated.bDead);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHumanPhysiologyComponentScenario,
    "HumanPhysiology.Incidents.ComponentScenario", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FHumanPhysiologyComponentScenario::RunTest(const FString&)
{
    UHumanPhysiologyComponent* Component = NewObject<UHumanPhysiologyComponent>();
    const TArray<int32> Ids = Component->ApplyTestIncident(EHumanIncident::MixedBluntTrauma);
    if (!TestEqual(TEXT("Two injuries are created"), Ids.Num(), 2))
    {
        return false;
    }
    TestFalse(TEXT("Dressing is unavailable for an internal bleed"), Component->ApplyTreatment(Ids[1], EHumanCare::Dressing));
    TestFalse(TEXT("Pressure is unavailable for an internal bleed"), Component->ApplyTreatment(Ids[1], EHumanCare::Pressure));
    Component->AdvanceSimulation(600.0);
    const FHumanBodyState Before = Component->GetBodyState();
    TestTrue(TEXT("Internal bleeding changes blood volume"), Before.BloodLitres < Before.NormalBloodLitres - 0.25);
    TestTrue(TEXT("Definitive treatment"), Component->ApplyTreatment(Ids[1], EHumanCare::DefinitiveBleedControl));
    Component->AdvanceSimulation(600.0);
    TestTrue(TEXT("Volume no longer decreases after control"), Component->GetBodyState().BloodLitres >= Before.BloodLitres);
    TestEqual(TEXT("Clinical timeline keeps injury and care events"), Component->GetTimeline().Num(), 3);

    Component->ResetBody();
    Component->ApplyTestIncident(EHumanIncident::CatastrophicTrauma);
    TestTrue(TEXT("Fatal impact is distinct from later blood loss"),
        Component->GetBodyState().CauseOfDeath == TEXT("CatastrophicTrauma") && Component->GetVitals().PulseBpm == 0);
    TestFalse(TEXT("Repeat incident on a dead body changes nothing"),
        Component->ApplyTestIncident(EHumanIncident::AnkleSprain).Num() > 0);
    return true;
}

#endif
