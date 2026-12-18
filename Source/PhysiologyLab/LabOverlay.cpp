#include "PhysiologyLabGameMode.h"

#include "Animation/SkeletalMeshActor.h"
#include "Camera/CameraActor.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "HumanPhysiologyComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Rendering/DrawElements.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Input/SComboButton.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/Layout/SWrapBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SLeafWidget.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"

namespace
{
    const FLinearColor Ink(0.015f, 0.025f, 0.044f, 0.985f);
    const FLinearColor Cool(0.60f, 0.72f, 0.84f);
    const FLinearColor Mint(0.26f, 0.93f, 0.79f);
    const FLinearColor Alarm(1.0f, 0.25f, 0.24f);
    const FLinearColor Red(1.0f, 0.015f, 0.02f);
    const FLinearColor Paper(0.90f, 0.95f, 1.0f);
    const TCHAR* Stages[] = {TEXT("First aid"), TEXT("Paramedic"), TEXT("ER trauma"), TEXT("Surgery")};
    const TCHAR* Landings[] = {TEXT("Feet first"), TEXT("Left side"), TEXT("Back first")};

    TSharedRef<STextBlock> Copy(TAttribute<FText> Text, int32 Size = 10, FLinearColor Color = Paper, bool bBold = false)
    {
        return SNew(STextBlock).Text(MoveTemp(Text)).ColorAndOpacity(Color).AutoWrapText(true)
            .Font(FCoreStyle::GetDefaultFontStyle(bBold ? TEXT("Bold") : TEXT("Regular"), Size));
    }

    TSharedRef<SBorder> Panel(TSharedRef<SWidget> Content, FMargin Padding)
    {
        return SNew(SBorder).Padding(Padding).BorderImage(FCoreStyle::Get().GetBrush(TEXT("WhiteBrush")))
            .BorderBackgroundColor(Ink)[Content];
    }

    TSharedRef<SButton> Action(TAttribute<FText> Text, TFunction<void()> Execute, bool bPrimary = false)
    {
        static const FButtonStyle Flat = []
        {
            const FSlateBrush White = *FCoreStyle::Get().GetBrush(TEXT("WhiteBrush"));
            FButtonStyle Style;
            Style.SetNormal(White).SetHovered(White).SetPressed(White);
            return Style;
        }();
        return SNew(SButton).ButtonStyle(&Flat).HAlign(HAlign_Center).VAlign(VAlign_Center).ContentPadding(FMargin(9, 6))
            .ButtonColorAndOpacity(bPrimary ? Mint : FLinearColor(0.057f, 0.094f, 0.144f))
            .OnClicked_Lambda([Execute = MoveTemp(Execute)]
            {
                Execute();
                return FReply::Handled();
            })
            [
                SNew(STextBlock).Text(MoveTemp(Text))
                .Font(FCoreStyle::GetDefaultFontStyle(TEXT("Bold"), 10))
                .ColorAndOpacity(bPrimary ? Ink : Paper)
            ];
    }
}

class SLabView final : public SLeafWidget
{
public:
    SLATE_BEGIN_ARGS(SLabView) {}
        SLATE_ARGUMENT(APhysiologyLabGameMode*, Lab)
    SLATE_END_ARGS()

    void Construct(const FArguments& Args)
    {
        Lab = Args._Lab;
        SetCanTick(true);
        SetClipping(EWidgetClipping::ClipToBounds);
        ForceVolatile(true);
    }
    virtual FVector2D ComputeDesiredSize(float) const override { return FVector2D(240, 190); }
    virtual void Tick(const FGeometry& Geometry, double Time, float Delta) override
    {
        if (!Lab.IsValid()) { return; }
        const FVector2D Size = Geometry.GetLocalSize();
        Lab->PanelWidth = (Lab->bShowMonitor ? Lab->MonitorWidth : 0.0) + (Lab->bShowRecords ? Lab->RecordWidth : 0.0);
        Lab->ViewSize = FVector2D(Size.X + Lab->PanelWidth, Size.Y);
        if (!Lab->bRunning) { Lab->AimCamera(true); }
    }
    virtual FReply OnMouseButtonDown(const FGeometry& Geometry, const FPointerEvent& Event) override
    {
        if (Lab.IsValid() && Event.GetEffectingButton()==EKeys::LeftMouseButton && !Lab->Monitor.Restricted())
        {
            const FVector2D P=Geometry.AbsoluteToLocal(Event.GetScreenSpacePosition());
            for (const auto& Target : Targets)
            {
                if (FVector2D::Distance(P,Target.Point)<19. || Target.Label.ContainsPoint(P))
                {
                    Lab->SelectSite(Target.Patient,Target.Site);
                    return FReply::Handled();
                }
            }
        }
        bPan = Event.GetEffectingButton() == EKeys::RightMouseButton;
        return FReply::Handled().CaptureMouse(SharedThis(this));
    }
    virtual FReply OnMouseButtonUp(const FGeometry&, const FPointerEvent&) override
    {
        return FReply::Handled().ReleaseMouseCapture();
    }
    virtual FReply OnMouseMove(const FGeometry&, const FPointerEvent& Event) override
    {
        if (!HasMouseCapture() || !Lab.IsValid()) { return FReply::Unhandled(); }
        const FVector2D Delta = Event.GetCursorDelta();
        if (bPan)
        {
            const FRotator Rotation = Lab->Camera->GetActorRotation();
            Lab->Pan += Rotation.RotateVector({0, -Delta.X, Delta.Y}) * Lab->Zoom * 0.53;
        }
        else
        {
            Lab->Yaw -= Delta.X * 0.38;
            Lab->Pitch = FMath::Clamp(Lab->Pitch + Delta.Y * 0.3, -5.0, 65.0);
        }
        Lab->AimCamera(true);
        return FReply::Handled();
    }
    virtual FReply OnMouseWheel(const FGeometry&, const FPointerEvent& Event) override
    {
        if (Lab.IsValid())
        {
            Lab->Zoom = FMath::Clamp(Lab->Zoom * FMath::Pow(0.86, Event.GetWheelDelta()), 0.25, 3.5);
            Lab->AimCamera(true);
        }
        return FReply::Handled();
    }

