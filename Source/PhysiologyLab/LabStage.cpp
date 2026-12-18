#include "PhysiologyLabGameMode.h"

#include "Animation/AnimSequence.h"
#include "Animation/SkeletalMeshActor.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/PoseableMeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/DirectionalLight.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "HumanPhysiologyComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "PhysicalMaterials/PhysicalMaterial.h"
#include "PhysicsEngine/PhysicsAsset.h"

namespace
{
    const FLinearColor Steel(0.16f, 0.24f, 0.31f);
    const FLinearColor Stripe(0.86f, 0.51f, 0.14f);
    const FLinearColor Rubber(0.03f, 0.045f, 0.065f);
    const FLinearColor Teal(0.02f, 0.47f, 0.56f);

    UAnimSequence* LoadClip(const TCHAR* Name)
    {
        const FString Path = FString(TEXT("/Game/Characters/Mannequins/Anims/Unarmed/")) + Name;
        return LoadObject<UAnimSequence>(nullptr, *Path);
    }
}

UStaticMeshComponent* APhysiologyLabGameMode::AddShape(AActor& Parent, UStaticMesh* Mesh,
    FVector Position, FVector Dimensions, FLinearColor Color, FRotator Rotation)
{
    if (!Parent.GetRootComponent())
    {
        auto* Root = NewObject<USceneComponent>(&Parent);
        Parent.SetRootComponent(Root);
        Parent.AddInstanceComponent(Root);
        Root->RegisterComponent();
    }
    auto* Component = NewObject<UStaticMeshComponent>(&Parent);
    Parent.AddInstanceComponent(Component);
    Component->SetupAttachment(Parent.GetRootComponent());
    Component->SetRelativeLocationAndRotation(Position, Rotation);
    Component->SetRelativeScale3D(Dimensions * 0.01);
    Component->SetStaticMesh(Mesh);
    Component->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Component->RegisterComponent();
    if (auto* Material = Component->CreateDynamicMaterialInstance(0, Finish))
    {
        Material->SetVectorParameterValue(TEXT("Color"), Color);
    }
    return Component;
}

void APhysiologyLabGameMode::BuildStage()
{
    UWorld* World = GetWorld();
    Finish = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Lab/M_LabFinish"));
    InjuryOverlay = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Lab/M_InjuryOverlay"));
    Sphere = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Sphere.Sphere"));
    Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
    Cylinder = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
    Ground = World->SpawnActor<AActor>();
    auto* Floor = AddShape(*Ground, Cube, {0, 0, -30}, {6000, 6000, 60}, FLinearColor(0.19f, 0.24f, 0.29f));
    Floor->SetCollisionProfileName(TEXT("BlockAll"));
    Floor->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
    Floor->SetCollisionResponseToAllChannels(ECR_Block);
    for (int32 Line = -15; Line <= 15; ++Line)
    {
        const FLinearColor Grid(0.25f, 0.31f, 0.36f);
        AddShape(*Ground, Cube, {Line * 100.0, 0, 0.15}, {0.64, 3000, 0.2}, Grid);
        AddShape(*Ground, Cube, {0, Line * 100.0, 0.15}, {3000, 0.64, 0.2}, Grid);
    }
    for (int32 Side = 0; Side < 4; ++Side)
    {
        const FRotator Rotation(0, Side * 90, 0);
        AddShape(*Ground, Cube, Rotation.RotateVector({1550, 0, 430}), {50, 3200, 900},
            FLinearColor(0.16f, 0.23f, 0.31f), Rotation);
        for (int32 Row = 0; Row < 3; ++Row)
        {
            AddShape(*Ground, Cube, Rotation.RotateVector({1520, 0, 70.0 + Row * 260}),
                {12, 3070, 7}, FLinearColor(0.36f, 0.49f, 0.58f), Rotation);
        }
    }
    auto Light = [World](FRotator Angle, float Brightness, bool bShadows)
    {
        auto* Actor = World->SpawnActor<ADirectionalLight>();
        auto* Source = Actor->GetComponent();
        Source->SetMobility(EComponentMobility::Movable);
        Actor->SetActorRotation(Angle);
        Source->SetIntensity(Brightness);
        Source->SetCastShadows(bShadows);
        Source->SetForwardShadingPriority(bShadows ? 2 : 0);
    };
    Light(FRotator(-56, -32, 0), 5.0f, true);
    Light(FRotator(-28, 146, 0), 3.1f, false);
    Light(FRotator(24, 32, 0), 1.3f, false);
    Camera = World->SpawnActor<ACameraActor>();
    auto* Lens = Camera->GetCameraComponent();
    Lens->bConstrainAspectRatio = false;
    Lens->PostProcessSettings.bOverride_AutoExposureMethod = true;
    Lens->PostProcessSettings.AutoExposureMethod = AEM_Manual;
    Lens->PostProcessSettings.bOverride_AutoExposureBias = true;
    Lens->PostProcessSettings.AutoExposureBias = 0.0f;
    Lens->PostProcessSettings.bOverride_AutoExposureApplyPhysicalCameraExposure = true;
    Lens->PostProcessSettings.AutoExposureApplyPhysicalCameraExposure = false;
    Lens->PostProcessSettings.bOverride_MotionBlurAmount = true;
    Lens->PostProcessSettings.MotionBlurAmount = 0.0f;
}

