#include "HumanMonitorComponent.h"
#include "HumanPhysiologyComponent.h"
#include "Engine/Engine.h"
#include "Engine/Canvas.h"
#include "Modules/ModuleManager.h"

IMPLEMENT_MODULE(FDefaultModuleImpl, HumanMonitor)

void UHumanMonitorComponent::ClearHistory()
{
    Samples.Reset();
    Source.Reset();
    Mode=EHumanObservation::Hidden;
}

int32 UHumanMonitorComponent::VisibleChannels() const
{
    return Source.IsValid() ? int32(Mode) : 0;
}

void UHumanMonitorComponent::Observe(UHumanPhysiologyComponent* Patient, EHumanObservation Access)
{
    if (!IsValid(Patient) || Access==EHumanObservation::Hidden || Access>EHumanObservation::FullModel)
    { ClearHistory(); return; }
    const auto E=Patient->GetEffects();
    if (!E.bHasCirculation) {Access=EHumanObservation::Movement;}
    const double T=Patient->GetPatientTime();
    if (Source.Get()!=Patient || Mode!=Access || (Samples.Num() && T<Samples.Last().Time)) { ClearHistory(); }
    Mode=Access;
    Source=Patient;
    const FSample Point{T, E.Mobility*100, Access>=EHumanObservation::Pulse?double(Patient->GetVitals().PulseBpm):0.,
        Access==EHumanObservation::FullModel?Patient->GetBloodLitres():0.};
    if (Samples.Num() && Samples.Last().Time==T) { Samples.Last()=Point; return; }
    if (Samples.Num()==180) {Samples.RemoveAt(0,1,EAllowShrinking::No);}
    Samples.Add(Point);
}

void UHumanMonitorComponent::DrawTrends(UCanvas* Canvas,FVector2D Origin,FVector2D Size)
{
    const int32 Count=VisibleChannels();
    if (!Canvas || !GEngine || !Samples.Num() || !Count || Size.X<160 || Size.Y<Count*14) {return;}
    const FLinearColor Colors[]={FLinearColor(.15f,.81f,.6f), FLinearColor(1.f,.52f,.2f), FLinearColor(.28f,.65f,1.f)};
    const double Start=Samples[0].Time;
    const double Span=FMath::Max(.001,Samples.Last().Time-Start);
    const double Row=Size.Y/Count;
    for (int32 I=0;I<Count;++I)
    {
        const auto& Last=Samples.Last();
        const FString Label=I==0 ? FString::Printf(TEXT("Walk  %.0f%%"),Last.Walk) :
            I==1 ? FString::Printf(TEXT("Pulse  %.0f bpm"),Last.Pulse) : FString::Printf(TEXT("Blood  %.2f L"),Last.Volume);
        const double Y=Origin.Y+Row*I;
        Canvas->K2_DrawText(GEngine->GetMediumFont(),Label,{Origin.X,Y+Row*.5-8},{1,1},Colors[I]);
        const double X=Origin.X+111;
        Canvas->K2_DrawLine({X,Y+Row-2},{Origin.X+Size.X,Y+Row-2},1,FLinearColor(.08f,.13f,.2f));
        const auto Value=[I](const FSample& P){return I==0?P.Walk:I==1?P.Pulse:P.Volume;};
        const double Range=I==0?100.:I==1?160.:FMath::Max(6.,Samples[0].Volume);
        FVector2D Prev=FVector2D::ZeroVector;
        for (int32 J=0;J<Samples.Num();++J)
        {
            const FVector2D Point(X+(Size.X-111)*(Samples[J].Time-Start)/Span,
                Y+3+(Row-6)*(1.-FMath::Clamp(Value(Samples[J])/Range,0.,1.)));
            if (J) { Canvas->K2_DrawLine(Prev,Point,2,Colors[I]); }
            Prev=Point;
        }
        Canvas->K2_DrawLine(Prev-FVector2D(2,0),Prev+FVector2D(2,0),4,Colors[I]);
    }
}
