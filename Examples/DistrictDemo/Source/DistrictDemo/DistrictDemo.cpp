#include "DistrictDemo.h"
#include "PedestrianInput.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "UnrealClient.h"
#include "Misc/FileHelper.h"
#include "HAL/FileManager.h"
#include "InputCoreTypes.h"
#if PLATFORM_WINDOWS
#include "Windows/WindowsHWrapper.h"
#endif

IMPLEMENT_PRIMARY_GAME_MODULE(FDefaultGameModuleImpl, DistrictDemo, "DistrictDemo");

namespace
{
    struct FCrossing {int32 Ped=17; double Time=0.;};
    FHumanGameInput Crossing(double Armour)
    {
        FHumanGameInput In;
        MakePedestrianInput(FCrossing{},17,1,80,Armour,In);
        return In;
    }
    double ThreadSeconds()
    {
#if PLATFORM_WINDOWS
        FILETIME Start,End,Kernel,User;
        if (::GetThreadTimes(::GetCurrentThread(),&Start,&End,&Kernel,&User))
        {
            auto T=[](const FILETIME& V){return (uint64(V.dwHighDateTime)<<32)+V.dwLowDateTime;};
            return (T(Kernel)+T(User))*1.e-7;
        }
#endif
        return -1.;
    }

    const TCHAR* Tier(int32 I){return I==0?TEXT("Simple"):I==1?TEXT("Standard"):TEXT("Detailed");}
}

ADistrictMode::ADistrictMode()
{
    PrimaryActorTick.bCanEverTick=true;
    HUDClass=ADistrictHUD::StaticClass();
    DefaultPawnClass=nullptr;
    for (int32 I=0; I<3; ++I)
    {
        auto* P=CreateDefaultSubobject<UHumanPhysiologyComponent>(*FString::Printf(TEXT("Resident%d"),I));
        P->bAdvanceAutomatically=false;
        P->StartingDetail=EHumanDetail(I);
        People.Add(P);
        Monitors.Add(CreateDefaultSubobject<UHumanMonitorComponent>(*FString::Printf(TEXT("Observer%d"),I)));
    }
}

void ADistrictMode::BeginPlay()
{
    Super::BeginPlay();
    bSmoke=FParse::Param(FCommandLine::Get(),TEXT("DistrictCheck"));
    if (bSmoke)
    {
        bPass=CheckHost();
        StartCase();
        Advance(600);
        const double Prior=People[2]->GetBloodLitres();
        const FString Slot=TEXT("DistrictRoundTrip_")+FGuid::NewGuid().ToString();
        bPass&=SaveCase(Slot);
        StartCase();
        bPass&=LoadCase(Slot) && People[2]->GetBloodLitres()==Prior && People[2]->GetPatientTime()==600.;
        bPass&=UGameplayStatics::DeleteGameInSlot(Slot,0);
    }
    StartCase();
}

void ADistrictMode::UpdateDisplay()
{
    for (int32 I=0; I<3; ++I) { Monitors[I]->Observe(People[I],Access); }
}

void ADistrictMode::StartCase()
{
    Pending=0;
    bPlaying=true;
    for (int32 I=0; I<3; ++I)
    {
        Pace[I]=0;
        People[I]->ResetBody();
        Monitors[I]->ClearHistory();
        int32 Id=0;
        People[I]->SubmitGameInput(Crossing(Armour),Id);
    }
    Notice=TEXT("Crossing 17   /   Left leg   /   80 game points");
    UpdateDisplay();
}

void ADistrictMode::Advance(double Seconds)
{
    for (int32 I=0;I<3;++I)
    {
        People[I]->AdvanceSimulation(Seconds);
        const auto E=People[I]->GetEffects();
        if (!E.bIncapacitated) {Pace[I]+=E.Mobility*Seconds/60.;}
    }
    UpdateDisplay();
}

bool ADistrictMode::SaveCase(const FString& Slot)
{
    auto* Save=NewObject<UDistrictSave>();
    for (int32 I=0; I<3; ++I)
    {
        Save->Patients.Add(People[I]->CaptureSnapshot());
        Save->Progress.Add(Pace[I]);
    }
    Save->Protection=Armour;
    return UGameplayStatics::SaveGameToSlot(Save,Slot,0);
}