void APhysiologyLabGameMode::CreateMannequins()
{
    Idle = LoadClip(TEXT("MM_Idle"));
    Walk = LoadClip(TEXT("Walk/MF_Unarmed_Walk_Fwd"));
    Jog = LoadClip(TEXT("Jog/MF_Unarmed_Jog_Fwd"));
    Falling = LoadClip(TEXT("Jump/MM_Fall_Loop"));
    Landing = LoadClip(TEXT("Jump/MM_Land"));
    USkeletalMesh* Manny = LoadObject<USkeletalMesh>(nullptr, TEXT("/Game/Characters/Mannequins/Meshes/SKM_Manny_Simple"));
    USkeletalMesh* Quinn = LoadObject<USkeletalMesh>(nullptr, TEXT("/Game/Characters/Mannequins/Meshes/SKM_Quinn_Simple"));
    ensureAlwaysMsgf(Manny && Quinn && Idle && Walk && Jog && Falling && Landing, TEXT("Lab mannequin content missing"));
    for (int32 Index = 0; Index < 2; ++Index)
    {
        FSubject& Subject = Subjects[Index];
        Subject.Origin = FVector(0, Index == 0 ? -210.0 : 210.0, 0);
        Subject.Actor = GetWorld()->SpawnActor<ASkeletalMeshActor>();
#if WITH_EDITOR
        Subject.Actor->SetActorLabel(Index == 0 ? TEXT("Manny - control") : TEXT("Quinn - patient"));
#endif
        auto* Mesh = Subject.Actor->GetSkeletalMeshComponent();
        Mesh->SetMobility(EComponentMobility::Movable);
        Mesh->SetSkeletalMesh(Index == 0 ? Manny : Quinn);
        Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Mesh->SetNotifyRigidBodyCollision(true);
        Mesh->OnComponentHit.AddDynamic(this, &APhysiologyLabGameMode::BodyHit);
        Mesh->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
        Subject.SeatedPose = NewObject<UPoseableMeshComponent>(Subject.Actor);
        Subject.Actor->AddInstanceComponent(Subject.SeatedPose);
        Subject.SeatedPose->SetupAttachment(Mesh);
        Subject.SeatedPose->SetSkinnedAssetAndUpdate(Mesh->GetSkeletalMeshAsset());
        Subject.SeatedPose->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Subject.SeatedPose->SetVisibility(false);
        Subject.SeatedPose->RegisterComponent();
        Subject.Body = NewObject<UHumanPhysiologyComponent>(Subject.Actor, TEXT("HumanPhysiology"));
        Subject.Body->bAdvanceAutomatically = false;
        Subject.Actor->AddInstanceComponent(Subject.Body);
        Subject.Body->RegisterComponent();
        UE_LOG(LogTemp, Display, TEXT("Lab subject %s | mesh %s | physics %s | physiology owner %s"),
            *Subject.Actor->GetName(), *GetNameSafe(Mesh->GetSkeletalMeshAsset()), *GetNameSafe(Mesh->GetPhysicsAsset()),
            *Subject.Body->GetOwner()->GetName());
    }
    Responder = GetWorld()->SpawnActor<ASkeletalMeshActor>();
#if WITH_EDITOR
    Responder->SetActorLabel(TEXT("Trauma responder"));
#endif
    auto* MedicMesh = Responder->GetSkeletalMeshComponent();
    MedicMesh->SetMobility(EComponentMobility::Movable);
    MedicMesh->SetSkeletalMesh(Manny);
    MedicMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    MedicMesh->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
    MedicPose = NewObject<UPoseableMeshComponent>(Responder);
    Responder->AddInstanceComponent(MedicPose);
    MedicPose->SetupAttachment(MedicMesh);
    MedicPose->SetSkinnedAssetAndUpdate(Manny);
    MedicPose->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    MedicPose->RegisterComponent();
    MedicPose->SetVisibility(false);
    // High-visibility teal and white service uniform. Keep the articulated silhouette.
    for (int32 Slot = 0; Slot < MedicMesh->GetNumMaterials(); ++Slot)
    {
        auto* Uniform = UMaterialInstanceDynamic::Create(Finish, Responder);
        Uniform->SetVectorParameterValue(TEXT("Color"), Slot == 0 ? Teal : FLinearColor(0.73f, 0.86f, 0.92f));
        MedicMesh->SetMaterial(Slot, Uniform);
        MedicPose->SetMaterial(Slot, Uniform);
    }
    AActor* Pad = GetWorld()->SpawnActor<AActor>();
    Dressing = AddShape(*Pad, Cube, {}, {10, 14, 5}, FLinearColor(0.88f, 0.96f, 0.97f));
    Dressing->SetVisibility(false);
}