    virtual int32 OnPaint(const FPaintArgs&, const FGeometry& Geometry, const FSlateRect&,
        FSlateWindowElementList& Elements, int32 Layer, const FWidgetStyle&, bool) const override
    {
        Targets.Reset();
        if (!Lab.IsValid() || Lab->Monitor.Restricted()) { return Layer; }
        auto* PC = Lab->GetWorld()->GetFirstPlayerController();
        if (!PC) { return Layer; }
        int32 W = 0, H = 0;
        PC->GetViewportSize(W, H);
        if (W <= 0 || H <= 0) { return Layer; }
        const FVector2D Area = Geometry.GetLocalSize();
        if (Area.X < 215 || Area.Y < 205) { return Layer; }
        const auto Project = [&](FVector Point, FVector2D& Location)
        {
            if (!PC->ProjectWorldLocationToScreen(Point, Location)) { return false; }
            Location.X *= Lab->ViewSize.X / W;
            Location.Y *= Area.Y / H;
            return Location.X >= 0 && Location.X < Area.X && Location.Y >= 0 && Location.Y < Area.Y;
        };
        const auto Line = [&](TArray<FVector2D> Points, FLinearColor Color, float Thickness)
        {
            FSlateDrawElement::MakeLines(Elements, Layer + 1, Geometry.ToPaintGeometry(), Points,
                ESlateDrawEffect::None, Color, true, Thickness);
        };
        const auto Box = [&](FVector2D Origin, FVector2D Size, FLinearColor Color)
        {
            FSlateDrawElement::MakeBox(Elements, Layer + 2, Geometry.ToPaintGeometry(Size, FSlateLayoutTransform(Origin)),
                FCoreStyle::Get().GetBrush(TEXT("WhiteBrush")), ESlateDrawEffect::None, Color);
        };
        const auto TextAt = [&](FVector2D Origin, const FString& Text, FLinearColor Color, int32 Size)
        {
            FSlateDrawElement::MakeText(Elements, Layer + 3, Geometry.ToPaintGeometry(FVector2D(210, 25),
                FSlateLayoutTransform(Origin)), Text, FCoreStyle::GetDefaultFontStyle(TEXT("Bold"), Size), ESlateDrawEffect::None, Color);
        };
        int32 LabelIndex = 0;
        for (int32 Index = 0; Index < 2; ++Index)
        {
            const auto& Subject = Lab->Subjects[Index];
            if (Lab->bShowSurface && (Lab->bWide || Lab->Selected==Index))
            {
                for (const auto& Deposit : Lab->Trial.Tracks[Index].Surface.Cells)
                {
                    const double Radius=FMath::Clamp(8.+FMath::Sqrt(Deposit.Litres)*35,8.,44.);
                    TArray<FVector2D> Ring;
                    for (int32 N=0;N<=36;++N)
                    {
                        FVector2D P;
                        const double A=N*UE_TWO_PI/36.;
                        if (Project(Deposit.Point+FVector(Radius*FMath::Cos(A),Radius*FMath::Sin(A),0),P)) { Ring.Add(P); }
                    }
                    const FLinearColor Amber(.96f,.65f,.22f,.85f);
                    if (Ring.Num()==37) {Line(Ring,Amber,3);}
                    FVector2D P;
                    if (Project(Deposit.Point,P))
                    {
                        const FVector2D At=P+FVector2D(15,28);
                        Box(At,{106,22},Ink);
                        TextAt(At+FVector2D(6,3),FString::Printf(TEXT("%.1f mL  /  floor"),Deposit.Litres*1000),Amber,9);
                    }
                }
            }
            if (Lab->bWide)
            {
                FVector2D Title;
                if (Project(Subject.Actor->GetSkeletalMeshComponent()->GetSocketLocation(TEXT("pelvis")) + FVector(0, 0, 116), Title))
                {
                    const FVector2D P(Title.X - 62, FMath::Max(92.0, Title.Y));
                    Box(P, {131, 24}, Ink);
                    TextAt(P + FVector2D(7, 4), Index==0 ? Lab->PatientName(0).ToUpper()+TEXT(" / A") : FString(TEXT("QUINN / B")), Mint, 10);
                }
            }
            if (!Subject.bContact || (!Lab->bWide && Index != Lab->Selected)) { continue; }
            const auto Body = Subject.Body->GetBodyState();
            const bool bCold = Lab->CaseIndex == 1 && Body.CoreTemperatureC < 36.8;
            for (int32 Idx = 0; Idx < Body.Injuries.Num() + int32(bCold); ++Idx)
            {
                if (!bCold && (!Subject.LocalCase.Injuries.IsValidIndex(Idx) || Body.Injuries[Idx].HealingFraction >= 1.0)) { continue; }
                FVector2D Point;
                const FVector Site = bCold ? Subject.Actor->GetSkeletalMeshComponent()->GetSocketLocation(TEXT("spine_04"))
                    : Lab->InjuryPoint(Index, Subject.LocalCase.Injuries[Idx]);
                if ((!Lab->bShowPins && !bCold) || !Project(Site, Point)) { continue; }
                const FLinearColor Color = bCold ? FLinearColor(0.10f, 0.66f, 1.0f) : Red;
                const double Pulse = 0.5 + 0.5 * FMath::Sin(FPlatformTime::Seconds() * 3.5);
                const double Severity = bCold ? 0.8 : Body.Injuries[Idx].Severity * (1.0 - Body.Injuries[Idx].HealingFraction);
                const double Spread = FMath::Clamp((0.85 + Severity * 0.44 + Pulse * 0.18) / FMath::Sqrt(Lab->Zoom), 0.75, 2.4);
                for (int32 Ring = 1; Ring <= 8; ++Ring)
                {
                    FLinearColor Glow = Color;
                    Glow.A = (0.075f + (8 - Ring) * 0.04f) * (0.8 + 0.2 * Pulse);
                    const double Radius = Ring * 2.55 * Spread;
                    TArray<FVector2D> Halo;
                    for (int32 Step = 0; Step <= 24; ++Step)
                    {
                        const double A = Step * UE_TWO_PI / 24.0;
                        Halo.Add(Point + Radius * FVector2D(FMath::Cos(A), FMath::Sin(A)));
                    }
                    Line(Halo, Glow, 5.5f * Spread);
                }
                TArray<FVector2D> Circle;
                for (int32 Step = 0; Step <= 32; ++Step)
                {
                    const double Theta = Step * UE_TWO_PI / 32.0;
                    Circle.Add(Point + 10.0 * FVector2D(FMath::Cos(Theta), FMath::Sin(Theta)));
                }
                Line(Circle, FLinearColor::White, 1.6f);
                if (Index != Lab->Selected) { continue; }
                const bool bLeft = (LabelIndex % 2 == 0);
                const double Width = FMath::Min(188.0, Area.X * 0.43);
                const double Inset = FMath::Max(14.0, Area.X * 0.25 - Width * 0.6);
                const double X = bLeft ? Inset : Area.X - Width - Inset;
                const double Y = FMath::Clamp(Area.Y * 0.31 + LabelIndex * 68.0, 95.0, FMath::Max(99.0, Area.Y - 152));
                const FVector2D Anchor(bLeft ? X + Width : X, Y + 23);
                const FVector2D Direction = (Point - Anchor).GetSafeNormal();
                const FVector2D Tip = Point - Direction * 12;
                const FVector2D Perpendicular(-Direction.Y, Direction.X);
                Line({Anchor, Tip}, Paper, 1.65f);
                Line({Tip - Direction * 8 + Perpendicular * 4, Tip, Tip - Direction * 8 - Perpendicular * 4}, Paper, 2.0f);
                Box({X, Y}, {Width, 47}, Ink);
                if (!bCold) { Targets.Add({Point,FSlateRect(X,Y,X+Width,Y+47),Index,Idx}); }
                Box({X, Y}, {3, 47}, Idx==Lab->FocusSite ? Mint:Color);
                const FString Title = bCold ? TEXT("Whole body") : Subject.LocalCase.Injuries[Idx].Site;
                const FString Diagnosis = bCold ? TEXT("Cold exposure") : UEnum::GetDisplayValueAsText(Body.Injuries[Idx].Kind).ToString();
                TextAt({X + 9, Y + 5}, Title, Paper, 10);
                TextAt({X + 9, Y + 24}, Diagnosis, bCold ? Mint : Alarm, 10);
                ++LabelIndex;
            }
        }
        return Layer + 3;
    }
private:
    TWeakObjectPtr<APhysiologyLabGameMode> Lab;
    bool bPan = false;
    struct FTarget { FVector2D Point; FSlateRect Label; int32 Patient; int32 Site; };
    mutable TArray<FTarget> Targets;
};

