#include "PhysiologyLabGameMode.h"
#include "HumanPhysiologyComponent.h"
#include "Animation/SkeletalMeshActor.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/World.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/GameViewportClient.h"
#include "Misc/FileHelper.h"
#include "Framework/Application/SlateApplication.h"
#include "UnrealClient.h"

namespace
{
    constexpr int32 Warmup=80, Frames=300;
    const int32 Counts[]={1,2,10};
    const TCHAR* LevelNames[]={TEXT("Simple"),TEXT("Standard"),TEXT("Detailed")};

    FString Columns()
    {
        return TEXT("mode,detail,patients,width,height,frames,wall_s,sim_s,sim_rate,fps_or_batches_s,p50_ms,p95_ms,p99_ms,max_ms,peak_working_mib\n");
    }
    FString Result(const TCHAR* Mode,int32 Level,int32 Count,FIntPoint Size,TArray<double>& Times,double Sim,uint64 Memory)
    {
        Times.Sort();
        double Sec=0.;
        for (double Ms:Times) { Sec+=Ms*.001; }
        auto At=[&](double Q){ return Times[FMath::CeilToInt(Q*Times.Num())-1]; };
        return FString::Printf(TEXT("%s,%s,%d,%d,%d,%d,%.6f,%.6f,%.3f,%.2f,%.6f,%.6f,%.6f,%.6f,%.1f\n"),
            Mode,LevelNames[Level],Count,Size.X,Size.Y,Times.Num(),Sec,Sim,Sim/Sec,Times.Num()/Sec,
            At(.5),At(.95),At(.99),Times.Last(),double(Memory)/1048576.);
    }
    void WriteProfile(const TCHAR* Name,const FString& Rows)
    {
        if (!FFileHelper::SaveStringToFile(Rows,*(FPaths::ProjectSavedDir()/Name),FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM))
        {UE_LOG(LogTemp,Error,TEXT("Cannot write %s"),Name);}
        else {UE_LOG(LogTemp,Display,TEXT("Profile complete %s\n%s"),Name,*Rows);}
    }
    void PrimeBody(UHumanPhysiologyComponent* Body,int32 Level)
    {
        Body->ConfigureClock(false,1.);
        Body->StartingDetail=EHumanDetail(Level);
        Body->ResetBody();
        Body->ApplyInjury(EHumanRegion::LeftArm,EHumanInjury::Laceration,.78,1.2);
    }
    void CaptureLab(const FString& File)
    {
        FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir()/File,true,false);
    }
}

void APhysiologyLabGameMode::Headless()
{
    // No scene, renderer, monitor, auto-ticks or writes in the timed section.
    FString Rows=Columns();
    for (int32 Count:{1,10,100})
    {
        while(ProfilePatients.Num()<Count)
        {
            auto* Body=NewObject<UHumanPhysiologyComponent>(this);
            AddInstanceComponent(Body);
            Body->RegisterComponent();
            ProfilePatients.Add(Body);
        }
        for (int32 Level=0;Level<3;++Level)
        {
            TArray<double> Times;
            Times.Reserve(1000);
            for (auto& Body:ProfilePatients) { PrimeBody(Body,Level); }
            uint64 Memory=0;
            for (int32 N=-100;N<1000;++N)
            {
                const double T=FPlatformTime::Seconds();
                for (auto& Body:ProfilePatients) {Body->AdvanceSimulation(.25); Body->GetEffects();}
                const double Ms=(FPlatformTime::Seconds()-T)*1000;
                if (N>=0) {Times.Add(Ms);}
                if (N%50==0) {Memory=FMath::Max<uint64>(Memory,FPlatformMemory::GetStats().UsedPhysical);}
            }
            Rows+=Result(TEXT("headless"),Level,Count,FIntPoint(0,0),Times,250.,Memory);
        }
    }
    WriteProfile(TEXT("Headless.csv"),Rows);
    SetActorTickEnabled(false);
    FPlatformMisc::RequestExit(false);
}

void APhysiologyLabGameMode::BeginProfile()
{
    ProfileResults=Columns();
    Responder->SetActorHiddenInGame(true);
    for (auto& Subject:Subjects) {Subject.Actor->SetActorHiddenInGame(true);}
    Camera->GetCameraComponent()->SetFieldOfView(62);
    Camera->SetActorLocationAndRotation(FVector(-700,0,192),FRotator::ZeroRotator);
    GetWorld()->GetFirstPlayerController()->SetViewTarget(Camera);
}

