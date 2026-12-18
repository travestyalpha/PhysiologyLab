#include "PhysiologyLabGameMode.h"

#include "Animation/SkeletalMeshActor.h"
#include "Components/PoseableMeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "HumanPhysiologyComponent.h"

namespace
{
    void AimSegment(UPoseableMeshComponent& Pose, FName Start, FName End, FVector Direction, double Alpha)
    {
        FTransform Joint = Pose.GetBoneTransformByName(Start, EBoneSpaces::WorldSpace);
        const FVector Tip = Pose.GetBoneLocationByName(End, EBoneSpaces::WorldSpace);
        const FQuat Delta = FQuat::FindBetweenNormals((Tip - Joint.GetLocation()).GetSafeNormal(), Direction.GetSafeNormal());
        Joint.SetRotation(FQuat::Slerp(FQuat::Identity, Delta, Alpha) * Joint.GetRotation());
        Pose.SetBoneTransformByName(Start, Joint, EBoneSpaces::WorldSpace);
    }

    int32 Priority(const FHumanInjuryRecord& Injury, ELabCareStage Stage)
    {
        if (Injury.HealingFraction >= 1.0) { return -1; }
        if (Stage == ELabCareStage::Surgery && (Injury.bRetainedObject || Injury.bTourniquet)) { return 12; }
        if (Injury.Kind == EHumanInjury::InternalBleeding)
        {
            return Stage == ELabCareStage::Surgery && !Injury.bDefinitiveControl ? 11 : 0;
        }
        if (Stage == ELabCareStage::EmergencyDepartment && Injury.Contamination > 0.0) { return 10; }
        if (Injury.BleedingLitresPerHour > 0.4) { return 10; }
        if (Injury.bRetainedObject || Injury.Kind == EHumanInjury::Burn) { return 8; }
        if (Injury.Kind == EHumanInjury::Fracture) { return 7; }
        if (Injury.Kind == EHumanInjury::Sprain) { return 5; }
        return 2;
    }
}

bool APhysiologyLabGameMode::CanTreat() const
{
    return Trial.Active() && Subjects[0].bContact && Subjects[1].bContact &&
        SceneSeconds >= Subjects[1].ContactTime + 2.5 && !bResponding;
}

void APhysiologyLabGameMode::Dispatch(ELabCareStage Stage)
{
    if (!CanTreat()) { return; }
    const FHumanBodyState Body = Subjects[1].Body->GetBodyState();
    TrialEvent(1,FString::Printf(TEXT("%s requested / %.0f s delay"),LabTrial::Team(Stage),ResponseDelay));
    if (Body.bDead)
    {
        CareFeedback = TEXT("Quinn has died. Replay the incident to try earlier care.");
        return;
    }
    if (!Trial.Learner() && !FirstDispatch)
    {
        FirstDispatch = DuplicateObject<UHumanPhysiologyComponent>(Subjects[1].Body,GetTransientPackage());
        Trial.DispatchState = Body;
        Trial.Delay = ResponseDelay;
        Trial.Stage = Stage;
        OtherDelay = ResponseDelay==0 ? 300 : 0;
    }
    if (Selected != 1) { Select(1); }
    CareStage = Stage;
    CareId = 0;
    CareBone = TEXT("spine_04");
    int32 Best = -1;
    for (const auto& Injury : Body.Injuries)
    {
        const int32 Score = Priority(Injury, Stage);
        if (Score > Best && Subjects[1].LocalCase.Injuries.IsValidIndex(Injury.Id - 1))
        {
            Best = Score;
            CareId = Injury.Id;
            CareBone = LabSiteBone(Subjects[1].LocalCase.Injuries[Injury.Id - 1]);
        }
    }
    bAutoSent = true;
    bResponding = true;
    CareSeconds = 0.0;
    CareFeedback = TEXT("Responder approaching Quinn.");
    auto* Mesh = Responder->GetSkeletalMeshComponent();
    MedicPose->SetVisibility(false);
    Mesh->SetVisibility(true);
    SetClip(*Mesh, Jog);
    Responder->SetActorHiddenInGame(false);
    SampleMonitor(1);
    Monitor.Mark(1, TEXT("Dispatch"));
    if (ResponseDelay > 0.0)
    {
        // Both matched patients experience the same time before the team arrives.
        AdvancePair(ResponseDelay);
        CheckEndpoint();
        if (!Trial.Active()) { return; }
        Monitor.Mark(1, TEXT("Arrival"));
    }
    TrialEvent(1,TEXT("Responder animation started"));
    AnimateMedic(0.0);
    Run(true);
}

