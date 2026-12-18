#include "DistrictDemo.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/World.h"

void ADistrictHUD::DrawHUD()
{
    Super::DrawHUD();
    auto* Mode=GetWorld()->GetAuthGameMode<ADistrictMode>();
    if (!Canvas || !Mode || !GEngine || Mode->People.Num()!=3) {return;}
    const double S=FMath::Min(Canvas->SizeX/1280.,Canvas->SizeY/760.);
    const double X=(Canvas->SizeX-S*1280)*.5,Y=(Canvas->SizeY-S*760)*.5;
    const FLinearColor Base(.009f,.017f,.031f), Ink(.81f,.91f,.99f), Muted(.33f,.49f,.65f), Rail(.047f,.091f,.15f);
    const FLinearColor Accent[]={FLinearColor(.19f,.8f,.68f),FLinearColor(.21f,.62f,1.f),FLinearColor(1.f,.53f,.22f)};
    const auto Box=[&](double L,double T,double W,double H,FLinearColor Color)
    {
        DrawRect(Color,X+S*L,Y+S*T,W*S,H*S);
    };
    const auto Text=[&](double L,double T,const FString& Label,double Size,FLinearColor Color)
    {
        DrawText(Label,Color,X+S*L,Y+S*T,GEngine->GetMediumFont(),S*Size,false);
    };
    const auto Line=[&](double A,double B,double C,double D,FLinearColor Color,double Width)
    {
        DrawLine(X+S*A,Y+S*B,X+S*C,Y+S*D,Color,S*Width);
    };
    DrawRect(Base,0,0,Canvas->SizeX,Canvas->SizeY);
    Text(44,23,TEXT("HUMAN PHYSIOLOGY     /     PORTABLE BETA     +     0.3"),.97,Accent[0]);
    Text(42,48,TEXT("Crosswalk  /  same event, three models"),2.04,Ink);
    const int32 T=int32(Mode->People[0]->GetPatientTime());
    Text(1003,29,Mode->bPlaying?TEXT("RUNNING    60x"):TEXT("PAUSED"),1,Accent[0]);
    Text(1002,51,FString::Printf(TEXT("%02d:%02d   sim"),T/60,T%60),1.8,Ink);
    Box(42,104,1196,56,Rail);
    Text(61,122,Mode->Notice,1.07,Ink);
    Text(744,122,FString::Printf(TEXT("Armour   %.0f%%"),Mode->Armour*100),1.07,Ink);
    const TCHAR* Views[]={TEXT("Hidden"),TEXT("Movement"),TEXT("Pulse"),TEXT("Full model")};
    Text(978,122,FString(TEXT("View    /    "))+Views[int32(Mode->Access)],1.07,Ink);
    for (int32 I=0;I<3;++I)
    {
        const double L=42+404*I;
        const auto& Color=Accent[I];
        Box(L,183,388,438,FLinearColor(.018f,.036f,.063f));
        Box(L,183,388,3,Color);
        const TCHAR* Labels[]={TEXT("Simple"),TEXT("Standard"),TEXT("Detailed")};
        const TCHAR* Subs[]={TEXT("Function and recovery"),TEXT("Circulation and temperature"),TEXT("Wound and chest progression")};
        Text(L+20,201,Labels[I],1.68,Color);
        Text(L+20,236,Subs[I],1.02,Muted);
        const auto E=Mode->People[I]->GetEffects();
        const bool Shown=Mode->Access!=EHumanObservation::Hidden;
        const bool Full=Mode->Access==EHumanObservation::FullModel;
        Box(L+20,280,348,63,Base);
        for (int32 Stripe=0;Stripe<12;++Stripe) {Box(L+31+29*Stripe,290,12,43,Rail);}
        if (Shown)
        {
            const double Px=L+32+FMath::Fmod(Mode->Pace[I],10.)*32.;
            const double A=FMath::Sin(Mode->Pace[I]*17.)*8.;
            Line(Px+1,305,Px,319,Color,7);
            for (double Side : {-1.,1.})
            {
                const double Step=Side*A;
                Line(Px,308,Px-Step*.65-1,314,Color,3);
                Line(Px-Step*.65-1,314,Px-Step+3,317,Color,3);
                Line(Px,318,Px+Step*.5+2,325,Color,4);
                Line(Px+Step*.5+2,325,Px+Step,332,Color,4);
                Line(Px+Step-1,332,Px+Step+4,332,Color,2);
            }
            for (int32 J=-4;J<=4;++J)
            {
                const double W=FMath::Sqrt(20.-J*J);
                Line(Px+1-W,298+J,Px+1+W,298+J,Color,1.5);
            }
        }
        Text(L+21,362,Shown?FString::Printf(TEXT("Mobility   %.0f%%"),100*E.Mobility):TEXT("Readings hidden"),1.2,Ink);
        if (Full) {Text(L+207,365,FString::Printf(TEXT("Stamina   %.0f%%"),100*E.StaminaCapacity),1.,Ink);}
        Box(L+20,400,348,5,Rail);
        if (Shown) {Box(L+20,400,348*E.Mobility,5,Color);}
        Mode->Monitors[I]->DrawTrends(Canvas,{X+(L+20)*S,Y+425*S},{348*S,112*S});
        Text(L+20,567,Full?(E.bHasCirculation?FString::Printf(TEXT("%.1f mL lost   /   %d bpm"),
            Mode->People[I]->GetBodyState().TotalBloodLostLitres*1000,Mode->People[I]->GetVitals().PulseBpm):
            FString(TEXT("No circulation model"))):FString(TEXT("Model details hidden")),1.05,Muted);
    }
    Text(44,650,TEXT("[Space] Pause    [T] +10 min    [H] Heal    [A] Armour + restart    [D] Resend event    [M] View    [S] Save    [L] Load    [R] Restart    [Esc] Quit"),1.06,Ink);
    Text(44,706,TEXT("Synthetic case    /    Walking markers show relative pace. Game rules have no clinical validation."),1.,Muted);
}
