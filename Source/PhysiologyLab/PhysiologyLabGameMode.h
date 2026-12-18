#pragma once

#include "GameFramework/GameModeBase.h"
#include "GameFramework/PlayerController.h"
#include "PhysiologyLabCases.h"
#include "LabMonitor.h"
#include "LabTrial.h"
#include "PhysiologyLabGameMode.generated.h"

class ACameraActor;
class ASkeletalMeshActor;
class SWidget;
class UHumanPhysiologyComponent;
class UStaticMesh;
class UMaterialInterface;
class UMaterialInstanceDynamic;
class UPointLightComponent;
class UStaticMeshComponent;
class USkeletalMeshComponent;
class UPoseableMeshComponent;
class UAnimSequence;
class USkeletalMesh;
class SLabView;
class SScrollBox;

UCLASS()
class ALabPlayerController : public APlayerController
{
    GENERATED_BODY()
public:
    ALabPlayerController() { bShouldPerformFullTickWhenPaused = true; }
    virtual bool InputKey(const FInputKeyEventArgs& Params) override;
};

UCLASS()
class APhysiologyLabGameMode : public AGameModeBase
{
    GENERATED_BODY()

public:
    APhysiologyLabGameMode();
    virtual void StartPlay() override;
    virtual void Tick(float DeltaSeconds) override;
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
    friend class SLabView;
    friend class SCoreRoot;
    friend class ALabPlayerController;
    bool bLibrary=false, bFocusMode=false, bConfirmLeave=false, bFinishRequested=false;
    int32 CoreCase=INDEX_NONE, RecoveredRuns=0;
    float SavedMaxFrameTime=0;
    int32 Options[3]={0,0,0};
    bool Guided() const {return CoreCase>=0;}
    FString Choice(int32 Index) const;
    FString CoreStatus() const;
    void ToLibrary();
    void Sandbox();
    void StartCore(int32 Index);
    void FinishCore();
    void ChangeOption(int32 Index);
    void OpenHistory();
    bool CoreKey(FKey Key);
    void CoreSmoke();
    void SetupTrends(int32 Index);
    TSharedRef<SWidget> WrapCore(TSharedRef<SWidget> Contents);
    TSharedRef<SWidget> BuildLibrary();
    TSharedRef<SWidget> BuildCoreControls();
    TSharedPtr<SScrollBox> ReviewScroll;
    bool bCoreSmoke=false, bProfiling=false, bPairProfile=false;
    void ProfilePair();
    void Headless();
    void BeginProfile();
    void RunProfile();
    UPROPERTY() TArray<TObjectPtr<ASkeletalMeshActor>> ProfileActors;
    UPROPERTY() TArray<TObjectPtr<UHumanPhysiologyComponent>> ProfilePatients;
    TArray<double> ProfileTimes;
    double ProfileLast=0, ProfileTime=0;
    int32 ProfileFrame=0, ProfileIndex=0;
    uint64 ProfileMemory=0;
    FString ProfileResults;
    friend class SLabMonitorPanel;
    friend class SMonitorTrace;
    TSharedPtr<class SLabMonitorPanel> MonitorWidget;
    struct FHighlight
    {
        UPointLightComponent* Glow;
        USkeletalMeshComponent* Skin;
        UMaterialInstanceDynamic* Material;
    };
    struct FSubject
    {
        ASkeletalMeshActor* Actor = nullptr;
        UPoseableMeshComponent* SeatedPose = nullptr;
        UStaticMeshComponent* Airbag = nullptr;
        TArray<FHighlight> Highlights;
        UHumanPhysiologyComponent* Body = nullptr;
        AActor* Apparatus = nullptr;
        UStaticMeshComponent* Pad = nullptr;
        TMap<FName,FVector> Velocities;
        double BeforePadSpeed = 0;
        FLabCase LocalCase = {};
        FVector Origin;
        bool bReleased = false;
        bool bContact = false;
        FName HitBone;
        double ContactTime = 0.0;
        double MaxImpulse = 0.0;
        double ContactSpeed = 0.0;
    };
    FSubject Subjects[2];
    UPROPERTY() TObjectPtr<USkeletalMesh> MannyAsset;
    UPROPERTY() TObjectPtr<USkeletalMesh> QuinnAsset;
    int32 FocusSite = INDEX_NONE;
    bool bShowSurface = false;
    void AccountSurface(int32 I,const FHumanBodyState& State);
    void EvidenceSmoke();
    void PreparePad(FSubject& Subject);
    void ReadFallMotion(int32 I);
    void RecordFallHit(int32 I, FName Bone, FVector Position, FVector Impulse, bool bOffPad);
    FString EvidenceText() const;
    void SelectSite(int32 I,int32 Site);
    FString PatientName(int32 I) const;
    void FallSmoke();
    UPROPERTY() TObjectPtr<ACameraActor> Camera;
    UPROPERTY() TObjectPtr<UStaticMesh> Cube;
    UPROPERTY() TObjectPtr<UStaticMesh> Cylinder;
    UPROPERTY() TObjectPtr<UStaticMesh> Sphere;
    UPROPERTY() TObjectPtr<UMaterialInterface> Finish;
    UPROPERTY() TObjectPtr<UMaterialInterface> InjuryOverlay;
    UPROPERTY() TObjectPtr<UAnimSequence> Idle;
    UPROPERTY() TObjectPtr<UAnimSequence> Walk;
    UPROPERTY() TObjectPtr<UAnimSequence> Falling;
    UPROPERTY() TObjectPtr<UAnimSequence> Landing;
    UPROPERTY() TObjectPtr<UAnimSequence> Jog;
    UPROPERTY() TObjectPtr<ASkeletalMeshActor> Responder;
    UPROPERTY() TObjectPtr<UPoseableMeshComponent> MedicPose;
    UPROPERTY() TObjectPtr<UStaticMeshComponent> Dressing;
    UPROPERTY() TObjectPtr<AActor> Ground;
    TSharedPtr<SWidget> Overlay;
    TSharedPtr<SScrollBox> Readout;
    LabMonitor::FMonitor Monitor;
    LabTrial::FRun Trial, Branch;
    UPROPERTY() TObjectPtr<UHumanPhysiologyComponent> FirstDispatch;
    int32 TrialMinutes = 0, AuditStart = 0;
    double Elapsed[2] = {};
    double OtherDelay = 300;
    bool bDebrief = false, bViewBranch = false;
    FString ReviewText, LastKit[2];
    FLabSettings TrialSettings;
    bool BeginTrial();
    bool ResetTrial();
    void TrialStep(int32 Index, double Seconds);
    void CheckEndpoint();
    void CloseTrial(LabTrial::EStatus Status, const FString& Reason);
    void TrialEvent(int32 Patient, const FString& Text, bool bPrivate = false);
    void ShowReview(bool bBranch);
    void BranchTrial();
    LabTrial::FRun& Reviewed() { return bViewBranch ? Branch : Trial; }
    bool NeedsSave() const { return (Trial.Closed() && !Trial.bSaved) || (Branch.Closed() && !Branch.bSaved); }
    TSharedRef<SWidget> BuildDebrief();
    void TrialSmoke();
    bool bShowMonitor = true;
    bool bShowRecords = true;
    static constexpr double MonitorWidth = 460;
    static constexpr double RecordWidth = 352;
    void SampleMonitor(int32 Index, bool bForce = true, bool bCheck = false, bool bGap = false);
    void AdvancePair(double Seconds);
    TSharedRef<SWidget> BuildMonitor();
    void ResetMonitor();
    void MonitorSmoke();
    void ShowLossTrends();
    int32 CaseIndex = 0;
    int32 Selected = 1;
    bool bWide = false;
    bool bShowStats = false;
    bool bShowPins = true;
    bool bRunning = false;
    bool bStarted = false;
    bool bSlow = false;
    bool bResponding = false;
    bool bAutoMedic = false;
    bool bAutoSent = false;
    double SceneSeconds = 0.0;
    double CareSeconds = 0.0;
    double ResponseDelay = 0.0;
    double ClinicalRate = 1.0;
    double Yaw = -24.0;
    double Pitch = 13.0;
    double Zoom = 1.0;
    FVector Pan = FVector::ZeroVector;
    FVector2D ViewSize = FVector2D(1200, 750);
    double PanelWidth = MonitorWidth + RecordWidth;
    FVector Focus;
    FLabSettings Settings;
    FLabCase Scenario = {};
    FLabImpact Impact;
    ELabCareStage CareStage = ELabCareStage::FirstAid;
    FString PatientText[2];
    FString CareFeedback;
    FName CareBone;
    int32 CareId = 0;
    void BuildStage();
    void CreateMannequins();
    void PrepareApparatus(FSubject& Subject);
    UStaticMeshComponent* AddShape(AActor& Parent, UStaticMesh* Mesh, FVector Position, FVector Dimensions,
        FLinearColor Color, FRotator Rotation = FRotator::ZeroRotator);
    void SetClip(USkeletalMeshComponent& Mesh, UAnimSequence* Clip, bool bLoop = true);
    void PoseScene(FSubject& Subject);
    void PoseRider(FSubject& Subject, double SinceContact);
    void Release(FSubject& Subject, FVector Velocity, FVector Spin);
    void Contact(FSubject& Subject, FName Bone, double Speed);
    UFUNCTION()
    void BodyHit(UPrimitiveComponent* HitComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp,
        FVector NormalImpulse, const FHitResult& Hit);
    void ConnectViewport();
    void LoadCase(int32 Index);
    void Run(bool bPlay);
    void Replay();
    void StepTime(double Seconds);
    void RefreshPatients();
    void UpdateGlows();
    FHighlight MakeHighlight(FSubject& Subject);
    void Dispatch(ELabCareStage Stage);
    void AnimateMedic(double Seconds);
    void FinishCare();
    void AimCamera(bool bSnap = false);
    void Select(int32 Index, bool bBoth = false);
    FVector InjuryPoint(int32 Index, const FLabInjury& Injury) const;
    bool CanTreat() const;
    FString Phase() const;
    FString Summary() const;
    FString Findings() const;
    FString SettingText() const;
    FString ImpactText() const;
    TSharedRef<SWidget> BuildOverlay();
};
