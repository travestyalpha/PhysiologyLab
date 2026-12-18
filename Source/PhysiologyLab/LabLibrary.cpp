#include "PhysiologyLabGameMode.h"
#include "Rendering/DrawElements.h"
#include "HumanPhysiologyComponent.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SScaleBox.h"
#include "Widgets/Layout/SWrapBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SLeafWidget.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"

namespace
{
    const FLinearColor Base(.006f,.014f,.027f), Card(.016f,.036f,.060f), Band(.038f,.076f,.116f);
    const FLinearColor White(.92f,.97f,1.f), Grey(.53f,.68f,.8f);
    const FLinearColor Tints[]={FLinearColor(.18f,.89f,.68f),FLinearColor(1.f,.5f,.25f),FLinearColor(.31f,.67f,1.f)};
    const TCHAR* Titles[]={TEXT("Measured fall"),TEXT("External bleeding"),TEXT("Cold exposure")};
    const TCHAR* Codes[]={TEXT("01   /   IMPACT"),TEXT("02   /   CIRCULATION"),TEXT("03   /   TEMPERATURE")};
    const TCHAR* Prompts[]={
        TEXT("Drop two identical mannequins 2.5 m onto their left sides. Compare the first contact and peak impulse."),
        TEXT("Follow a simulated left forearm wound. Compare the initial loss and the rate after care."),
        TEXT("Start after an hour of wet cold. Track core temperature as one patient receives simulated care.")};
    EVisibility Show(bool Yes) {return Yes?EVisibility::Visible:EVisibility::Collapsed;}
    TAttribute<FText> Label(TFunction<FString()> Fn)
    {
        return TAttribute<FText>::CreateLambda([Fn=MoveTemp(Fn)]{return FText::FromString(Fn());});
    }
    TSharedRef<STextBlock> Type(TAttribute<FText> Text,int32 Size,FLinearColor Color,bool Heavy=true)
    {
        return SNew(STextBlock).Text(Text).ColorAndOpacity(Color).AutoWrapText(true)
            .Font(FCoreStyle::GetDefaultFontStyle(Heavy?TEXT("Bold"):TEXT("Regular"),Size));
    }
    TSharedRef<SBorder> Fill(TSharedRef<SWidget> W,FLinearColor C,FMargin Margin)
    {
        return SNew(SBorder).BorderImage(FCoreStyle::Get().GetBrush(TEXT("WhiteBrush")))
            .BorderBackgroundColor(C).Padding(Margin)[W];
    }
    TSharedRef<SButton> KeyButton(TAttribute<FText> Title,TFunction<void()> Fn,
        FLinearColor Color=Band,bool Bright=false,int32 Font=12)
    {
        static const FButtonStyle Button=[]{
            FButtonStyle Style;
            FSlateBrush Plain=*FCoreStyle::Get().GetBrush(TEXT("WhiteBrush"));
            Style.SetNormal(Plain);
            Plain.TintColor=FLinearColor(.77f,.88f,1.f);
            Style.SetHovered(Plain);
            Plain.TintColor=FLinearColor(.6f,.72f,.85f);
            Style.SetPressed(Plain);
            return Style;
        }();
        return SNew(SButton).ButtonStyle(&Button).ButtonColorAndOpacity(Color)
            .HAlign(HAlign_Center).VAlign(VAlign_Center).ContentPadding(FMargin(12,9))
            .OnClicked_Lambda([Fn=MoveTemp(Fn)]{ Fn();return FReply::Handled(); })
            [SNew(STextBlock).Text(Title).ColorAndOpacity(Bright?Base:White)
                .Font(FCoreStyle::GetDefaultFontStyle(TEXT("Bold"),Font))];
    }