FString APhysiologyLabGameMode::Phase() const
{
    if (!bStarted) { return TEXT("Ready"); }
    if (!bRunning) { return TEXT("Paused"); }
    if (bResponding) { return CareSeconds < 1.8 ? TEXT("Responder arriving") : TEXT("Treatment"); }
    if (Subjects[Selected].bContact) { return CanTreat() ? TEXT("Observation") : TEXT("Impact"); }
    if (CaseIndex == 0) { return Subjects[Selected].bReleased ? TEXT("Falling") : TEXT("Approach"); }
    return CaseIndex == 1 ? TEXT("Exposure") : TEXT("Approach");
}

FString APhysiologyLabGameMode::SettingText() const
{
    if (CaseIndex == 0) { return FString::Printf(TEXT("%.2f m drop"), Settings.Height); }
    if (CaseIndex == 1) { return FString::Printf(TEXT("%.0f min cold"), Settings.ExposureMinutes); }
    if (CaseIndex <= 8) { return FString::Printf(TEXT("%.0f km/h"), Settings.RoadSpeedKmh); }
    return FString::Printf(TEXT("%.0f%% severity"), 100.0 * Settings.Intensity);
}

FString APhysiologyLabGameMode::ImpactText() const
{
    const auto& Subject = Subjects[Selected];
    if (CaseIndex == 0)
    {
        return EvidenceText();
    }
    if (CaseIndex == 1) { return TEXT("Exposure history is compressed into the opening two seconds."); }
    if (CaseIndex <= 8)
    {
        return FString::Printf(TEXT("Sled speed  %.2f m/s\nStaged impact with speed-scaled injury presets."), Impact.Speed);
    }
    return TEXT("Reenactment of an authored injury. The severity setting changes the initial condition.");
}

FString APhysiologyLabGameMode::Summary() const
{
    const auto& Subject = Subjects[Selected];
    const auto Body = Subject.Body->GetBodyState();
    const auto V = Subject.Body->GetVitals();
    return FString::Printf(TEXT("%s    /    %.1f min\n%d bpm    %d/%d mmHg    %.1f °C\nPain %.0f%%    Walk %.0f%%    Lost %.3f L"),
        *UEnum::GetDisplayValueAsText(V.Consciousness).ToString(), Body.SimulatedSeconds / 60,
        V.PulseBpm, V.SystolicMmHg, V.DiastolicMmHg, Body.CoreTemperatureC, 100 * V.Pain, 100 * V.WalkingCapacity, Body.TotalBloodLostLitres);
}

