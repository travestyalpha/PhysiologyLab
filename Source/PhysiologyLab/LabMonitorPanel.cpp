#include "PhysiologyLabGameMode.h"

#include "Rendering/DrawElements.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Input/SComboButton.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SCompoundWidget.h"
#include "Widgets/SLeafWidget.h"
#include "Widgets/Text/STextBlock.h"
#include "UnrealClient.h"

namespace MonitorUI
{
    using namespace LabMonitor;
    const FLinearColor Canvas(0.007f,0.015f,0.029f);
    const FLinearColor Card(0.016f,0.031f,0.053f);
    const FLinearColor Button(0.043f,0.077f,0.121f);
    const FLinearColor Accent(0.25f,0.91f,0.76f);
    const FLinearColor Ink(0.91f,0.95f,1);
    const FLinearColor Muted(0.51f,0.64f,0.77f);
    const FLinearColor Gold(1,0.70f,0.35f);
    const FLinearColor Grid(0.049f,0.083f,0.116f);
    const TCHAR* Patient(int32 P) { return P ? TEXT("Quinn") : TEXT("Manny"); }
    const TCHAR* Regions[] = {TEXT("Metro"), TEXT("Rural"), TEXT("Remote")};
    const TCHAR* Eras[] = {TEXT("Historic"), TEXT("Modern"), TEXT("Future")};

    struct FRange
    {
        double Left, Right;
        explicit FRange(const FMonitor& M)
        {
            Right = M.Frozen >= 0 ? M.Frozen : M.Now();
            Left = FMath::Max(0.0, Right - M.Window);
        }
        double At(const FMonitor& M) const { return M.Cursor < 0 ? Right : FMath::Clamp(M.Cursor, Left, Right); }
        double Duration() const { return FMath::Max(0.001, Right - Left); }
        double Fraction(double T) const { return (T - Left) / Duration(); }
    };

    FString Age(double T)
    {
        return T < 60 ? FString::Printf(TEXT("%d s"), FMath::FloorToInt(T)) : Time(T);
    }

    FString Detail(const FReading& R)
    {
        if (!R.bValid)
        {
            if (R.Status == ESource::Manual) { return TEXT("Check needed"); }
            return SourceName(R.Status);
        }
        const bool bSpot = R.Source == ESource::Manual || R.Source == ESource::Cuff || R.Source == ESource::Probe;
        if (R.Status==ESource::Offline || (R.Age>5.01 && !bSpot))
        {
            return FString(R.Status==ESource::Offline ? TEXT("Off · last ") : TEXT("Last ")) + Age(R.Age) + TEXT(" ago");
        }
        const FString Kind = R.Source==ESource::Manual ? TEXT("Check") : SourceName(R.Source);
        return Kind + (bSpot ? TEXT(" · ") + Age(R.Age) + TEXT(" ago") : FString());
    }

    TAttribute<FText> Live(TFunction<FString()> Value)
    {
        return TAttribute<FText>::CreateLambda([Value=MoveTemp(Value)] { return FText::FromString(Value()); });
    }
    FText Txt(const TCHAR* Value) { return FText::FromString(Value); }
    TSharedRef<STextBlock> Label(TAttribute<FText> Text, int32 Size=11, FLinearColor Color=Ink, bool bBold=false)
    {
        return SNew(STextBlock).Text(MoveTemp(Text)).ColorAndOpacity(Color)
            .Font(FCoreStyle::GetDefaultFontStyle(bBold ? TEXT("Bold") : TEXT("Regular"),Size));
    }
    TSharedRef<SButton> Key(TAttribute<FText> Text, TFunction<void()> Fn, TFunction<bool()> Active = {}, const TCHAR* Tip = TEXT(""))
    {
        static const FButtonStyle Flat = []
        {
            FButtonStyle Style;
            const auto White = *FCoreStyle::Get().GetBrush(TEXT("WhiteBrush"));
            Style.SetNormal(White).SetHovered(White).SetPressed(White);
            return Style;
        }();
        return SNew(SButton).ButtonStyle(&Flat).ContentPadding(FMargin(8,7)).HAlign(HAlign_Center).VAlign(VAlign_Center)
            .ToolTipText(Txt(Tip))
            .ButtonColorAndOpacity_Lambda([Active]{ return Active && Active() ? Accent : Button; })
            .OnClicked_Lambda([Fn=MoveTemp(Fn)] { Fn(); return FReply::Handled(); })
            [
                SNew(STextBlock).Text(MoveTemp(Text)).Font(FCoreStyle::GetDefaultFontStyle(TEXT("Bold"),10))
                .ColorAndOpacity_Lambda([Active]{ return Active && Active() ? Canvas : Ink; })
            ];
    }
}