void APhysiologyLabGameMode::RunProfile()
{
    if (ProfileIndex>=9) {return;}
    const int32 Count=Counts[ProfileIndex/3], Level=ProfileIndex%3;
    if (!ProfileFrame)
    {
        while (ProfileActors.Num()<Count)
        {
            auto* Actor=GetWorld()->SpawnActor<ASkeletalMeshActor>();
            auto* Mesh=Actor->GetSkeletalMeshComponent();
            Mesh->SetMobility(EComponentMobility::Movable);
            Mesh->SetSkeletalMesh(QuinnAsset.Get());
            Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            SetClip(*Mesh,Idle);
            auto* Body=NewObject<UHumanPhysiologyComponent>(Actor);
            Actor->AddInstanceComponent(Body);
            Body->RegisterComponent();
            ProfileActors.Add(Actor);
            ProfilePatients.Add(Body);
        }
        Camera->SetActorLocation(FVector(Count==10?-700:-430,0,Count==10?192:94));
        for (int32 I=0;I<Count;++I)
        {
            const double Y=Count==1?0.:Count==2?(I?84.:-84.):(I%5-2)*121.;
            ProfileActors[I]->SetActorLocationAndRotation(FVector(I>=5?90.:0.,Y,I>=5?197.:0.),FRotator(0,90,0));
            PrimeBody(ProfilePatients[I],Level);
        }
        ProfileTimes.Reset(Frames);
        ProfileMemory=0;
        ProfileTime=0.;
    }
    if (ProfileFrame==15 && !Level) {CaptureLab(FString::Printf(TEXT("Patients%d.png"),Count));}
    const double Now=FPlatformTime::Seconds();
    const double Delta=GetWorld()->GetDeltaSeconds();
    if (ProfileFrame>=Warmup)
    {
        ProfileTimes.Add(1000*(Now-ProfileLast));
        ProfileTime+=Delta;
        if (!(ProfileFrame%30)) {ProfileMemory=FMath::Max<uint64>(ProfileMemory,FPlatformMemory::GetStats().UsedPhysical);}
    }
    ProfileLast=Now;
    for (auto& Body:ProfilePatients) {Body->AdvanceSimulation(Delta); Body->GetEffects();}
    if (++ProfileFrame<Warmup+Frames) {return;}
    const FIntPoint Size=GetWorld()->GetGameViewport()->Viewport->GetSizeXY();
    ProfileResults+=Result(TEXT("visible"),Level,Count,Size,ProfileTimes,ProfileTime,ProfileMemory);
    ProfileFrame=0;
    if (++ProfileIndex==9)
    {
        WriteProfile(TEXT("Visible.csv"),ProfileResults);
        FPlatformMisc::RequestExit(false);
    }
}


void APhysiologyLabGameMode::ProfilePair()
{
    // Real guided scene, both monitors and the responder. Measure time between ticks, including Slate and render pacing.
    if (ProfileFrame<0) {return;}
    if (!ProfileFrame) {StartCore(1);}
    if (!Trial.Active() || bDebrief)
    {
        UE_LOG(LogTemp,Error,TEXT("Pair benchmark stopped early"));
        ProfileFrame=-1;
        FPlatformMisc::RequestExitWithStatus(false,1);
        return;
    }
    const double Now=FPlatformTime::Seconds();
    if (SceneSeconds>=1.5)
    {
        if (ProfileTimes.IsEmpty()) {ProfileTime=SceneSeconds-GetWorld()->GetDeltaSeconds();}
        ProfileTimes.Add((Now-ProfileLast)*1000.);
        if (ProfileFrame%20==0) {ProfileMemory=FMath::Max<uint64>(ProfileMemory,FPlatformMemory::GetStats().UsedPhysical);}
        if (SceneSeconds-ProfileTime>=8.0)
        {
            WriteProfile(TEXT("Pair.csv"),Columns()+Result(TEXT("guided"),2,2,GetWorld()->GetGameViewport()->Viewport->GetSizeXY(),
                ProfileTimes,SceneSeconds-ProfileTime,ProfileMemory));
            ProfileFrame=-1;
            FinishCore();
            FPlatformMisc::RequestExit(false);
            return;
        }
    }
    ++ProfileFrame;
    ProfileLast=Now;
}