void APhysiologyLabGameMode::AnimateMedic(double Seconds)
{
    CareSeconds += Seconds;
    const auto* PatientMesh = Subjects[1].Actor->GetSkeletalMeshComponent();
    const FVector Target = CareId > 0 ? InjuryPoint(1, Subjects[1].LocalCase.Injuries[CareId - 1])
        : PatientMesh->GetSocketLocation(CareBone);
    const FVector Pelvis = PatientMesh->GetSocketLocation(TEXT("pelvis"));
    FVector Side = (Target - Pelvis).GetSafeNormal2D();
    if (Side.IsNearlyZero()) { Side = FVector::RightVector; }
    if (CareId == 0 || FVector::Dist2D(Pelvis, Target) < 25) { Side = FVector::RightVector; }
    const double Remaining = FMath::Max(0.0, 1.8 - CareSeconds);
    FVector Position = Target + Side * (57.0 + Remaining * 240.0);
    Position.Z = 1.0;
    const FRotator Facing(0, (-Side).Rotation().Yaw - 90, 0);
    Responder->SetActorLocationAndRotation(Position, Facing);
    if (CareSeconds < 1.8) { return; }

    auto* Mesh = Responder->GetSkeletalMeshComponent();
    if (!MedicPose->IsVisible())
    {
        SetClip(*Mesh, Idle);
        Mesh->SetVisibility(false);
        MedicPose->SetVisibility(true);
        CareFeedback = TEXT("Assessing Quinn and providing care.");
    }
    // Drive an articulated crouch and reach from the current animation pose.
    MedicPose->CopyPoseFromSkeletalComponent(Mesh);
    const double Blend = FMath::SmoothStep(1.8, 2.6, CareSeconds);
    const double Kneel = FMath::Clamp((118.0 - Target.Z) / 70.0, 0.0, 1.0) * Blend;
    const FVector Forward = -Side;
    const FVector Up = FVector::UpVector;
    auto Hips = MedicPose->GetBoneTransformByName(TEXT("pelvis"), EBoneSpaces::WorldSpace);
    Hips.AddToTranslation(-Up * 51.0 * Kneel);
    MedicPose->SetBoneTransformByName(TEXT("pelvis"), Hips, EBoneSpaces::WorldSpace);
    AimSegment(*MedicPose, TEXT("thigh_l"), TEXT("calf_l"), Forward - Up * 0.15, Kneel);
    AimSegment(*MedicPose, TEXT("calf_l"), TEXT("foot_l"), -Up, Kneel);
    AimSegment(*MedicPose, TEXT("thigh_r"), TEXT("calf_r"), -Up, Kneel);
    AimSegment(*MedicPose, TEXT("calf_r"), TEXT("foot_r"), -Forward, Kneel);
    AimSegment(*MedicPose, TEXT("spine_01"), TEXT("neck_01"), Forward * 0.9 + Up, 0.85 * Blend);
    const FVector Aim = Target + Up * (6 + 2 * FMath::Sin(7.0 * CareSeconds));
    for (const bool bLeft : {false, true})
    {
        const FName Upper = bLeft ? TEXT("upperarm_l") : TEXT("upperarm_r");
        const FName Lower = bLeft ? TEXT("lowerarm_l") : TEXT("lowerarm_r");
        const FName Hand = bLeft ? TEXT("hand_l") : TEXT("hand_r");
        const FVector Shoulder = MedicPose->GetBoneLocationByName(Upper, EBoneSpaces::WorldSpace);
        AimSegment(*MedicPose, Upper, Lower, Aim - Shoulder - Up * 17, Blend);
        const FVector Elbow = MedicPose->GetBoneLocationByName(Lower, EBoneSpaces::WorldSpace);
        AimSegment(*MedicPose, Lower, Hand, Aim - Elbow, Blend);
    }
    if (CareSeconds >= 4.5)
    {
        FinishCare();
    }
}