FString APhysiologyLabGameMode::Findings() const
{
    const auto& Subject = Subjects[Selected];
    if (!Subject.bContact)
    {
        return CaseIndex == 0 ? TEXT("Press Play to leave the platform. Injuries appear at ground contact.")
            : TEXT("Press Play to begin. Findings appear after the event.");
    }
    const auto Body = Subject.Body->GetBodyState();
    if (CaseIndex == 1)
    {
        return FString::Printf(TEXT("Whole body   /   %.2f °C\n%s"), Body.CoreTemperatureC,
            Body.bRewarming ? TEXT("Rewarming") : Body.ColdExposureCPerHour > 0.0 ? TEXT("Ongoing cold exposure") : TEXT("Sheltered"));
    }
    TArray<FString> FindingsList;
    for (const auto& Injury : Body.Injuries)
    {
        if (!Subject.LocalCase.Injuries.IsValidIndex(Injury.Id - 1)) { continue; }
        FindingsList.Add(FString::Printf(TEXT("%s  /  %s\n%.0f%% severity   %.2f L/h   %.1f%% healed"),
            Subject.LocalCase.Injuries[Injury.Id - 1].Site, *UEnum::GetDisplayValueAsText(Injury.Kind).ToString(),
            100 * Injury.Severity, Injury.BleedingLitresPerHour, 100 * Injury.HealingFraction));
    }
    FString Text=FindingsList.IsEmpty() ? FString(TEXT("No modeled injuries.")) : FString::Join(FindingsList,TEXT("\n"));
    if (CaseIndex==0 && Body.Injuries.Num())
    {
        Text+=FocusSite<0 ? FString(TEXT("\nSelect a ring or label for evidence.")) :
            FString::Printf(TEXT("\nInspecting  /  %s"),Subject.LocalCase.Injuries[FocusSite].Site);
    }
    if (Body.TotalBloodLostLitres>0.)
    {
        Text+=FString::Printf(TEXT("\nOnset %.1f  /  ongoing %.1f mL\nInternal %.1f  /  external %.1f mL\nReached floor %.1f mL"),
            Body.InitialLossLitres*1000,(Body.TotalBloodLostLitres-Body.InitialLossLitres)*1000,Body.InternalLossLitres*1000,
            Body.ExternalLossLitres*1000,Trial.Tracks[Selected].Surface.Reached*1000);
    }
    return Text;
}