void APhysiologyLabGameMode::CoreSmoke()
{
    // Drive Slate itself, including while the world clock is stopped.
    auto Press=[](FKey Key){
        FKeyEvent Event(Key,FModifierKeysState(),0,false,0,0);
        FSlateApplication::Get().ProcessKeyDownEvent(Event);
        FSlateApplication::Get().ProcessKeyUpEvent(Event);
    };
    static int32 RunIndex=0, N=0;
    static bool Queued=false, SeenTeam=false, SawPause=false;
    static double PausedAt=0;
    const FKey Starts[]={EKeys::One,EKeys::Two,EKeys::Three};
    const FKey OptionsKeys[]={EKeys::Q,EKeys::W,EKeys::E};
    const int32 Kind=RunIndex%3;
    if (RunIndex>=6) {return;}
    ++N;
    auto Fail=[this](const TCHAR* Why){
        UE_LOG(LogTemp,Error,TEXT("Core check failed %s / %s / %s"),Why,*CoreStatus(),*Trial.SaveError);
        bCoreSmoke=false;
        FPlatformMisc::RequestExitWithStatus(false,1);
    };
    if (N>6000) {Fail(TEXT("timeout"));return;}
    if (bLibrary)
    {
        if (N==20 && !RunIndex) {CaptureLab(TEXT("Cases.png"));}
        if (N==25 && RunIndex>=3) {Press(OptionsKeys[Kind]);}
        if (N==26 && RunIndex==3) {Press(EKeys::X);}
        if (N==32)
        {
            Press(Starts[Kind]);
            if (!Trial.Active() || CoreCase!=Kind || Options[Kind]!=RunIndex/3) {Fail(TEXT("launch"));return;}
            N=0;
            Queued=SeenTeam=SawPause=false;
        }
        return;
    }
    if (bDebrief)
    {
        if (!Trial.bSaved || Trial.Status!=LabTrial::EStatus::Completed || !SawPause ||
            (Kind && !SeenTeam) || Trial.Tracks[0].Samples.IsEmpty() || Trial.Tracks[1].Samples.IsEmpty() ||
            !FMath::IsNearlyEqual(Elapsed[0],Elapsed[1],.001) || !FMath::IsNearlyEqual(Elapsed[0],TrialMinutes*60.,.001))
        {Fail(TEXT("endpoint"));return;}
        if (Kind==0 && (Trial.Tracks[0].Fall.Hits.IsEmpty() || Trial.Tracks[1].Fall.Hits.IsEmpty() ||
            Trial.Tracks[0].Fall.bFallback || Trial.Tracks[1].Fall.bFallback ||
            Trial.Tracks[0].Impulse<=0. || Trial.Tracks[1].Impulse<=0.))
        {Fail(TEXT("missing impact evidence"));return;}
        if (!ProfileFrame) {CaptureLab(FString::Printf(TEXT("Review%d.png"),RunIndex));}
        if (++ProfileFrame==12)
        {
            UE_LOG(LogTemp,Display,TEXT("Core check %d passed %s elapsed %.3f B %.3f"),RunIndex,*Trial.Id,Elapsed[0],Elapsed[1]);
            Press(EKeys::PageDown);
            Press(EKeys::Escape);
            if (!bLibrary) {Fail(TEXT("library"));return;}
            ProfileFrame=N=0;
            if (FParse::Param(FCommandLine::Get(),TEXT("CheckFirstFall")))
            {
                UE_LOG(LogTemp,Display,TEXT("Both measured contacts verified"));
                bCoreSmoke=false;
                FPlatformMisc::RequestExit(false);
                return;
            }
            if (++RunIndex==6)
            {
                UE_LOG(LogTemp,Display,TEXT("All six core checks passed"));
                FPlatformMisc::RequestExit(false);
            }
        }
        return;
    }
    if (!Queued && N==10) {Press(EKeys::SpaceBar); PausedAt=SceneSeconds;}
    if (!Queued && N==18)
    {
        if (bRunning || SceneSeconds!=PausedAt) {Fail(TEXT("pause"));return;}
        SawPause=true;
        Press(EKeys::SpaceBar);
        Press(EKeys::A);
        Press(EKeys::V);
    }
    if (!Queued && N==35 && !Kind) { CaptureLab(FString::Printf(TEXT("Fall%d.png"),RunIndex)); }
    if (bResponding && !SeenTeam && CareSeconds>1.2)
    {
        SeenTeam=true;
        CaptureLab(FString::Printf(TEXT("Care%d.png"),RunIndex));
    }
    if (!Queued && CanTreat() && (!Kind || (bAutoSent && SeenTeam)))
    {
        Queued=true;
        CaptureLab(FString::Printf(TEXT("Run%d.png"),RunIndex));
        N=0;
    }
    if (Queued && N==20) {Press(EKeys::F);}
}