class SMonitorTrace final : public SLeafWidget
{
public:
    SLATE_BEGIN_ARGS(SMonitorTrace) {}
        SLATE_ARGUMENT(APhysiologyLabGameMode*, Lab)
        SLATE_ARGUMENT(int32, ChannelId)
    SLATE_END_ARGS()

    void Construct(const FArguments& Args)
    {
        Lab = Args._Lab;
        Id = Args._ChannelId;
        SetClipping(EWidgetClipping::ClipToBounds);
        ForceVolatile(true);
    }
    virtual FVector2D ComputeDesiredSize(float) const override { return FVector2D(300,112); }

    void Inspect(const FGeometry& Geo, const FPointerEvent& Event)
    {
        if (!Lab.IsValid()) { return; }
        auto& M = Lab->Monitor;
        const MonitorUI::FRange Range(M);
        const double X = Geo.AbsoluteToLocal(Event.GetScreenSpacePosition()).X;
        const double F = FMath::Clamp((X-12) / FMath::Max(1.0,double(Geo.GetLocalSize().X)-76),0.0,1.0);
        M.Cursor = Range.Left + F * (Range.Right-Range.Left);
    }
    virtual FReply OnMouseMove(const FGeometry& G, const FPointerEvent& Event) override
    {
        Inspect(G,Event);
        return FReply::Handled();
    }
    virtual FReply OnMouseButtonDown(const FGeometry& G, const FPointerEvent& Event) override
    {
        if (!Lab.IsValid()) { return FReply::Unhandled(); }
        auto& M = Lab->Monitor;
        if (Event.GetEffectingButton() == EKeys::RightMouseButton) { M.SetFrozen(-1); }
        else { if (M.Frozen < 0) { M.SetFrozen(M.Now()); } Inspect(G, Event); }
        return FReply::Handled();
    }
    virtual void OnMouseLeave(const FPointerEvent& Event) override
    {
        if (Lab.IsValid() && Lab->Monitor.Frozen < 0) { Lab->Monitor.Cursor = -1; }
        SLeafWidget::OnMouseLeave(Event);
    }