TSharedRef<SWidget> APhysiologyLabGameMode::BuildOverlay()
{
    const auto Live = [](TFunction<FString()> Value)
    {
        return TAttribute<FText>::CreateLambda([Value = MoveTemp(Value)] { return FText::FromString(Value()); });
    };
    const auto Static = [](const TCHAR* Text) { return FText::FromString(Text); };
    const auto Adjust = [this](double Direction)
    {
        if (CaseIndex == 0) { Settings.Height = FMath::Clamp(Settings.Height + Direction * 0.5, 0.5, 6.0); }
        else if (CaseIndex == 1) { Settings.ExposureMinutes = FMath::Clamp(Settings.ExposureMinutes + 10 * Direction, 10.0, 60.0); }
        else if (CaseIndex <= 8) { Settings.RoadSpeedKmh = FMath::Clamp(Settings.RoadSpeedKmh + 5 * Direction, 10.0, 65.0); }
        else { Settings.Intensity = FMath::Clamp(Settings.Intensity + 0.25 * Direction, 0.25, 1.5); }
        LoadCase(CaseIndex);
    };
    TSharedRef<SComboButton> Picker = SNew(SComboButton)
        .ContentPadding(FMargin(10, 5))
        .ButtonContent()[Copy(Live([this] { return FString(Scenario.Name); }), 12, Paper, true)];
    TSharedRef<SScrollBox> Cases = SNew(SScrollBox);
    for (int32 Index = 0; Index < GetLabCases().Num(); ++Index)
    {
        const TWeakPtr<SComboButton> Menu = Picker;
        Cases->AddSlot().Padding(1, 2)[Action(Static(GetLabCases()[Index].Name), [this, Index, Menu]
        {
            if (Menu.IsValid()) { Menu.Pin()->SetIsOpen(false); }
            Settings = {};
            LoadCase(Index);
            Select(1);
        })];
    }
    Picker->SetMenuContent(SNew(SBox).WidthOverride(255).MaxDesiredHeight(430)[Cases]);
    const auto DropOnly = [this] { return CaseIndex == 0 ? EVisibility::Visible : EVisibility::Collapsed; };
    const auto AfterContact = [this] { return !Guided() && CanTreat() ? EVisibility::Visible : EVisibility::Collapsed; };

    TSharedRef<SVerticalBox> Header = SNew(SVerticalBox)
        + SVerticalBox::Slot().AutoHeight()
        [
            SNew(SWrapBox).UseAllottedSize(true)
            + SWrapBox::Slot().Padding(0, 0, 12, 4).VAlign(VAlign_Center)[Copy(Static(TEXT("EXPERIMENTAL")), 11, Mint, true)]
            + SWrapBox::Slot().Padding(0,0,8,4)[SNew(SBox).Visibility_Lambda([this]{
                return Monitor.GetAccess()==LabMonitor::EAccess::Sandbox && !Trial.Active()?EVisibility::Visible:EVisibility::Collapsed;
            })[Action(Static(TEXT("Cases")),[this]{ToLibrary();})]]
            + SWrapBox::Slot().Padding(0, 0, 10, 4)[SNew(SBox).WidthOverride(222)[Picker]]
            + SWrapBox::Slot().Padding(0, 0, 8, 4).VAlign(VAlign_Center)
            [
                SNew(SBox).WidthOverride(200)[Copy(Live([this] { return FString::Printf(TEXT("%s   %.1f s"), *Phase(), SceneSeconds); }), 11, Paper, true)]
            ]
            + SWrapBox::Slot().Padding(0, 0, 5, 4)
            [
                Action(Live([this]{ return FString(bShowMonitor ? TEXT("Hide monitor") : TEXT("Monitor")); }),
                    [this]{ bShowMonitor = !bShowMonitor; })
            ]
            + SWrapBox::Slot().Padding(0, 0, 5, 4)
            [
                Action(Live([this]{ return FString(bShowRecords ? TEXT("Hide records") : TEXT("Records + care")); }),
                    [this]{ bShowRecords = !bShowRecords; })
            ]
        ]
        + SVerticalBox::Slot().AutoHeight()
        [
            SNew(SWrapBox).UseAllottedSize(true)
            + SWrapBox::Slot().Padding(0, 0, 4, 2)[Action(Static(TEXT("−")), [Adjust]{ Adjust(-1); })]
            + SWrapBox::Slot().Padding(5, 0, 9, 2).VAlign(VAlign_Center)[SNew(SBox).WidthOverride(117)[Copy(Live([this] { return SettingText(); }), 11, Paper, true)]]
            + SWrapBox::Slot().Padding(0, 0, 10, 2)[Action(Static(TEXT("+")), [Adjust]{ Adjust(1); })]
            + SWrapBox::Slot().Padding(0, 0, 5, 2)
            [
                SNew(SBox).Visibility_Lambda(DropOnly)[Action(Live([this] { return TEXT("B  ")+LabFall::Surface(Settings,1).Label(); }), [this]
                {
                    if (Settings.Surface==ELabSurface::CrashMat && Settings.MatCm<30) { Settings.MatCm+=10; }
                    else {Settings.Surface=ELabSurface((int32(Settings.Surface)+1)%3); Settings.MatCm=10;}
                    LoadCase(CaseIndex);
                })]
            ]
            + SWrapBox::Slot().Padding(0, 0, 5, 2)
            [
                SNew(SBox).Visibility_Lambda(DropOnly)[Action(Live([this] { return FString(Landings[int32(Settings.Landing)]); }), [this]
                {
                    Settings.Landing = ELabLanding((int32(Settings.Landing) + 1) % 3);
                    LoadCase(CaseIndex);
                })]
            ]
            + SWrapBox::Slot().Padding(0,0,5,2)
            [
                SNew(SBox).Visibility_Lambda(DropOnly)[Action(Live([this]{
                    return FString(Settings.bPhysics?TEXT("Physics"):TEXT("Authored case"));
                }),[this]{ Settings.bPhysics=!Settings.bPhysics; LoadCase(0); },true)]
            ]
            + SWrapBox::Slot().Padding(0,0,5,2)
            [
                SNew(SBox).Visibility_Lambda(DropOnly)[Action(Live([this]{
                    return FString(Settings.bTwin?TEXT("Quinn × 2"):TEXT("Manny + Quinn"));
                }),[this]{ Settings.bTwin=!Settings.bTwin; LoadCase(0); })]
            ]
            + SWrapBox::Slot().Padding(0,0,5,2)
            [
                SNew(SBox).Visibility_Lambda(DropOnly)[Action(Live([this]{
                    return Settings.LaneA ? TEXT("A  ")+LabFall::Surface(Settings,0).Label() : FString(TEXT("A matches B"));
                }),[this]{ Settings.LaneA=(Settings.LaneA+1)%4; LoadCase(0); })]
            ]
            + SWrapBox::Slot().Padding(0,0,5,2)
            [
                SNew(SBox).Visibility_Lambda([this]{return CaseIndex==0 && !Settings.bPhysics && !Monitor.Restricted()
                    ? EVisibility::Visible:EVisibility::Collapsed;})[Action(Live([this]{
                    return FString(LabFall::KindName(Settings.AuthoredKind));
                }),[this]{ Settings.AuthoredKind=(Settings.AuthoredKind+1)%5; LoadCase(0); })]
            ]
            + SWrapBox::Slot().Padding(0,0,5,2)
            [
                SNew(SBox).Visibility_Lambda([this]{return CaseIndex==0 && !Settings.bPhysics && Settings.AuthoredKind && !Monitor.Restricted()
                    ? EVisibility::Visible:EVisibility::Collapsed;})[Action(Live([this]{
                    return FString(LabFall::Site(EHumanRegion(Settings.AuthoredSite)));
                }),[this]{ Settings.AuthoredSite=(Settings.AuthoredSite+1)%9; LoadCase(0); })]
            ]
            + SWrapBox::Slot().Padding(0,0,5,2)
            [
                SNew(SBox).Visibility_Lambda([this]{return Monitor.Restricted()?EVisibility::Collapsed:EVisibility::Visible;})
                [Action(Live([this]{return FString(bShowSurface?TEXT("Floor marks on"):TEXT("Floor marks off"));}),
                    [this]{bShowSurface=!bShowSurface;})]
            ]
            + SWrapBox::Slot().Padding(0, 0, 5, 2)
            [
                Action(Live([this]{ return FString(bAutoMedic ? TEXT("Auto medic on") : TEXT("Auto medic off")); }),
                    [this]{ bAutoMedic = !bAutoMedic; TrialEvent(-1,bAutoMedic?TEXT("Auto medic on"):TEXT("Auto medic off")); })
            ]
        ];
    TSharedRef<SWrapBox> TrialBar = SNew(SWrapBox).UseAllottedSize(true);
    TrialBar->AddSlot().Padding(0,0,6,4)[Action(Live([this]{
        if (Trial.Closed()) { return FString(TEXT("Debrief")); }
        if (Trial.Active() && !TrialMinutes) { return FString(CanTreat() ? TEXT("Finish handoff") : TEXT("Handoff after onset")); }
        if (Trial.Active()) { return TEXT("Remaining  ")+LabMonitor::Time(TrialMinutes*60.0-FMath::Min(Elapsed[0],Elapsed[1])); }
        return FString(TEXT("Endpoint   /   "))+ (TrialMinutes ? FString::Printf(TEXT("%d min"),TrialMinutes) : FString(TEXT("Handoff")));
    }),[this]{
        if (Trial.Closed()) { ShowReview(false); }
        else if (!Trial.Active()) { TrialMinutes=TrialMinutes==0?10:TrialMinutes==10?60:TrialMinutes==60?1440:0; }
        else if (!TrialMinutes && CanTreat()) { CloseTrial(LabTrial::EStatus::Completed,TEXT("Manual handoff.")); }
    },true)];
    TrialBar->AddSlot().Padding(0,0,6,4)[SNew(SBox).Visibility_Lambda([this]{
        return Trial.Active()?EVisibility::Visible:EVisibility::Collapsed;
    })[Action(Static(TEXT("Stop trial")),[this]{ CloseTrial(LabTrial::EStatus::Stopped,TEXT("Stopped by operator.")); })]];
    TrialBar->AddSlot().Padding(0,0,6,4)[Action(Static(TEXT("Saved trials")),[this]{
        const auto Audience = Monitor.Restricted()?LabMonitor::EAccess::Learner:Monitor.GetAccess();
        const FString Index = LabTrial::History(LabTrial::Root(),Audience);
        if (!Index.IsEmpty()) { FPlatformProcess::LaunchFileInDefaultExternalApplication(*Index); }
        else { Monitor.Notice=TEXT("Could not create the local trial list. Check folder access."); }
    })];
    TSharedRef<SVerticalBox> Transport = SNew(SVerticalBox)
        + SVerticalBox::Slot().AutoHeight()[TrialBar]
        + SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 5)
        [
            Copy(Static(TEXT("Drag to orbit    ·    Wheel to zoom    ·    Right-drag to pan")), 10, Cool)
        ]
        + SVerticalBox::Slot().AutoHeight()
        [
            SNew(SWrapBox).UseAllottedSize(true)
            + SWrapBox::Slot().Padding(0, 0, 6, 3)
            [
                Action(Live([this]{ return FString(Trial.Closed() ? TEXT("New trial") : bRunning ? TEXT("Pause") : bStarted ? TEXT("Resume") : TEXT("Play")); }),
                    [this]{ if (Trial.Closed()) { Replay(); } else { Run(!bRunning); } }, true)
            ]
            + SWrapBox::Slot().Padding(0, 0, 6, 3)[Action(Static(TEXT("Replay")), [this]{ Replay(); })]
            + SWrapBox::Slot().Padding(0, 0, 6, 3)[Action(Static(TEXT("Reset")), [this]{ LoadCase(CaseIndex); })]
            + SWrapBox::Slot().Padding(0, 0, 6, 3)
            [
                Action(Live([this]{ return FString(bSlow ? TEXT("Speed ¼×") : TEXT("Speed 1×")); }),
                    [this]{ bSlow = !bSlow; UGameplayStatics::SetGlobalTimeDilation(this, bSlow ? 0.25f : 1.0f); })
            ]
            + SWrapBox::Slot().Padding(0, 0, 6, 3)[Action(Static(TEXT("Both")), [this]{ Select(Selected, true); })]
            + SWrapBox::Slot().Padding(0, 0, 6, 3)[Action(Live([this]{ return FString(bShowPins ? TEXT("Hide labels") : TEXT("Show labels")); }),
                [this]{ bShowPins = !bShowPins; })]
            + SWrapBox::Slot().Padding(0, 0, 6, 3)[Action(Static(TEXT("Recenter")), [this]{ Yaw = -24; Pitch = 13; Select(Selected); })]
        ];
    TSharedRef<SVerticalBox> Controls = SNew(SVerticalBox)
        + SVerticalBox::Slot().AutoHeight()[Panel(Header, FMargin(12, 9))]
        + SVerticalBox::Slot().FillHeight(1)[SNullWidget::NullWidget]
        + SVerticalBox::Slot().AutoHeight()[Panel(Transport, FMargin(12, 8))];
    Controls->SetVisibility(TAttribute<EVisibility>::CreateLambda([this]{return Guided()?EVisibility::Collapsed:EVisibility::SelfHitTestInvisible;}));

    TSharedRef<SWrapBox> CareButtons = SNew(SWrapBox).UseAllottedSize(true);
    for (int32 Stage = 0; Stage < 4; ++Stage)
    {
        CareButtons->AddSlot().Padding(0, 0, 4, 5)
        [
            Action(Static(Stages[Stage]), [this, Stage]{ Dispatch(ELabCareStage(Stage)); }, Stage == 1)
        ];
    }
    TSharedRef<SVerticalBox> Report = SNew(SVerticalBox)
        + SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 6)
        [
            Copy(Live([this]{ return PatientName(Selected)+(Selected==0?TEXT("  /  A"):TEXT("  /  B")); }), 16, Paper, true)
        ]
        + SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 9)
        [
            SNew(SWrapBox).UseAllottedSize(true)
            + SWrapBox::Slot().Padding(0, 0, 5, 2)[Action(Live([this]{return PatientName(0);}), [this]{ Select(0); })]
            + SWrapBox::Slot().Padding(0, 0, 5, 2)[Action(Static(TEXT("Quinn")), [this]{ Select(1); })]
            + SWrapBox::Slot().Padding(0, 0, 5, 2)[SNew(SBox)
                .Visibility_Lambda([this]{ return Monitor.Restricted() ? EVisibility::Collapsed : EVisibility::Visible; })
                [Action(Live([this]{ return FString(bShowStats ? TEXT("Findings") : TEXT("All stats")); }),
                [this]{ bShowStats = !bShowStats; Readout->ScrollToStart(); })]]
        ]
        + SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 10)[Copy(Live([this]{ return Monitor.Restricted() ?
            FString(TEXT("Observation mode   /   Use the monitor to assess the patient.")) : Summary(); }), 11, Mint)]
        + SVerticalBox::Slot().FillHeight(1)
        [
            SAssignNew(Readout, SScrollBox)
            .Visibility_Lambda([this]{ return Monitor.Restricted() ? EVisibility::Hidden : EVisibility::Visible; })
            + SScrollBox::Slot().Padding(0, 0, 8, 10)
            [
                Copy(Live([this] { return bShowStats ? PatientText[Selected] : Findings(); }), 10, Paper, true)
            ]
            + SScrollBox::Slot().Padding(0, 0, 8, 4)
            [
                Copy(Static(TEXT("MECHANICS")), 10, Cool, true)
            ]
            + SScrollBox::Slot().Padding(0, 0, 8, 13)[Copy(Live([this]{ return ImpactText(); }))]
            + SScrollBox::Slot().Padding(0, 0, 8, 4)[Copy(Static(TEXT("CARE OPTIONS")), 10, Cool, true)]
            + SScrollBox::Slot().Padding(0, 0, 8, 10)
            [
                Copy(Live([this]
                {
                    if (!Subjects[Selected].bContact) { return FString(TEXT("After impact, choose a care team for Quinn. A provides an untreated comparison.")); }
                    return LabCarePlan(Subjects[Selected].Body->GetBodyState());
                }))
            ]
            + SScrollBox::Slot().Padding(0, 0, 8, 8)
            [
                Copy(Live([this] { return Subjects[1].bContact && bAutoSent
                    ? DescribeLabCare(Subjects[1].Body->GetBodyState(), CareStage) : FString(); }), 10, Cool)
            ]
            + SScrollBox::Slot().Padding(0, 0, 8, 8)[Copy(Static(TEXT("Prototype estimates for simulation. Injury and treatment responses require calibration.")), 9, Cool)]
        ]
        + SVerticalBox::Slot().AutoHeight().Padding(0, 8, 0, 5)
        [
            Copy(Live([this]{ return Monitor.Restricted() ? FString() : CareFeedback; }), 10, Mint, true)
        ]
        + SVerticalBox::Slot().AutoHeight()
        [
            SNew(SVerticalBox).Visibility_Lambda(AfterContact)
            + SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 5)[Copy(Static(TEXT("SEND CARE TO QUINN")), 10, Cool, true)]
            + SVerticalBox::Slot().AutoHeight()[CareButtons]
            + SVerticalBox::Slot().AutoHeight().Padding(0, 3, 0, 3)
            [
                SNew(SWrapBox).UseAllottedSize(true)
                + SWrapBox::Slot().Padding(0, 0, 4, 4)[Action(Live([this]{ return FString::Printf(TEXT("Delay %.0f min"), ResponseDelay / 60); }),
                    [this]{ ResponseDelay = ResponseDelay == 0 ? 300 : ResponseDelay == 300 ? 1200 : ResponseDelay == 1200 ? 3600 : 0;
                        TrialEvent(1,FString::Printf(TEXT("Set delay %.0f s"),ResponseDelay)); })]
                + SWrapBox::Slot().Padding(0, 0, 4, 4)[Action(Live([this]{ return FString::Printf(TEXT("Clock %.0f×"), ClinicalRate); }),
                    [this]{ ClinicalRate = ClinicalRate == 1.0 ? 60.0 : 1.0;
                        TrialEvent(-1,FString::Printf(TEXT("Clock %.0fx"),ClinicalRate)); })]
                + SWrapBox::Slot().Padding(0, 0, 4, 4)[Action(Static(TEXT("+10 m")), [this]{ StepTime(600); })]
                + SWrapBox::Slot().Padding(0, 0, 4, 4)[Action(Static(TEXT("+1 h")), [this]{ StepTime(3600); })]
                + SWrapBox::Slot().Padding(0, 0, 4, 4)[Action(Static(TEXT("+1 d")), [this]{ StepTime(86400); })]
            ]
        ];
    TSharedRef<SHorizontalBox> Workspace = SNew(SHorizontalBox)
        + SHorizontalBox::Slot().FillWidth(1)
        [
            SNew(SOverlay)
            + SOverlay::Slot()[SNew(SLabView).Lab(this)]
            + SOverlay::Slot()[Controls]
            + SOverlay::Slot()[BuildCoreControls()]
        ]
        + SHorizontalBox::Slot().AutoWidth()
        [
            SNew(SBox).WidthOverride(MonitorWidth)
            .Visibility_Lambda([this]{ return bShowMonitor ? EVisibility::Visible : EVisibility::Collapsed; })[BuildMonitor()]
        ]
        + SHorizontalBox::Slot().AutoWidth()
        [
            SNew(SBox).WidthOverride(RecordWidth)
            .Visibility_Lambda([this]{ return bShowRecords ? EVisibility::Visible : EVisibility::Collapsed; })[Panel(Report, FMargin(15, 14))]
        ];
    return WrapCore(SNew(SOverlay)
        + SOverlay::Slot()[Workspace]
        + SOverlay::Slot()[BuildDebrief()]);
}