    class SCaseDiagram final : public SLeafWidget
    {
        int32 Kind=0;
    public:
        SLATE_BEGIN_ARGS(SCaseDiagram) {}
            SLATE_ARGUMENT(int32,Index)
        SLATE_END_ARGS()
        void Construct(const FArguments& Args) {Kind=Args._Index;}
        virtual FVector2D ComputeDesiredSize(float) const override {return {310,106};}
        virtual int32 OnPaint(const FPaintArgs&,const FGeometry& G,const FSlateRect&,FSlateWindowElementList& Out,
            int32 Layer,const FWidgetStyle&,bool) const override
        {
            const FLinearColor C=Tints[Kind];
            auto Line=[&](double X,double Y,double U,double V,FLinearColor Color,float Width=2)
            {
                TArray<FVector2f> P={{float(X),float(Y)},{float(U),float(V)}};
                FSlateDrawElement::MakeLines(Out,Layer+1,G.ToPaintGeometry(),P,ESlateDrawEffect::None,Color,true,Width);
            };
            auto Circle=[&](double X,double Y,double R,FLinearColor Color,float Width=2)
            {
                TArray<FVector2f> P;
                for (int32 I=0;I<=40;I++)
                {
                    double A=I*PI/20.;
                    P.Emplace(X+R*FMath::Cos(A),Y+R*FMath::Sin(A));
                }
                FSlateDrawElement::MakeLines(Out,Layer+1,G.ToPaintGeometry(),P,ESlateDrawEffect::None,Color,true,Width);
            };
            for(int J=0;J<6;J++) {Line(0,10+17*J,310,10+17*J,Band,1);}
            for(int J=0;J<18;J++) {Line(10+17*J,4,10+17*J,101,Band,1);}
            if (Kind==0)
            {
                Line(18,29,75,29,Grey,4);Line(75,29,75,88,Grey);
                Line(18,90,298,90,Grey,3);
                for(int J=0;J<13;J++){double X=J*11; Circle(83+X,16+.003*X*X,1.6,C);}
                Circle(231,82,6,C,3);
                Line(216,76,208,68,C);Line(234,70,242,55,C);Line(248,79,256,74,C);
                Line(276,13,276,85,C);Line(268,14,284,14,C);Line(268,85,284,85,C);
            }
            else if (Kind==1)
            {
                const FVector2D P[]={{8,16},{35,16},{35,36},{75,45},{115,55},{158,65},{197,74},{241,83},{300,93}};
                for(int J=1;J<9;J++) {Line(P[J-1].X,P[J-1].Y,P[J].X,P[J].Y,Grey,2);}
                for(int J=0;J<10;J++){Line(115,9+9*J,115,13+9*J,White,1);}
                Line(8,16,35,16,C,3);Line(35,16,35,36,C,3);Line(35,36,115,55,C,3);Line(115,55,300,61,C,3);
                Circle(115,55,5,C,3);Circle(300,61,3,C,3);Circle(300,93,3,Grey,3);
            }
            else
            {
                for(int J=0;J<6;J++)
                {
                    double A=J*PI/3.;
                    const double Dx=FMath::Cos(A),Dy=FMath::Sin(A);
                    Line(54,53,54+40*Dx,53+40*Dy,C,3);
                    for(double S:{-1.,1.}){Line(54+21*Dx,53+21*Dy,54+32*Dx-S*10*Dy,53+32*Dy+S*10*Dx,C,2);}
                }
                Line(120,19,195,60,C,3);Line(195,60,297,29,C,3);Line(195,60,297,93,Grey,2);
                Circle(195,60,5,C,3);Circle(297,29,4,C);
            }
            return Layer+1;
        }
    };
}

class SCoreRoot final : public SCompoundWidget
{
    TWeakObjectPtr<APhysiologyLabGameMode> Lab;
public:
    SLATE_BEGIN_ARGS(SCoreRoot) {}
        SLATE_ARGUMENT(APhysiologyLabGameMode*,Owner)
        SLATE_DEFAULT_SLOT(FArguments,Content)
    SLATE_END_ARGS()
    void Construct(const FArguments& A) {Lab=A._Owner; ChildSlot[A._Content.Widget];}
    virtual bool SupportsKeyboardFocus() const override {return true;}
    virtual FReply OnPreviewKeyDown(const FGeometry&,const FKeyEvent& E) override
    {
        if (Lab.IsValid() && !E.IsRepeat() && !E.IsControlDown() && !E.IsAltDown() && Lab->CoreKey(E.GetKey()))
        {return FReply::Handled();}
        return FReply::Unhandled();
    }
};