    virtual int32 OnPaint(const FPaintArgs&, const FGeometry& G, const FSlateRect&, FSlateWindowElementList& Out,
        int32 Layer, const FWidgetStyle&, bool) const override
    {
        using namespace MonitorUI;
        using namespace LabMonitor;
        if (!Lab.IsValid() || G.GetLocalSize().X < 220) { return Layer; }
        const auto& M = Lab->Monitor;
        const int32 P = Lab->Selected;
        const FRange Range(M);
        const auto& Def = Channel(Id);
        const double W = G.GetLocalSize().X;
        const double L=12, R=W-64, Top=52, Bottom=99;
        const auto Rect = [&](double X, double Y, double Width, double Height, FLinearColor C, int32 Z)
        {
            FSlateDrawElement::MakeBox(Out, Layer+Z, G.ToPaintGeometry(FVector2D(Width,Height), FSlateLayoutTransform(FVector2D(X,Y))),
                FCoreStyle::Get().GetBrush(TEXT("WhiteBrush")),ESlateDrawEffect::None,C);
        };
        const auto Text = [&](double X,double Y,const FString& Str,int32 Size,FLinearColor Color, bool bBold=false)
        {
            FSlateDrawElement::MakeText(Out,Layer+6,G.ToPaintGeometry(FVector2D(W,26),FSlateLayoutTransform(FVector2D(X,Y))),
                Str,FCoreStyle::GetDefaultFontStyle(bBold ? TEXT("Bold") : TEXT("Regular"),Size),ESlateDrawEffect::None,Color);
        };
        Rect(0,0,W,112,Card,0);
        Rect(0,10,3,27,Def.Color,1);
        const FString Pin = M.Layout.Pinned & Bit(Id) ? TEXT("* ") : TEXT("");
        Text(12,6,Pin+Def.Name,12,Ink,true);
        const FReading A = M.Read(P,Id,Range.At(M));
        const FString Status = Detail(A);
        Text(12,27,M.bCompare ? FString(Def.Unit) : FString(Def.Unit)+TEXT("  /  ")+Status,10,A.Status==ESource::Offline ? Gold : Muted);
        const auto DrawValue = [&](int32 Who,const FReading& Reading,double X,bool bPrimary)
        {
            const FString Value = Reading.bValid ? Format(Id,Reading.Value) : TEXT("—");
            const FLinearColor Color = Reading.Status==ESource::Offline ? Muted : bPrimary ? Def.Color : Ink;
            if (M.bCompare)
            {
                Text(X,6,Who==0 ? TEXT("A") : TEXT("B"),10,Muted,true);
                Text(X+17,4,Value,Id==Awareness ? 9 : 14,Color,true);
                Text(X,27,Detail(Reading),9,Reading.Status==ESource::Offline ? Gold : Muted);
            }
            else
            {
                Text(Id==Awareness ? W-158 : W-112,6,Value,Id==Awareness ? 14 : 20,Color,true);
            }
        };
        DrawValue(P,A,W-232,true);
        if (M.bCompare) { DrawValue(1-P,M.Read(1-P,Id,Range.At(M)),W-117,false); }

        const double At = Range.At(M);
        const auto XAt = [&](double T){ return L + (R-L)*Range.Fraction(T); };
        for (int32 I=0; I<5; ++I) { Rect(L+(R-L)*I/4,Top,1,Bottom-Top,Grid,1); }
        for (int32 I=0; I<3; ++I) { Rect(L,Top+(Bottom-Top)*I/2,R-L,1,Grid,1); }
        struct FSpan { int32 Index, End, Who; };
        FSpan Spans[2];
        double Min = DBL_MAX, Max = -DBL_MAX;
        const int32 Num = M.bCompare ? 2 : 1;
        for (int32 J=0; J<Num; ++J)
        {
            const int32 Who = J==0 ? P : 1-P;
            FSpan& Span=Spans[J];
            Span={M.FirstInWindow(Who,Range.Left),M.AtOrBefore(Who,Range.Right),Who};
            for (int32 I=Span.Index; I<=Span.End; ++I)
            {
                double V; ESource Kind; bool Gap;
                if (!M.Sample(Who,I,Id,V,Kind,Gap)) { continue; }
                Min=FMath::Min(Min,V);
                Max=FMath::Max(Max,V);
            }
        }
        if (Min<=Max)
        {
            const double Mid=(Min+Max)/2;
            const double Half=FMath::Max(Def.MinSpan/2,(Max-Min)*0.6);
            Min=FMath::Max(0.0,Mid-Half);
            Max=Mid+Half;
            if (Id==Awareness) { Min=0; Max=4; }
            Text(R+7,Top-7,Id==Awareness ? TEXT("Alert") : Format(Id,Max),9,Muted);
            Text(R+7,Bottom-8,Id==Awareness ? TEXT("Dead") : Format(Id,Min),9,Muted);
            for (int32 J=0; J<Num; ++J)
            {
                const auto& Span=Spans[J];
                TArray<FVector2D> Line;
                const FLinearColor C=J==0 ? Def.Color : Ink;
                const auto Flush = [&]
                {
                    if (Line.Num()>1)
                    {
                        FSlateDrawElement::MakeLines(Out,Layer+3,G.ToPaintGeometry(),Line,ESlateDrawEffect::None,C,true,J==0 ? 2.6f : 1.1f);
                    }
                    if (!Line.IsEmpty()) { Rect(Line.Last().X-2.5,Line.Last().Y-2.5,5,5,C,4); }
                    Line.Reset();
                };
                double LastDot=-100;
                for (int32 I=Span.Index; I<=Span.End; ++I)
                {
                    double V; ESource Kind; bool Gap;
                    if (!M.Sample(Span.Who,I,Id,V,Kind,Gap)) { Flush(); continue; }
                    if (Gap) { Flush(); }
                    const double X=XAt(M.Stamp(Span.Who,I));
                    const double Y=Id==Awareness ? Top+(Bottom-Top)*V/4 : Bottom-(Bottom-Top)*(V-Min)/(Max-Min);
                    const bool bSpot=Kind==ESource::Cuff || Kind==ESource::Probe || Kind==ESource::Manual;
                    if (bSpot) { Flush(); Rect(X-2.5,Y-2.5,5,5,C,4); continue; }
                    if (!Line.IsEmpty() && X-Line.Last().X<0.9 && FMath::Abs(Y-Line.Last().Y)<0.4 && I<Span.End) { continue; }
                    if (Id==Awareness && !Line.IsEmpty()) { Line.Add({X,Line.Last().Y}); }
                    Line.Add({X,Y});
                    if (J==1 && X-LastDot>=13) { Rect(X-2,Y-2,4,4,C,4); LastDot=X; }
                }
                Flush();
            }
        }
        else { Text(21,68,TEXT("No readings in this interval"),10,Muted); }
        for (int32 J=0; J<Num; ++J)
        {
            for (const auto& Event : M.Events(Spans[J].Who))
            {
                if (Event.Seconds<Range.Left || Event.Seconds>Range.Right) { continue; }
                const double X=XAt(Event.Seconds);
                Rect(X,Top,1,Bottom-Top,Gold.CopyWithNewOpacity(0.52f),2);
                Rect(X-2,Top-2,5,4,Gold,4);
            }
        }
        if (M.Cursor>=0) { Rect(XAt(At),Top-3,1.5,Bottom-Top+6,Ink,5); }
        return Layer+6;
    }

private:
    int32 Id=0;
    TWeakObjectPtr<APhysiologyLabGameMode> Lab;
};

