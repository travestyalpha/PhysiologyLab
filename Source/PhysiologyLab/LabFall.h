#pragma once
#include "PhysiologyLabCases.h"

namespace LabFall
{
    struct FSurface
    {
        ELabSurface Kind = ELabSurface::Concrete;
        double Cm = 0;
        FString Label() const;
        double StrokeCm() const { return Cm * 0.75; }
        double Stiffness() const { return Cm>0 ? 48000.0/Cm : 0; }
        double Damping() const { return 1.6*FMath::Sqrt(Stiffness()); }
    };
    FSurface Surface(const FLabSettings& Settings, int32 Lane);
    const TCHAR* Request(ELabLanding Landing);
    const TCHAR* Site(EHumanRegion Region);
    const TCHAR* KindName(int32 Choice);
    FLabInjury Preset(const FLabSettings& Settings);
    bool MapRegion(FName Bone,EHumanRegion& Out);

    struct FContact
    {
        FName Bone;
        FVector PositionCm = FVector::ZeroVector;
        FVector BeforeMps = FVector::ZeroVector;
        FVector ImpulseNs = FVector::ZeroVector;
        double Seconds = 0, PadSpeed = 0, CompressionCm = 0;
        bool bVelocity = false, bOffPad = false;
        double Approach() const { return bVelocity ? FMath::Max(0.,PadSpeed-BeforeMps.Z) : 0.; }
        double Score() const { return 0.5*Approach()*FMath::Abs(ImpulseNs.Z); }
        int32 SiteIndex = INDEX_NONE;
        FString Region() const;
    };

    const TArray<FName>& Joints();
    struct FPose
    {
        double Seconds=0,Travel=0;
        TArray<FVector> Points;
    };

    struct FGameFrame
    {
        double SceneS, DeltaS, LiveSpeed;
    };

    struct FHistory
    {
        FSurface Pad;
        ELabLanding Requested = ELabLanding::LeftSide;
        double Height = 0, PeakTravel = 0, PeakRebound = 0, ReleaseTime = 0;
        FVector LaunchMps = FVector::ZeroVector, SpinDeg = FVector::ZeroVector;
        bool bPhysics = false, bFallback = false;
        int32 Omitted = 0;
        TArray<FContact> Hits;
        TArray<FPose> Poses;
        TArray<FGameFrame> Frames;
        FString Assigned;
        FString Match() const;
        FString Summary() const;
        bool Append(const FContact& C, FLabCase& Actual);
    };
}