void APhysiologyLabGameMode::PrepareApparatus(FSubject& Subject)
{
    if (Subject.Apparatus) { Subject.Apparatus->Destroy(); }
    Subject.Apparatus = GetWorld()->SpawnActor<AActor>();
    Subject.Airbag = nullptr;
    auto& Rig = *Subject.Apparatus;
    const FLinearColor White(0.76f, 0.83f, 0.86f);
    if (CaseIndex == 0)
    {
        const double H = Settings.Height * 100.0;
        const FLinearColor PadColors[] = { FLinearColor(0.34f, 0.37f, 0.40f), FLinearColor(0.105f, 0.32f, 0.20f),
            FLinearColor(0.07f, 0.29f, 0.56f) };
        const int32 SurfaceIndex = static_cast<int32>(Settings.Surface);
        AddShape(Rig, Cube, {-176, 0, 0.55}, {361, 330, 1.0}, PadColors[SurfaceIndex]);
        for (double Sign : {-1.0, 1.0})
        {
            AddShape(Rig, Cube, {-177, Sign * 159, 1.2}, {340, 2, 0.3}, White);
            AddShape(Rig, Cube, {102, Sign * 73, H * 0.5}, {15, 12, H}, Steel);
        }
        AddShape(Rig, Cube, {89, 0, H - 6}, {176, 172, 12}, Steel);
        AddShape(Rig, Cube, {1, 0, H - 4}, {3, 173, 8}, Stripe);
        AddShape(Rig, Cube, {140, -79, H * 0.5}, {8, 8, H}, White);
        for (double Z = 25; Z <= H; Z += 25)
        {
            AddShape(Rig, Cube, {134, -79, Z}, {5, 9, 2.5}, Rubber);
        }
        auto* Surface = NewObject<UPhysicalMaterial>(Subject.Actor);
        Surface->Friction = SurfaceIndex == 0 ? 0.63f : SurfaceIndex == 1 ? 0.83f : 0.9f;
        Surface->Restitution = SurfaceIndex == 2 ? 0.18f : 0.04f;
        Subject.Actor->GetSkeletalMeshComponent()->SetPhysMaterialOverride(Surface);
    }
    else if (CaseIndex >= 2 && CaseIndex <= 8)
    {
        const bool bTwoWheels = CaseIndex == 6 || CaseIndex == 7;
        const double WheelBase = bTwoWheels ? 76 : 103;
        const double Width = bTwoWheels ? 0 : 71;
        for (const double Axle : {-WheelBase, WheelBase})
        {
            for (double Y : {-Width, Width})
            {
                AddShape(Rig, Cylinder, {Axle, Y, 31}, {62, 62, 14}, Rubber, FRotator(0, 0, 90));
                AddShape(Rig, Cylinder, {Axle, Y, 31}, {42, 42, 15}, Steel, FRotator(0, 0, 90));
                if (bTwoWheels) { break; }
            }
        }
        if (bTwoWheels)
        {
            AddShape(Rig, Cube, {0, 0, 48}, {155, 9, 9}, Teal);
            AddShape(Rig, Cube, {-64, 0, 72}, {7, 7, 93}, Steel, FRotator(0, 0, 0));
            AddShape(Rig, Cube, {-64, 0, 115}, {8, 76, 7}, Steel);
            AddShape(Rig, Cube, {5, 0, 80}, {48, 22, 12}, Rubber);
            if (CaseIndex == 6) { AddShape(Rig, Sphere, {-25, 0, 69}, {83, 44, 57}, Stripe); }
        }
        else
        {
            // Open sled keeps the subject visible even during restraint comparisons.
            AddShape(Rig, Cube, {0, 0, 28}, {285, 140, 18}, Steel);
            AddShape(Rig, Cube, {-104, 0, 53}, {90, 136, 42}, Teal);
            AddShape(Rig, Cube, {-149, 0, 44}, {6, 132, 9}, Stripe);
            AddShape(Rig, Cube, {53, 0, 80}, {14, 58, 108}, Rubber);
            AddShape(Rig, Cube, {21, 0, 49}, {72, 62, 16}, Rubber);
            if (CaseIndex == 2 || CaseIndex == 3)
            {
                AddShape(Rig, Cube, {-16, 0, 94}, {4, 5, 74}, Rubber, FRotator(0, 0, 32));
            }
            if (CaseIndex == 2 || CaseIndex == 4)
            {
                Subject.Airbag = AddShape(Rig, Sphere, {-43, 0, 106}, {1, 1, 1}, White);
            }
            if (CaseIndex == 8) { AddShape(Rig, Cube, {15, 0, 89}, {115, 120, 67}, Teal); }
        }
    }
    else if (CaseIndex == 9)
    {
        AddShape(Rig, Cube, {-45, 48, 48}, {58, 44, 95}, Steel);
        AddShape(Rig, Cube, {-45, 48, 98}, {54, 42, 5}, Stripe);
    }
    else
    {
        AddShape(Rig, Cylinder, {0, 0, 0.5}, {248, 248, 0.7}, CaseIndex == 1 ? FLinearColor(0.11f, 0.38f, 0.56f) : Steel);
    }
    Rig.SetActorLocation(Subject.Origin);
}