class SLabMonitorPanel final : public SCompoundWidget
{
public:
    SLATE_BEGIN_ARGS(SLabMonitorPanel) {}
        SLATE_ARGUMENT(APhysiologyLabGameMode*, Lab)
    SLATE_END_ARGS()

    void Construct(const FArguments& Args)
    {
        using namespace MonitorUI;
        Lab = Args._Lab;
        M = &Lab->Monitor;
        const auto Tab = [this](const TCHAR* Name,int32 Index)
        {
            return Key(Txt(Name),[this,Index]{ Page=Index; Refresh(); },[this,Index]{return Page==Index;});
        };
        ChildSlot
        [
            SNew(SBorder).BorderImage(FCoreStyle::Get().GetBrush(TEXT("WhiteBrush")))
            .BorderBackgroundColor(Canvas).Padding(FMargin(14,14,12,10))
            [
                SNew(SVerticalBox)
                + SVerticalBox::Slot().AutoHeight().Padding(0,0,0,11)
                [
                    SNew(SHorizontalBox)
                    + SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center)[Label(Txt(TEXT("Patient monitor")),16,Ink,true)]
                    + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
                    [
                        Label(Live([this]{
                            const TCHAR* State=M->Frozen>=0 ? TEXT("FROZEN") : !Lab->bStarted ? TEXT("READY") :
                                Lab->bRunning ? TEXT("LIVE") : TEXT("PAUSED");
                            return FString::Printf(TEXT("%s   /   SIM %s"),State,*LabMonitor::Time(M->Frozen>=0 ? M->Frozen : M->Now()));
                        }),11,Accent,true)
                    ]
                ]
                + SVerticalBox::Slot().AutoHeight().Padding(0,0,0,6)
                [
                    SNew(SHorizontalBox)
                    + SHorizontalBox::Slot().FillWidth(1).Padding(0,0,4,0)[Key(Live([this]{ return TEXT("A   ")+Lab->PatientName(0); }),[this]{Lab->Select(0);},[this]{return Lab->Selected==0;})]
                    + SHorizontalBox::Slot().FillWidth(1).Padding(0,0,4,0)[Key(Txt(TEXT("B   Quinn")),[this]{Lab->Select(1);},[this]{return Lab->Selected==1;})]
                    + SHorizontalBox::Slot().FillWidth(1).Padding(0,0,4,0)[Key(Txt(TEXT("Compare")),[this]{M->bCompare=!M->bCompare;},[this]{return M->bCompare;})]
                    + SHorizontalBox::Slot().FillWidth(1)[Key(Live([this]{return FString(M->Frozen>=0 ? TEXT("Go live") : TEXT("Freeze"));}),
                        [this]{M->SetFrozen(M->Frozen>=0 ? -1 : M->Now());},[this]{return M->Frozen>=0;},TEXT("Freeze the monitor while the simulation continues"))]
                ]
                + SVerticalBox::Slot().AutoHeight().Padding(0,0,0,9)
                [
                    SNew(SHorizontalBox)
                    + SHorizontalBox::Slot().FillWidth(1).Padding(0,0,5,0)
                    [
                        SAssignNew(Preset, SComboButton).ContentPadding(FMargin(9,6))
                        .OnGetMenuContent_Lambda([this]{return Menu();})
                        .ButtonContent()
                        [
                            Label(Live([this]{
                                return (M->bCustom ? FString(TEXT("Custom   /   ")) : FString())+LabMonitor::ProfileName(M->Layout.Profile);
                            }),10,Ink,true)
                        ]
                    ]
                    + SHorizontalBox::Slot().AutoWidth()
                    [
                        Key(Txt(TEXT("Check now")),[this]{Observe();},{},TEXT("Record a manual observation and repeat fitted intermittent readings for the selected patient"))
                    ]
                ]
                + SVerticalBox::Slot().AutoHeight().Padding(0,0,0,8)
                [
                    SNew(SHorizontalBox)
                    + SHorizontalBox::Slot().FillWidth(1).Padding(0,0,4,0)[Tab(TEXT("Trends"),0)]
                    + SHorizontalBox::Slot().FillWidth(1).Padding(0,0,4,0)[Tab(TEXT("Channels"),1)]
                    + SHorizontalBox::Slot().FillWidth(1)[Tab(TEXT("Equipment"),2)]
                    + SHorizontalBox::Slot().AutoWidth()[SNew(SBox).WidthOverride(79).Padding(4,0,0,0)
                        .Visibility_Lambda([this]{return M->Layout.Profile==LabMonitor::All && !M->Restricted() ? EVisibility::Visible:EVisibility::Collapsed;})
                        [Tab(TEXT("Loss"),3)]]
                ]
                + SVerticalBox::Slot().AutoHeight()
                [
                    SAssignNew(Bar,SVerticalBox)
                ]
                + SVerticalBox::Slot().FillHeight(1)
                [
                    SAssignNew(Scroll,SScrollBox)
                ]
                + SVerticalBox::Slot().AutoHeight().Padding(0,8,0,0)
                [
                    Label(Live([this]{
                        if (!M->Notice.IsEmpty()) {return M->Notice;}
                        if (M->Restricted()) {return FString(TEXT("Observation mode   /   Access limited by role"));}
                        return FString(M->bCompare ? TEXT("Solid = selected    ·    Squares = comparison") : TEXT("Hover to inspect    ·    Click to freeze    ·    Right-click for live"));
                    }),10,Muted)
                ]
            ]
        ];
        Refresh();
    }

    void ShowPage(int32 NewPage) { Page=NewPage; Refresh(); }

    void Observe()
    {
        if (!Lab.IsValid()) { return; }
        const int32 I=Lab->Selected;
        if (M->Frozen>=0) { M->Notice=TEXT("Go live before taking a new reading."); return; }
        Lab->SampleMonitor(I,true,true);
        M->Mark(I,TEXT("Check"));
        M->Notice=FString::Printf(TEXT("%s   /   Checked at %s"), *Lab->PatientName(I),*LabMonitor::Time(M->Last(I)));
    }

    void EquipmentChanged(int32 Who=-1)
    {
        for (int32 I=0;I<2;++I)
        {
            if (Who>=0 && I!=Who) {continue;}
            Lab->SampleMonitor(I);
            M->Mark(I,TEXT("Equipment"));
        }
        M->Notice.Reset();
    }

    TSharedRef<SWidget> Menu()
    {
        using namespace MonitorUI;
        TSharedRef<SVerticalBox> MenuBox=SNew(SVerticalBox);
        for (int32 I=0; I<LabMonitor::Profiles; ++I)
        {
            if (!M->CanSelect(I)) {continue;}
            MenuBox->AddSlot().AutoHeight().Padding(0,1)
            [
                Key(Txt(LabMonitor::ProfileName(I)),[this,I]
                {
                    Preset->SetIsOpen(false);
                    if (M->SetProfile(I)) {EquipmentChanged(); Page=0; Refresh();}
                },[this,I]{return !M->bCustom && M->Layout.Profile==I;})
            ];
        }
        if (M->bHasCustom && M->CanSelect(M->Custom.Profile))
        {
            MenuBox->AddSlot().AutoHeight().Padding(0,1)[Key(Txt(TEXT("Custom   /   Restore saved")),[this]
            {
                Preset->SetIsOpen(false);
                if (M->Restore()) {EquipmentChanged(); Page=0; Refresh();}
            })];
        }
        if (M->IsInstructor())
        {
            MenuBox->AddSlot().AutoHeight().Padding(0,1)
            [
                Key(Txt(M->Restricted()?TEXT("Instructor reveal (logged)"):TEXT("End reveal")),[this]
                {
                    Preset->SetIsOpen(false);
                    M->Override(M->Restricted());
                    EquipmentChanged();
                    Refresh();
                })
            ];
        }
        return SNew(SBox).WidthOverride(270)[MenuBox];
    }

    void Refresh(bool bResetScroll=true)
    {
        Scroll->ClearChildren();
        Bar->ClearChildren();
        M->Notice.Reset();
        if (bResetScroll) {Scroll->ScrollToStart();}
        if (Page==3 && (M->Restricted() || M->Layout.Profile!=LabMonitor::All)) {Page=0;}
        if (Page==1) {Channels();}
        else if (Page==2) {Equipment();}
        else {Trends();}
    }