void APhysiologyLabGameMode::FinishCare()
{
    bResponding = false;
    UHumanPhysiologyComponent& Patient = *Subjects[1].Body;
    const FHumanBodyState Before = Patient.GetBodyState();
    if (Before.bDead)
    {
        TrialEvent(1,TEXT("No intervention / terminal state"),true);
        CareFeedback = TEXT("Quinn died before care could take effect. Try a shorter response delay.");
        Run(false);
        return;
    }
    SampleMonitor(1); // Settle the preceding interval under the previous dressing state.
    const int32 Changes = ApplyLabCare(Patient, CareStage);
    TrialEvent(1,FString(LabTrial::Team(CareStage))+TEXT(" / assessment finished"));
    TrialEvent(1,FString::Printf(TEXT("Model interventions / %d"),Changes),true);
    SampleMonitor(1);
    Monitor.Mark(1, TEXT("Care"));
    const auto After = Patient.GetBodyState();
    if (Changes == 0)
    {
        CareFeedback = TEXT("Assessment complete. This stage has no further effective action for these findings.");
    }
    else
    {
        const auto Rate = [](const FHumanBodyState& State)
        {
            double Total = 0;
            for (const auto& Injury : State.Injuries) { Total += Injury.BleedingLitresPerHour; }
            return Total;
        };
        const double OldPain = HumanPhysiology::EstimateVitals(Before).Pain;
        CareFeedback = FString::Printf(TEXT("Care complete on Quinn\nLoss %.2f → %.2f L/h    Pain %.0f → %.0f%%"),
            Rate(Before), Rate(After), 100 * OldPain, 100 * Patient.GetVitals().Pain);
        if (After.Injuries.IsValidIndex(CareId - 1))
        {
            const auto& Injury = After.Injuries[CareId - 1];
            if (Injury.bDressed || Injury.bSplinted || Injury.bTourniquet)
            {
                auto* Mesh = Subjects[1].Actor->GetSkeletalMeshComponent();
                Dressing->AttachToComponent(Mesh, FAttachmentTransformRules::SnapToTargetNotIncludingScale, CareBone);
                Dressing->SetWorldLocation(InjuryPoint(1, Subjects[1].LocalCase.Injuries[CareId - 1]));
                Dressing->SetWorldScale3D(Injury.bSplinted ? FVector(0.28, 0.145, 0.125) : FVector(0.095, 0.14, 0.13));
                Dressing->SetVisibility(true);
            }
        }
    }
    RefreshPatients();
    // Guided comparisons run to a timed endpoint. Manual setups pause to choose the next intervention.
    Run(Guided());
}

void APhysiologyLabGameMode::PoseRider(FSubject& Subject, double SinceContact)
{
    const bool bBike = CaseIndex == 6 || CaseIndex == 7;
    const bool bBelt = CaseIndex == 2 || CaseIndex == 3;
    auto* Mesh = Subject.Actor->GetSkeletalMeshComponent();
    Mesh->SetVisibility(false);
    auto& Pose = *Subject.SeatedPose;
    Pose.SetVisibility(true);
    Pose.CopyPoseFromSkeletalComponent(Mesh);
    const FVector Forward(-1, 0, 0);
    const FVector Up = FVector::UpVector;
    const double Loading = FMath::SmoothStep(0.0, 0.11, SinceContact) *
        (1.0 - 0.73 * FMath::SmoothStep(0.12, 0.65, SinceContact));
    const double Excursion = Loading * (bBelt ? 8.0 : 25.0);
    FTransform Hips = Pose.GetBoneTransformByName(TEXT("pelvis"), EBoneSpaces::WorldSpace);
    Hips.SetLocation(Mesh->GetComponentLocation() + FVector(9, 0, bBike ? 97.0 : 70.0) + Forward * Excursion);
    Pose.SetBoneTransformByName(TEXT("pelvis"), Hips, EBoneSpaces::WorldSpace);
    const double Lean = bBike ? 0.55 : Loading * (bBelt ? 0.48 : 1.4);
    AimSegment(Pose, TEXT("spine_01"), TEXT("neck_01"), Forward * Lean + Up, 1.0);
    for (bool bLeft : {false, true})
    {
        const FName Thigh = bLeft ? TEXT("thigh_l") : TEXT("thigh_r");
        const FName Calf = bLeft ? TEXT("calf_l") : TEXT("calf_r");
        const FName Foot = bLeft ? TEXT("foot_l") : TEXT("foot_r");
        const FName Arm = bLeft ? TEXT("upperarm_l") : TEXT("upperarm_r");
        const FName Elbow = bLeft ? TEXT("lowerarm_l") : TEXT("lowerarm_r");
        const FName Hand = bLeft ? TEXT("hand_l") : TEXT("hand_r");
        AimSegment(Pose, Thigh, Calf, Forward - Up * (bBike ? 0.7 : 0.04), 1.0);
        AimSegment(Pose, Calf, Foot, Forward * (bBike ? -0.4 : 0.55) - Up, 1.0);
        AimSegment(Pose, Arm, Elbow, Forward - Up * (bBike ? 0.95 : 0.84), 1.0);
        AimSegment(Pose, Elbow, Hand, Forward + Up * (bBike ? -0.33 : 0.41), 1.0);
    }
    if (Subject.Airbag)
    {
        const double Deployment = FMath::SmoothStep(0.0, 0.045, SinceContact)
            * (1.0 - FMath::SmoothStep(0.16, 0.9, SinceContact));
        Subject.Airbag->SetRelativeScale3D(FVector(0.42, 0.57, 0.62) * FMath::Max(0.002, Deployment));
    }
}