TSharedRef<SWidget> APhysiologyLabGameMode::BuildDebrief()
{
    const auto Live=[](TFunction<FString()> Value)
    {
        return TAttribute<FText>::CreateLambda([Value=MoveTemp(Value)]{ return FText::FromString(Value()); });
    };
    const auto Visible=[](bool On){return On?EVisibility::Visible:EVisibility::Collapsed;};
    auto Details=SNew(SScrollBox)
        + SScrollBox::Slot().Padding(0,0,18,12)[Copy(Live([this]{return ReviewText;}),12)];
    ReviewScroll=Details;
    auto BranchBar=SNew(SWrapBox).UseAllottedSize(true)
        + SWrapBox::Slot().Padding(0,0,10,5).VAlign(VAlign_Center)[Copy(Live([this]{
            return FString::Printf(TEXT("QUINN    /    %s    /    First dispatch %.0f min    /    Compare 70 min"),LabTrial::Team(Trial.Stage),Trial.Delay/60);
        }),10,Mint,true)]
        + SWrapBox::Slot().Padding(0,0,6,5)[Action(Live([this]{return FString::Printf(TEXT("Other delay   %.0f min"),OtherDelay/60);}),[this]{
            do { OtherDelay=OtherDelay==0?300:OtherDelay==300?1200:OtherDelay==1200?3600:0; } while (OtherDelay==Trial.Delay);
        })]
        + SWrapBox::Slot().Padding(0,0,6,5)[Action(FText::FromString(TEXT("Compare delays")),[this,Details]{ BranchTrial(); Details->ScrollToStart(); },true)];
    BranchBar->SetVisibility(TAttribute<EVisibility>::CreateLambda([this,Visible]{
        return Visible(!Guided() && !bViewBranch && FirstDispatch && Trial.bSaved && !Monitor.Restricted() && Trial.Status==LabTrial::EStatus::Completed);
    }));
    auto Buttons=SNew(SWrapBox).UseAllottedSize(true)
        + SWrapBox::Slot().Padding(0,0,8,4)[SNew(SBox).Visibility_Lambda([this,Visible]{return Visible(Reviewed().bSaved);})
            [Action(FText::FromString(TEXT("Open report + replay")),[this]{
                const FString Path=Reviewed().Bundle(Monitor.Restricted())/TEXT("report.html");
                FPlatformProcess::LaunchFileInDefaultExternalApplication(*Path);
            },true)]]
        + SWrapBox::Slot().Padding(0,0,8,4)[SNew(SBox).Visibility_Lambda([this,Visible]{return Visible(Reviewed().bSaved);})
            [Action(FText::FromString(TEXT("Show files")),[this]{ FPlatformProcess::ExploreFolder(*Reviewed().Bundle(Monitor.Restricted())); })]]
        + SWrapBox::Slot().Padding(0,0,8,4)[SNew(SBox).Visibility_Lambda([this,Visible]{return Visible(NeedsSave());})
            [Action(FText::FromString(TEXT("Retry save")),[this]{ Reviewed().Save(); },true)]]
        + SWrapBox::Slot().Padding(0,0,8,4)[SNew(SBox).Visibility_Lambda([this,Visible]{return Visible(bViewBranch && !NeedsSave());})
            [Action(FText::FromString(TEXT("Original trial")),[this,Details]{ShowReview(false);Details->ScrollToStart();})]]
        + SWrapBox::Slot().Padding(0,0,8,4)[SNew(SBox).Visibility_Lambda([this,Visible]{return Visible(Guided() && !NeedsSave());})
            [Action(FText::FromString(TEXT("Repeat   R")),[this,Details]{Details->ScrollToStart();StartCore(CoreCase);})]]
        + SWrapBox::Slot().Padding(0,0,8,4)[SNew(SBox).Visibility_Lambda([this,Visible]{return Visible(Guided() && !NeedsSave());})
            [Action(FText::FromString(TEXT("Cases   Esc")),[this,Details]{Details->ScrollToStart();ToLibrary();})]]
        + SWrapBox::Slot().Padding(0,0,8,4)[SNew(SBox).Visibility_Lambda([this,Visible]{return Visible(!Guided() && !NeedsSave());})
            [Action(FText::FromString(TEXT("Back to lab")),[this,Details]{ bDebrief=false; Details->ScrollToStart(); })]]
        + SWrapBox::Slot().Padding(0,0,8,4)[SNew(SBox).Visibility_Lambda([this,Visible]{return Visible(!Guided() && !NeedsSave());})
            [Action(FText::FromString(TEXT("New setup")),[this,Details]{ Details->ScrollToStart(); LoadCase(CaseIndex); })]];
    return SNew(SBorder).Visibility_Lambda([this,Visible]{return Visible(bDebrief);})
        .BorderImage(FCoreStyle::Get().GetBrush(TEXT("WhiteBrush"))).BorderBackgroundColor(FLinearColor(0.004f,0.009f,0.016f,0.78f))
        .Padding(32).HAlign(HAlign_Center).VAlign(VAlign_Fill)
        [
            SNew(SBox).WidthOverride(1030)
            [
                Panel(SNew(SVerticalBox)
                + SVerticalBox::Slot().AutoHeight().Padding(0,0,0,8)[Copy(Live([this]{
                    return FString::Printf(TEXT("%s    /    %s    /    %s"),bViewBranch?TEXT("DELAY COMPARISON"):TEXT("TRIAL DEBRIEF"),
                        LabTrial::StatusName(Reviewed().Status),*Reviewed().Id.Left(10));
                }),11,Mint,true)]
                + SVerticalBox::Slot().AutoHeight().Padding(0,0,0,6)[Copy(Live([this]{
                    return FString(Scenario.Name)+TEXT("    /    ")+Reviewed().Environment;
                }),19,Paper,true)]
                + SVerticalBox::Slot().AutoHeight().Padding(0,0,0,14)[Copy(Live([this]{
                    return Monitor.Restricted()?FString(TEXT("Observation record    /    Only measured values are included.")):
                        FString(Guided()?TEXT("Simulation only    /    No clinical validation    /    PgUp + PgDn scroll    /    O opens replay    /    T retries save"):TEXT("Simulation estimates    /    No clinical validation    /    Replay uses recorded samples."));
                }),11,Cool)]
                + SVerticalBox::Slot().FillHeight(1)[Details]
                + SVerticalBox::Slot().AutoHeight().Padding(0,12,0,5)[BranchBar]
                + SVerticalBox::Slot().AutoHeight().Padding(0,4,0,8)[Copy(Live([this]{return Reviewed().SaveError;}),12,Alarm,true)]
                + SVerticalBox::Slot().AutoHeight()[Buttons],FMargin(30,24))
            ]
        ];
}