private:
    FString EventLine() const
    {
        using namespace MonitorUI;
        const FRange Range(*M);
        const double T=Range.At(*M);
        FString Best;
        double Latest=-1;
        for(int32 I=0; I<2; ++I)
        {
            if (I!=Lab->Selected && !M->bCompare) { continue; }
            for (const auto& E : M->Events(I))
            {
                if (E.Seconds <= T && E.Seconds >= Latest)
                {
                    Best=FString::Printf(TEXT("%s  %s  ·  %s"),I==1?TEXT("B"):TEXT("A"),*E.Label,*LabMonitor::Time(E.Seconds));
                    Latest=E.Seconds;
                }
            }
        }
        if (Best.IsEmpty()) {Best=Lab->bStarted ? TEXT("Baseline") : TEXT("Press Play to begin");}
        return FString::Printf(TEXT("%s    /    %s"),*LabMonitor::Time(T),*Best);
    }

    void Trends()
    {
        using namespace MonitorUI;
        TSharedRef<SHorizontalBox> Row=SNew(SHorizontalBox);
        const auto Window=[this,Row](const TCHAR* Text,double Seconds)
        {
            Row->AddSlot().FillWidth(1).Padding(0,0,3,0)
            [
                Key(Txt(Text),[this,Seconds]{M->Window=Seconds; M->Cursor=-1;},[this,Seconds]{return M->Window==Seconds;})
            ];
        };
        Window(TEXT("30 s"),30); Window(TEXT("5 m"),300); Window(TEXT("1 h"),3600); Window(TEXT("24 h"),86400);
        Row->AddSlot().AutoWidth().Padding(0,0,3,0)[Key(Txt(TEXT("Earlier")),[this]{
            M->SetFrozen(FMath::Max(0.0,FRange(*M).Right-M->Window*0.75));
        },{},TEXT("Review the previous interval"))];
        Row->AddSlot().AutoWidth()[Key(Txt(TEXT("Later")),[this]{
            M->SetFrozen(FMath::Min(M->Now(),FRange(*M).Right+M->Window*0.75));
        })];
        Bar->AddSlot().AutoHeight()[Row];
        Bar->AddSlot().AutoHeight().Padding(0,9,0,8)
        [
            SNew(SHorizontalBox)
            + SHorizontalBox::Slot().AutoWidth()[Label(Live([this]{return LabMonitor::Time(FRange(*M).Left);}),10,Muted)]
            + SHorizontalBox::Slot().FillWidth(1).HAlign(HAlign_Center)[Label(Live([this]{return EventLine();}),10,Gold,true)]
            + SHorizontalBox::Slot().AutoWidth()[Label(Live([this]{return LabMonitor::Time(FRange(*M).Right);}),10,Muted)]
        ];
        const TArray<int32> Rows=Page==3 ? TArray<int32>{LabMonitor::Volume,LabMonitor::LossRate,LabMonitor::TotalLoss,
            LabMonitor::InternalLoss,LabMonitor::ExternalLoss,LabMonitor::InitialLoss} : M->Layout.Sorted();
        for (int32 Id : Rows)
        {
            if (!(M->Available() & LabMonitor::Bit(Id)) || (Page!=3 && !(M->Layout.Enabled & LabMonitor::Bit(Id)))) {continue;}
            Scroll->AddSlot().Padding(0,0,5,6)[SNew(SMonitorTrace).Lab(Lab.Get()).ChannelId(Id)];
        }
        if (Page!=3 && !(M->Layout.Enabled & M->Available()))
        {
            Scroll->AddSlot().Padding(4,20)[Label(Txt(TEXT("Open Channels to select readings.")),11,Muted)];
        }
        if (M->Layout.Profile!=LabMonitor::All)
        {
            Scroll->AddSlot().Padding(4,9)[Label(Txt(TEXT("Use Check now to record manual observations.")),10,Muted)];
        }
    }

    void Channels()
    {
        using namespace MonitorUI;
        Bar->AddSlot().AutoHeight().Padding(0,0,0,9)
        [
            SNew(SHorizontalBox)
            + SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center)[Label(Txt(TEXT("Pin to top   ·   Move within group")),10,Muted)]
            + SHorizontalBox::Slot().AutoWidth()[Key(Txt(TEXT("Save custom")),[this]{
                M->Notice=M->Save() ? TEXT("Custom saved   /   Restore from the preset list.") : TEXT("Could not save the layout.");
            })]
        ];
        const auto Edit=[this](int32 Id,int32 Action)
        {
            if (Action==0) { M->Layout.Toggle(Id); }
            else if (Action==2) { M->Layout.Pin(Id); }
            else { M->Layout.Move(Id,Action); }
            M->bCustom=true;
            Refresh(false);
        };
        for (int32 Id : M->Layout.Sorted())
        {
            if (!(M->Available() & LabMonitor::Bit(Id))) {continue;}
            const bool On=(M->Layout.Enabled & LabMonitor::Bit(Id))!=0;
            const bool Pin=(M->Layout.Pinned & LabMonitor::Bit(Id))!=0;
            Scroll->AddSlot().Padding(0,0,5,6)
            [
                SNew(SHorizontalBox)
                + SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center)
                  [Label(Txt(LabMonitor::Channel(Id).Name),11,On ? Ink : Muted,true)]
                + SHorizontalBox::Slot().AutoWidth().Padding(0,0,4,0)[Key(Txt(On?TEXT("On"):TEXT("Off")),[Edit,Id]{Edit(Id,0);},[On]{return On;})]
                + SHorizontalBox::Slot().AutoWidth().Padding(0,0,4,0)[Key(Txt(Pin?TEXT("Unpin"):TEXT("Pin")),[Edit,Id]{Edit(Id,2);},[Pin]{return Pin;})]
                + SHorizontalBox::Slot().AutoWidth().Padding(0,0,4,0)[Key(Txt(TEXT("Up")),[Edit,Id]{Edit(Id,-1);})]
                + SHorizontalBox::Slot().AutoWidth()[Key(Txt(TEXT("Down")),[Edit,Id]{Edit(Id,1);})]
            ];
        }
        auto Unsupported=Label(Txt(TEXT("UNAVAILABLE   /   Independent heart rate, ECG, pulse waveform, SpO₂, capnography, invasive pressure and EEG require separate signal models.")),10,Muted);
        Unsupported->SetAutoWrapText(true);
        Scroll->AddSlot().Padding(0,12,8,0)[Unsupported];
    }

    void Equipment()
    {
        using namespace MonitorUI;
        using namespace LabMonitor;
        const auto Note=[this](const TCHAR* Message)
        {
            auto L=Label(Txt(Message),11,Muted);
            L->SetAutoWrapText(true);
            Scroll->AddSlot().Padding(0,5,12,14)[L];
        };
        if (M->Layout.Profile==LabMonitor::All)
        {
            Note(TEXT("All available displays direct simulation data. Select a care preset to work with sensors, spot checks and missing readings."));
            Scroll->AddSlot()[Key(Txt(TEXT("Use paramedic equipment")),[this]{
                M->SetProfile(Ambulance); EquipmentChanged(); Refresh();
            })];
            return;
        }
        Note(TEXT("Illustrative equipment presets for both patients. Select A or B to attach or disconnect individual sensors."));
        Scroll->AddSlot().Padding(0,0,8,12)
        [
            SNew(SHorizontalBox)
            + SHorizontalBox::Slot().FillWidth(1).Padding(0,0,4,0)[Key(Live([this]{return FString(TEXT("Region · "))+Regions[M->Region];}),[this]{
                M->Region=(M->Region+1)%3; EquipmentChanged(); Refresh();
            })]
            + SHorizontalBox::Slot().FillWidth(1)[Key(Live([this]{return FString(TEXT("Era · "))+Eras[M->Era];}),[this]{
                M->Era=(M->Era+1)%3; EquipmentChanged(); Refresh();
            })]
        ];
        Scroll->AddSlot().Padding(0,0,8,15)[Key(Live([this]{return FString::Printf(TEXT("Cuff and probe interval   /   %d seconds"),M->Interval);}),[this]{
            M->SetInterval(M->Interval==60 ? 300 : M->Interval==300 ? 15 : 60);
            for (int32 I=0; I<2; ++I) { Lab->SampleMonitor(I); M->Mark(I,TEXT("Interval")); }
        })];
        for (int32 Id : TArray<int32>{Pulse,Temperature,Systolic,Breathing,Awareness})
        {
            Scroll->AddSlot().Padding(0,0,8,12)
            [
                SNew(SHorizontalBox)
                + SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center)
                [
                    SNew(SVerticalBox)
                    + SVerticalBox::Slot().AutoHeight()[Label(Txt(Id==Systolic?TEXT("Blood pressure"):Channel(Id).Name),12,Ink,true)]
                    + SVerticalBox::Slot().AutoHeight()[Label(Live([this,Id]{return FString(SourceName(M->Source(Lab->Selected,Id)));}),10,Muted)]
                ]
                + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
                [
                    SNew(SBox).Visibility_Lambda([this,Id]{
                        const auto Source=M->Source(Lab->Selected,Id);
                        return Source==ESource::None || Source==ESource::Manual ? EVisibility::Collapsed : EVisibility::Visible;
                    })
                    [
                        Key(Live([this,Id]{return FString(M->Connected(Lab->Selected,Id)?TEXT("Disconnect"):TEXT("Attach"));}),
                            [this,Id]{
                                const int32 P=Lab->Selected;
                                M->SetConnected(P,Id==Systolic?Pressure:Bit(Id),!M->Connected(P,Id));
                                EquipmentChanged(P);
                            },[this,Id]{return !M->Connected(Lab->Selected,Id);})
                    ]
                ]
            ];
        }
        Note(TEXT("Manual values come from Check now. Separate points show intermittent readings. A disconnected sensor leaves a gap and retains the last reading with its age."));
    }

    TWeakObjectPtr<APhysiologyLabGameMode> Lab;
    LabMonitor::FMonitor* M=nullptr;
    TSharedPtr<SVerticalBox> Bar;
    TSharedPtr<SScrollBox> Scroll;
    TSharedPtr<SComboButton> Preset;
    int32 Page=0;
};

