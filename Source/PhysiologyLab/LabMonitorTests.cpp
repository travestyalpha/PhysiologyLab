#include "LabMonitor.h"

#include "HumanPhysiologyComponent.h"
#include "Misc/AutomationTest.h"
#include "Misc/Paths.h"
#include "PhysiologyLabCases.h"

#if WITH_DEV_AUTOMATION_TESTS
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMonitorSamplesTest, "PhysiologyLab.Monitor.ModelSamples",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FMonitorSamplesTest::RunTest(const FString&)
{
    using namespace LabMonitor;
    FMonitor M;
    auto* A=NewObject<UHumanPhysiologyComponent>();
    auto* B=NewObject<UHumanPhysiologyComponent>();
    StartLabCase(*B,GetLabCases()[8]);
    M.Capture(0,A->GetBodyState(),A->GetVitals());
    M.Capture(1,B->GetBodyState(),B->GetVitals());
    TestTrue(TEXT("True zero distinct from missing"),M.Read(0,TotalLoss,0).bValid && M.Read(0,TotalLoss,0).Value==0);
    TestTrue(TEXT("Only injured patient has active loss"),M.Read(0,LossRate,0).Value==0 && M.Read(1,LossRate,0).Value>0);
    M.Capture(1,B->GetBodyState(),B->GetVitals());
    TestEqual(TEXT("Pause cannot duplicate samples"),M.Num(1),1);
    M.SetFrozen(0);
    B->AdvanceSimulation(600);
    M.Capture(1,B->GetBodyState(),B->GetVitals());
    const FHumanVitals V=B->GetVitals();
    const FHumanBodyState State=B->GetBodyState();
    TestEqual(TEXT("Frozen view holds"),M.Frozen,0.0);
    TestTrue(TEXT("Recording continues"),M.Now()==600 && M.Num(1)==2 && M.Num(0)==1);
    TestEqual(TEXT("Live data cannot enter a frozen readout"),M.AtOrBefore(1,600),0);
    M.SetFrozen(-1);
    TestTrue(TEXT("No cross-patient values"),M.Read(1,TotalLoss,600).Value>0 && M.Read(0,TotalLoss,600).Value==0);
    double Value; ESource Source; bool Gap;
    TestTrue(TEXT("Jump over unobserved interval is flagged"),M.Sample(1,1,Pulse,Value,Source,Gap) && Gap);
    TestEqual(TEXT("No lookahead"),M.AtOrBefore(1,599),0);
    double Rate=0;
    for (const auto& Injury : State.Injuries) {Rate+=Injury.BleedingLitresPerHour;}
    const double Expected[]={double(V.PulseBpm),State.CoreTemperatureC,double(V.SystolicMmHg),double(V.DiastolicMmHg),
        double(V.BreathsPerMinute),double(V.Consciousness),State.BloodLitres,Rate,State.TotalBloodLostLitres,
        V.Perfusion,V.Pain*100,V.OxygenDeliveryIndex,V.WalkingCapacity*100,V.WorkCapacity*100,
        State.InternalLossLitres,State.ExternalLossLitres,State.InitialLossLitres};
    static_assert(UE_ARRAY_COUNT(Expected)==Count);
    for (int32 I=0; I<Count; ++I)
    {
        auto Reading=M.Read(1,I,600);
        TestTrue(Channel(I).Name,Reading.bValid && Reading.Source==ESource::Model && Reading.Value==Expected[I]);
    }
    M.Mark(1,TEXT("Care"));
    M.Reset();
    TestTrue(TEXT("Replay clears both histories and review state"),!M.Num(0) && !M.Num(1) && M.Events(1).IsEmpty() && M.Frozen<0);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMonitorAccessTest, "PhysiologyLab.Monitor.ObservationAccess",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FMonitorAccessTest::RunTest(const FString&)
{
    using namespace LabMonitor;
    FMonitor M;
    FHumanBodyState Body;
    FHumanVitals V;
    M.Capture(0,Body,V);
    M.SetAccess(EAccess::Learner,FirstAid);
    TestFalse(TEXT("Restricted preset"), M.SetProfile(All));
    TestFalse(TEXT("No learner override"),M.Override(true));
    TestFalse(TEXT("No hidden historical value"),M.Read(0,Volume,0).bValid || M.Read(0,Pulse,0).bValid);
    TestTrue(TEXT("Changing display cannot unlock readings"),M.Available()==(Bit(Pulse)|Bit(Breathing)|Bit(Awareness)));
    Body.SimulatedSeconds=1;
    M.Capture(0,Body,V);
    TestFalse(TEXT("Manual check needed"),M.Read(0,Pulse,1).bValid);
    M.Capture(0,Body,V,true,true);
    V.PulseBpm=120;
    Body.SimulatedSeconds=10;
    M.Capture(0,Body,V);
    TestTrue(TEXT("Manual check holds first value and shows age"), M.Read(0,Pulse,10).Value==72 && M.Read(0,Pulse,10).Age==9);
    TestFalse(TEXT("Cannot read hidden pulse from the unobserved subject"), M.Read(1,Pulse,10).bValid);
    M.Custom.Profile=All; M.bHasCustom=true;
    TestFalse(TEXT("Custom preset cannot bypass role"),M.Restore());
    M.SetAccess(EAccess::Instructor,Medic);
    TestTrue(TEXT("Reveal logged"),M.Override(true) && M.Read(0,Volume,10).bValid && M.Audit.Num()==1);
    TestTrue(TEXT("End reveal restores boundary"),M.Override(false) && !M.Read(0,Volume,10).bValid && M.Audit.Num()==2);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMonitorEquipmentTest, "PhysiologyLab.Monitor.Equipment",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FMonitorEquipmentTest::RunTest(const FString&)
{
    using namespace LabMonitor;
    FMonitor M;
    FHumanBodyState Body;
    FHumanVitals V;
    M.SetProfile(Ambulance);
    M.Capture(0,Body,V);
    M.Capture(1,Body,V);
    M.Capture(1,Body,V,true);
    TestEqual(TEXT("Left edge includes the first of two simultaneous readings"),M.FirstInWindow(1,0),0);
    TestEqual(TEXT("Cursor uses the latest simultaneous state"),M.AtOrBefore(1,0),1);
    double CuffValue; ESource CuffSource; bool CuffGap;
    TestTrue(TEXT("Initial cuff point remains visible in the plot"),M.Sample(1,M.FirstInWindow(1,0),Systolic,CuffValue,CuffSource,CuffGap)
        && CuffValue==M.Read(1,Systolic,0).Value);
    V.DiastolicMmHg=64;
    M.Capture(1,Body,V,true,false,true);
    TestTrue(TEXT("New case obtains fitted readings at onset"),M.Read(1,Diastolic,0).Value==64);
    Body.SimulatedSeconds=5;
    for(int32 I=0; I<3; ++I)
    {
        M.Capture(0,Body,V);
        M.Capture(1,Body,V);
        Body.SimulatedSeconds+=5;
    }
    V.SystolicMmHg=95;
    V.PulseBpm=90;
    M.SetConnected(0,Bit(Pulse),false);
    M.Capture(0,Body,V);
    M.Capture(1,Body,V);
    const auto Old=M.Read(0,Pulse,20);
    // Pulse was sampled at t=15. The cuff was last sampled at t=0.
    TestTrue(TEXT("Pulse at t=15 is five seconds old at t=20"),Old.bValid && Old.Value==72 && Old.Status==ESource::Offline && Old.Age==5);
    TestTrue(TEXT("Other patient remains live"),M.Read(1,Pulse,20).Value==90);
    TestTrue(TEXT("Intermittent cuff does not invent samples"),M.Read(0,Systolic,20).Value==120 && M.Read(0,Systolic,20).Age==20);
    double Value; ESource Source; bool Gap;
    TestFalse(TEXT("Disconnected sample unavailable to plot"),M.Sample(0,M.AtOrBefore(0,20),Pulse,Value,Source,Gap));
    M.SetConnected(0,Bit(Pulse),true);
    Body.SimulatedSeconds=60;
    V.PulseBpm=0;
    M.Capture(0,Body,V);
    TestTrue(TEXT("Real zero after reconnect"),M.Read(0,Pulse,60).bValid && M.Read(0,Pulse,60).Value==0);
    TestTrue(TEXT("Scheduled cuff reading"), M.Read(0,Systolic,60).Value==95);
    M.SetProfile(ICU);
    TestTrue(TEXT("Continuous kit"),M.Source(1,Systolic)==ESource::Sensor);
    M.Region=1;
    TestTrue(TEXT("Rural kit"),M.Source(1,Systolic)==ESource::Cuff);
    M.Region=0; M.Era=0;
    TestTrue(TEXT("Historic kit"),M.Source(1,Systolic)==ESource::None && M.Source(1,Pulse)==ESource::Manual);
    M.Reset();
    M.Era=1;
    M.SetProfile(Ambulance);
    M.Capture(0,Body,V);
    M.SetFrozen(60);
    M.SetConnected(0,Bit(Pulse),false);
    M.Capture(0,Body,V,true);
    TestTrue(TEXT("Freeze excludes same-time change"), M.Read(0,Pulse,60).Status==ESource::Sensor);
    M.SetFrozen(-1);
    const auto Paused=M.Read(0,Pulse,60);
    TestTrue(TEXT("Disconnect while paused retains last zero"), Paused.Status==ESource::Offline && Paused.bValid && Paused.Value==0);
    M.SetInterval(15);
    Body.SimulatedSeconds+=15;
    M.Capture(0,Body,V);
    TestTrue(TEXT("Interval is applied without a manual observation"),M.Read(0,Systolic,75).Age==0 && !M.Read(0,Awareness,75).bValid);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMonitorLayoutTest, "PhysiologyLab.Monitor.CustomLayout",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FMonitorLayoutTest::RunTest(const FString&)
{
    using namespace LabMonitor;
    FLayout Initial, Saved;
    Initial.Profile=ER;
    Initial.Toggle(Breathing);
    Initial.Pin(Temperature);
    Initial.Pin(Systolic);
    Initial.Move(Systolic,-1);
    TestTrue(TEXT("Restore saved layout"),Saved.Decode(Initial.Encode()) && Saved.Encode()==Initial.Encode());
    TestTrue(TEXT("Pin and reorder"),Saved.Sorted()[0]==Systolic && Saved.Sorted()[1]==Temperature);
    TestFalse(TEXT("Hidden channel persisted"),bool(Saved.Enabled & Bit(Breathing)));
    TestFalse(TEXT("Invalid settings rejected"),Saved.Decode(TEXT("1,99,0,0")));
    TestEqual(TEXT("Failure does not overwrite layout"),Saved.Encode(),Initial.Encode());
    FMonitor First, Second;
    First.Layout=Initial;
    const FString Fixture=FPaths::ProjectSavedDir() / TEXT("Automation/MonitorLayoutFixture.txt");
    TestTrue(TEXT("Save and reopen a real custom preset"),First.Save(Fixture) && Second.LoadCustom(Fixture)
        && Second.Restore() && Second.Layout.Encode()==First.Layout.Encode());
    Second.SetAccess(EAccess::Learner,FirstAid);
    TestFalse(TEXT("A saved ER layout remains inaccessible to first aid"),Second.Restore());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMonitorSimClockTest, "PhysiologyLab.Monitor.SimulatedClock",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FMonitorSimClockTest::RunTest(const FString&)
{
    using namespace LabMonitor;
    FMonitor M;
    auto* Reference=NewObject<UHumanPhysiologyComponent>();
    auto* Measured=NewObject<UHumanPhysiologyComponent>();
    for (const FLabCase& Scenario : GetLabCases())
    {
        M.Reset();
        StartLabCase(*Reference,Scenario);
        StartLabCase(*Measured,Scenario);
        Reference->AdvanceSimulation(3600);
        M.Capture(1,Measured->GetBodyState(),Measured->GetVitals());
        for (int32 I=0; I<720; ++I)
        {
            Measured->AdvanceSimulation(5);
            if (I==100) { M.SetProfile(FirstAid); }
            if (I==200) { M.SetProfile(All); }
            M.Capture(1,Measured->GetBodyState(),Measured->GetVitals());
        }
        const auto Expected=Reference->GetBodyState();
        const auto Actual=Measured->GetBodyState();
        TestTrue(Scenario.Name, Actual.SimulatedSeconds==Expected.SimulatedSeconds &&
            Actual.BloodLitres==Expected.BloodLitres && Actual.TotalBloodLostLitres==Expected.TotalBloodLostLitres &&
            Actual.CoreTemperatureC==Expected.CoreTemperatureC && Actual.bDead==Expected.bDead &&
            Measured->GetVitals().PulseBpm==Reference->GetVitals().PulseBpm && M.Last(1)==Actual.SimulatedSeconds);
    }
    FHumanBodyState Body;
    FHumanVitals V;
    M.Reset();
    for(int32 I=0;I<34000;++I)
    {
        Body.SimulatedSeconds=I;
        M.Capture(0,Body,V);
    }
    TestTrue(TEXT("History bounded and no interpolation across evicted data"),M.Num(0)<=32768 &&
        !M.Read(0,Pulse,0).bValid && M.Read(0,Pulse,33999).bValid);
    return true;
}
#endif