TSharedRef<SWidget> APhysiologyLabGameMode::WrapCore(TSharedRef<SWidget> Contents)
{
    return SNew(SCoreRoot).Owner(this)
    [
        SNew(SOverlay)
        + SOverlay::Slot()[SNew(SBox).Visibility_Lambda([this]{return Show(!bLibrary);})[Contents]]
        + SOverlay::Slot()[BuildLibrary()]
    ];
}

TSharedRef<SWidget> APhysiologyLabGameMode::BuildLibrary()
{
    auto Cases=SNew(SHorizontalBox);
    for (int32 I=0;I<3;I++)
    {
        const FLinearColor C=Tints[I];
        const TCHAR* Keys[]={TEXT("Q"),TEXT("W"),TEXT("E")};
        const FString Prefix=FString(Keys[I])+TEXT("    B   /   ");
        Cases->AddSlot().FillWidth(1).Padding(I==0?0:10,0,I==2?0:10,0)
        [
            Fill(SNew(SVerticalBox)
            + SVerticalBox::Slot().AutoHeight()[Type(FText::FromString(Codes[I]),12,C)]
            + SVerticalBox::Slot().AutoHeight().Padding(0,17,0,9)[SNew(SCaseDiagram).Index(I)]
            + SVerticalBox::Slot().AutoHeight()[Type(FText::FromString(Titles[I]),22,White)]
            + SVerticalBox::Slot().AutoHeight().Padding(0,8,0,6)[SNew(SBox).HeightOverride(83)[Type(FText::FromString(Prompts[I]),13,Grey,false)]]
            + SVerticalBox::Slot().AutoHeight().Padding(0,4,0,12)[Type(FText::FromString(I==0?TEXT("A    Concrete     /     10 min"):I==1?TEXT("A    No care     /     10 min"):TEXT("A    No care     /     60 min")),12,White)]
            + SVerticalBox::Slot().AutoHeight()[KeyButton(Label([this,I,Prefix]{return Prefix+Choice(I);}),[this,I]{ChangeOption(I);})]
            + SVerticalBox::Slot().AutoHeight().Padding(0,10,0,0)
                [KeyButton(FText::FromString(FString::Printf(TEXT("%d    Run comparison"),I+1)),[this,I]{StartCore(I);},C,true,14)],Card,FMargin(22))
        ];
    }
    auto Sheet=SNew(SVerticalBox)
        + SVerticalBox::Slot().AutoHeight()[Type(FText::FromString(TEXT("PHYSIOLOGY LAB      /      1.0      +      REFERENCE CASES")),12,Tints[0])]
        + SVerticalBox::Slot().AutoHeight().Padding(0,8,0,6)[Type(FText::FromString(TEXT("Choose a comparison")),28,White)]
        + SVerticalBox::Slot().AutoHeight()[Type(FText::FromString(TEXT("Two copies of Quinn. Change B with Q, W or E, then press 1, 2 or 3. Each run saves a report and replay.")),14,Grey,false)]
        + SVerticalBox::Slot().AutoHeight().Padding(0,24,0,20)[Cases]
        + SVerticalBox::Slot().AutoHeight()
        [
            SNew(SHorizontalBox)
            + SHorizontalBox::Slot().AutoWidth()[KeyButton(FText::FromString(TEXT("S    Experimental sandbox")),[this]{Sandbox();})]
            + SHorizontalBox::Slot().AutoWidth().Padding(10,0)[KeyButton(FText::FromString(TEXT("H    Saved trials")),[this]{OpenHistory();})]
            + SHorizontalBox::Slot().AutoWidth()[KeyButton(Label([this]{return FString(bFocusMode?TEXT("X    Large readout on"):TEXT("X    Large readout off"));}),[this]{bFocusMode=!bFocusMode;})]
            + SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center).Padding(18,0)[Type(Label([this]{
                if (RecoveredRuns) {return FString::Printf(TEXT("%d interrupted. See saved trials."),RecoveredRuns);}
                return FString(TEXT("Synthetic data   /   No clinical validation"));
            }),11,Grey)]
        ]
        + SVerticalBox::Slot().AutoHeight().Padding(0,12,0,0)[Type(Label([this]{return Monitor.Notice;}),12,Tints[1])];
    return SNew(SBorder).Visibility_Lambda([this]{return Show(bLibrary);})
        .BorderImage(FCoreStyle::Get().GetBrush(TEXT("WhiteBrush"))).BorderBackgroundColor(Base).Padding(18)
        [SNew(SScaleBox).Stretch(EStretch::ScaleToFit)
            [SNew(SBox).WidthOverride(1130).HeightOverride(680).VAlign(VAlign_Center)[Sheet]]];
}