TSharedRef<SWidget> APhysiologyLabGameMode::BuildMonitor()
{
    return SAssignNew(MonitorWidget, SLabMonitorPanel).Lab(this);
}

void APhysiologyLabGameMode::ResetMonitor()
{
    Monitor.Reset();
    if (MonitorWidget) { MonitorWidget->Refresh(); }
}

void APhysiologyLabGameMode::SetupTrends(int32 Index)
{
    using namespace LabMonitor;
    Monitor.SetProfile(All);
    Monitor.bCompare=Index>=0;
    Monitor.Window=Index==2 ? 3600. : Index<0 ? 30. : 300.;
    if (Index>=0)
    {
        Monitor.Layout.Pinned=Index==0 ? Bit(Pain)|Bit(Walking) :
            Index==1 ? Bit(TotalLoss)|Bit(ExternalLoss)|Bit(LossRate) : Bit(Temperature)|Bit(Pulse);
    }
    if (MonitorWidget) {MonitorWidget->ShowPage(Index==1?3:0);}
}

void APhysiologyLabGameMode::ShowLossTrends()
{
    if (MonitorWidget && Monitor.Layout.Profile==LabMonitor::All && !Monitor.Restricted())
    {
        Monitor.Window=3600;
        Monitor.bCompare=true;
        MonitorWidget->ShowPage(3);
    }
}