bool ADistrictMode::LoadCase(const FString& Slot)
{
    auto* Save=Cast<UDistrictSave>(UGameplayStatics::LoadGameFromSlot(Slot,0));
    if (!Save || Save->Patients.Num()!=3 || Save->Progress.Num()!=3 ||
        !(Save->Protection>=0 && Save->Protection<=1)) {return false;}
    auto* Probe=NewObject<UHumanPhysiologyComponent>();
    for (int32 I=0; I<3; ++I)
    {
        const auto& State=Save->Patients[I];
        if (State.State.Detail!=EHumanDetail(I) || State.bAutomatic || !Probe->RestoreSnapshot(State) ||
            !FMath::IsFinite(Save->Progress[I]) || Save->Progress[I]<0.) {return false;}
    }
    for (int32 I=0; I<3; ++I)
    {
        People[I]->RestoreSnapshot(Save->Patients[I]);
        Monitors[I]->ClearHistory();
        Pace[I]=Save->Progress[I];
    }
    Armour=Save->Protection;
    bPlaying=false;
    Pending=0;
    UpdateDisplay();
    return true;
}

void ADistrictMode::Tick(float Delta)
{
    Super::Tick(Delta);
    ++Frame;
    if (bSmoke)
    {
        if (Frame==60) { FScreenshotRequest::RequestScreenshot(TEXT("District.png"),false,false); }
        if (Frame==85)
        {
            UE_LOG(LogTemp,Display,TEXT("DISTRICT_CHECK %s"),bPass?TEXT("PASS"):TEXT("FAIL"));
            FPlatformMisc::RequestExitWithStatus(false,bPass?0:1);
        }
    }
    if (auto* PC=GetWorld()->GetFirstPlayerController())
    {
        if (PC->WasInputKeyJustPressed(EKeys::S))
        {
            Notice=SaveCase(TEXT("DistrictDemo_User"))?TEXT("Saved all three residents"):TEXT("Could not save");
        }
        if (PC->WasInputKeyJustPressed(EKeys::L))
        {
            Notice=LoadCase(TEXT("DistrictDemo_User"))?TEXT("Restored residents   /   Space to continue"):TEXT("No valid save found");
        }
        if (PC->WasInputKeyJustPressed(EKeys::SpaceBar)) {bPlaying=!bPlaying;}
        if (PC->WasInputKeyJustPressed(EKeys::R)) {StartCase();}
        if (PC->WasInputKeyJustPressed(EKeys::A))
        {
            Armour=Armour>=1.?0.:Armour+.25;
            StartCase();
        }
        if (PC->WasInputKeyJustPressed(EKeys::M))
        {
            Access=EHumanObservation((int32(Access)+1)%4);
            UpdateDisplay();
        }
        if (PC->WasInputKeyJustPressed(EKeys::T)) {Advance(600);}
        if (PC->WasInputKeyJustPressed(EKeys::H))
        {
            int32 Applied=0;
            for (const auto& P:People)
            {
                FHumanGameInput Heal;
                Heal.Sequence=P->GetLastSequence()+1;
                Heal.Action=EHumanAction::Heal;
                Heal.Points=25;
                Heal.TargetInjuryId=1;
                int32 Id;
                if (P->SubmitGameInput(Heal,Id)==EHumanResult::Applied) {++Applied;}
            }
            Notice=FString::Printf(TEXT("Game healing   /   +25 points   /   %d accepted"),Applied);
            UpdateDisplay();
        }
        if (PC->WasInputKeyJustPressed(EKeys::D))
        {
            int32 Duplicates=0;
            for (const auto& P:People)
            {
                int32 Id;
                if (P->SubmitGameInput(Crossing(Armour),Id)==EHumanResult::DuplicateOrOld) {++Duplicates;}
            }
            Notice=FString::Printf(TEXT("Resent event 1   /   %d duplicates ignored"),Duplicates);
        }
        if (PC->WasInputKeyJustPressed(EKeys::Escape)) {FPlatformMisc::RequestExit(false);}
    }
    if (bPlaying)
    {
        Pending+=Delta*60.;
        if (Pending>=3.) {Advance(Pending);Pending=0;}
        if (People[0]->GetPatientTime()>=3600.) {bPlaying=false;}
    }
}