TSharedRef<SWidget> APhysiologyLabGameMode::BuildCoreControls()
{
    auto Bar=SNew(SWrapBox).UseAllottedSize(true);
    auto Add=[Bar](TSharedRef<SButton> Button){Bar->AddSlot().Padding(0,0,6,5)[Button];};
    Add(KeyButton(Label([this]{return FString(bRunning?TEXT("Space   Pause"):TEXT("Space   Resume"));}),[this]{CoreKey(EKeys::SpaceBar);}));
    Add(KeyButton(FText::FromString(TEXT("F   Finish + export")),[this]{FinishCore();},Tints[0],true));
    Add(KeyButton(FText::FromString(TEXT("A")),[this]{Select(0);}));
    Add(KeyButton(FText::FromString(TEXT("B")),[this]{Select(1);}));
    Add(KeyButton(FText::FromString(TEXT("V   Both")),[this]{Select(1,true);}));
    Add(KeyButton(FText::FromString(TEXT("M   Trends")),[this]{bShowMonitor=!bShowMonitor;}));
    Add(KeyButton(FText::FromString(TEXT("X   Readout")),[this]{CoreKey(EKeys::X);}));
    Add(KeyButton(Label([this]{return FString(bConfirmLeave?TEXT("Esc   Confirm stop"):TEXT("Esc   Cases"));}),[this]{ToLibrary();}));
    return SNew(SVerticalBox).Visibility_Lambda([this]{return Guided()?EVisibility::SelfHitTestInvisible:EVisibility::Collapsed;})
    + SVerticalBox::Slot().AutoHeight()
    [
        Fill(SNew(SVerticalBox)
        + SVerticalBox::Slot().AutoHeight()[Type(Label([this]{
            return Guided()?FString(Titles[CoreCase])+TEXT("     /     ")+(CoreCase==0?TEXT("A  concrete"):TEXT("A  no care"))+TEXT("     B  ")+Choice(CoreCase):FString();
        }),14,Tints[0])]
        + SVerticalBox::Slot().AutoHeight().Padding(0,6,0,0)[Type(Label([this]{return CoreStatus();}),12,White,false)],Card,FMargin(16,12))
    ]
    + SVerticalBox::Slot().FillHeight(1)[SNullWidget::NullWidget]
    + SVerticalBox::Slot().AutoHeight()
    [
        Fill(SNew(SVerticalBox)
        + SVerticalBox::Slot().AutoHeight().Padding(0,0,0,9)
        [SNew(SBox).Visibility_Lambda([this]{return Show(bFocusMode);})[Type(Label([this]{
            if (!Guided()) {return FString();}
            auto Read=[this](int32 I){
                auto& P=*Subjects[I].Body;
                if (CoreCase==0) {return FString::Printf(TEXT("%.1f N·s"),Subjects[I].MaxImpulse);}
                auto B=P.GetBodyState();
                return CoreCase==1?FString::Printf(TEXT("%.0f mL"),B.ExternalLossLitres*1000):FString::Printf(TEXT("%.1f °C"),B.CoreTemperatureC);
            };
            return FString(CoreCase==0?TEXT("Peak"):CoreCase==1?TEXT("External loss"):TEXT("Core"))+TEXT("    A   ")+Read(0)+TEXT("      B   ")+Read(1);
        }),22,White)]]
        + SVerticalBox::Slot().AutoHeight()[Bar],Card,FMargin(14,8))
    ];
}