void APhysiologyLabGameMode::MonitorSmoke()
{
#if WITH_DEV_AUTOMATION_TESTS
    static int32 Frame=0;
    ++Frame;
    auto Capture=[](const TCHAR* Name)
    {
        FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir()/Name,true,false);
    };
    if (Frame==35) { Capture(TEXT("MonitorReady.png")); }
    if (Frame==43) { LoadCase(8); Run(true); }
    if (Frame==200 && CanTreat())
    {
        Monitor.Window=3600;
        StepTime(600);
        Monitor.bCompare=true;
        Dispatch(ELabCareStage::Surgery);
    }
    if (Frame==355) { StepTime(600); }
    if (Frame==375) { Capture(TEXT("MonitorCompare.png")); }
    if (Frame==390) { Monitor.SetFrozen(Monitor.Now()); Monitor.Cursor=670; Select(0); }
    if (Frame==409) { Capture(TEXT("MonitorReview.png")); }
    if (Frame==420)
    {
        Select(1);
        Monitor.SetFrozen(-1);
        Monitor.bCompare=false;
        Monitor.SetProfile(LabMonitor::Ambulance);
        if (MonitorWidget) { MonitorWidget->Refresh(); }
        Monitor.Window=300;
        for (int32 I=0; I<2; ++I) { SampleMonitor(I,true,true); }
        StepTime(120);
        Monitor.SetConnected(1, LabMonitor::Bit(LabMonitor::Pulse), false);
        SampleMonitor(1);
        StepTime(60);
    }
    if (Frame==448) { Capture(TEXT("MonitorGap.png")); }
    if (Frame==460)
    {
        Monitor.SetConnected(1, LabMonitor::Bit(LabMonitor::Pulse), true);
        SampleMonitor(1);
        StepTime(60);
        if (MonitorWidget) { MonitorWidget->Refresh(); }
    }
    if (Frame==477) { Capture(TEXT("MonitorReattach.png")); }
    if (Frame==488 && MonitorWidget) { MonitorWidget->ShowPage(2); }
    if (Frame==508) { Capture(TEXT("MonitorGear.png")); }
    if (Frame==516 && MonitorWidget) { MonitorWidget->ShowPage(1); }
    if (Frame==536) { Capture(TEXT("MonitorChannels.png")); }
    if (Frame==540)
    {
        Monitor.SetAccess(LabMonitor::EAccess::Learner,LabMonitor::FirstAid);
        if (MonitorWidget) { MonitorWidget->ShowPage(0); MonitorWidget->Observe(); }
    }
    if (Frame==572) { Capture(TEXT("MonitorLearner.png")); }
    if (Frame==575) { Monitor.SetAccess(LabMonitor::EAccess::Sandbox,0); LoadCase(0); bShowMonitor=false; }
    if (Frame==598) { Capture(TEXT("MonitorHidden.png")); }
    if (Frame==610) { FPlatformMisc::RequestExit(false); }
#endif
}