bool ADistrictMode::CheckHost()
{
    bool Ok=true;
    // Aim for many Windows scheduling quanta even on the cheapest preset.
    constexpr int32 Counts[]={800000,250000,55000};
    FString Csv=TEXT("detail,seconds,walk,stamina,pain,loss_L,initial_L,pulse,site_count,events,patient_bytes,save_bytes,runs,thread_ms,wall_ms\n");
    for (int32 I=0; I<3; ++I)
    {
        const int32 Runs=Counts[I];
        auto* P=People[I].Get();
        P->ResetBody();
        int32 Calls=0, Id=0;
        auto Handle=P->ChangedNative.AddLambda([&](const FHumanChange& C){if (C.Event==TEXT("GameDamage")) {++Calls;}});
        const auto In=Crossing(.25);
        Ok&=P->SubmitGameInput(In,Id)==EHumanResult::Applied && Id==1;
        Ok&=P->SubmitGameInput(In,Id)==EHumanResult::DuplicateOrOld && Calls==1;
        P->ChangedNative.Remove(Handle);
        const auto S=P->CaptureSnapshot();
        UHumanPatientSave* Save=NewObject<UHumanPatientSave>();
        Save->Patient=S;
        FString Slot=FString::Printf(TEXT("DistrictTest_%s_%d"),*FGuid::NewGuid().ToString(),I);
        Ok&=UGameplayStatics::SaveGameToSlot(Save,Slot,0);
        auto* Read=Cast<UHumanPatientSave>(UGameplayStatics::LoadGameFromSlot(Slot,0));
        if (!Read) {return false;}
        P->ResetBody();
        Ok&=P->RestoreSnapshot(Read->Patient);
        Ok&=P->SubmitGameInput(In,Id)==EHumanResult::DuplicateOrOld && P->GetBodyState().Injuries.Num()==1;
        Ok&=UGameplayStatics::DeleteGameInSlot(Slot,0);
        auto* Monitor=Monitors[I].Get();
        Monitor->Observe(P,EHumanObservation::Hidden);
        Ok&=Monitor->VisibleChannels()==0;
        Monitor->Observe(P,EHumanObservation::FullModel);
        Ok&=Monitor->VisibleChannels()==(I==0?1:3);
        Monitor->Observe(P,EHumanObservation::Movement);
        Ok&=Monitor->VisibleChannels()==1;
        for (int32 Run=0;Run<100;++Run) { P->RestoreSnapshot(S); P->AdvanceSimulation(600); }
        const double Start=FPlatformTime::Seconds(), CPU=ThreadSeconds();
        for (int32 Run=0;Run<Runs;++Run)
        {
            Ok&=P->RestoreSnapshot(S);
            P->AdvanceSimulation(600);
        }
        const double Cost=ThreadSeconds()-CPU, Wall=FPlatformTime::Seconds()-Start;
        const auto B=P->GetBodyState();
        const auto E=P->GetEffects();
        const auto V=P->GetVitals();
        Ok&=CPU>=0. && Cost>0. && E.Detail==EHumanDetail(I) && FMath::IsNearlyEqual(B.SimulatedSeconds,600.,1.e-6)
            && B.Injuries.Num()==1 && E.Mobility<1 && E.Mobility>0 && E.bHasCirculation==(I!=0)
            && (I==0?B.TotalBloodLostLitres==0.:B.TotalBloodLostLitres>.03);
        Save->Patient=P->CaptureSnapshot();
        TArray<uint8> Bytes;
        Ok&=UGameplayStatics::SaveGameToMemory(Save,Bytes);
        const auto Cell=[I](double X){return I==0?FString(TEXT("NA")):FString::Printf(TEXT("%.6f"),X);};
        Csv+=FString::Printf(TEXT("%s,600,%.6f,%.6f,%.6f,%s,%s,%s,%d,%d,%lld,%d,%d,%.4f,%.4f\n"),
            Tier(I),E.Mobility,E.StaminaCapacity,E.Pain,*Cell(B.TotalBloodLostLitres),*Cell(B.InitialLossLitres),
            *Cell(V.PulseBpm),B.Injuries.Num(),P->GetTimeline().Num(),P->GetPatientBytes(),Bytes.Num(),Runs,Cost*1000.,Wall*1000.);
    }
    const auto Dir=FPaths::ProjectSavedDir()/TEXT("District");
    IFileManager::Get().MakeDirectory(*Dir,true);
    return FFileHelper::SaveStringToFile(Csv,*(Dir/TEXT("comparison.csv")),FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM) && Ok;
}
