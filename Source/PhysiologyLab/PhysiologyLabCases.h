#pragma once

#include "HumanPhysiologyModel.h"

class UHumanPhysiologyComponent;

enum class ELabCareStage : uint8 { FirstAid, Paramedic, EmergencyDepartment, Surgery };
enum class ELabSurface : uint8 { Concrete, Turf, CrashMat };
enum class ELabLanding : uint8 { Feet, LeftSide, Back };

struct FLabSettings
{
    double Height = 2.5;
    ELabSurface Surface = ELabSurface::Concrete;
    ELabLanding Landing = ELabLanding::LeftSide;
    double MatCm = 10;
    bool bPhysics = true;
    bool bTwin = false;
    int32 LaneA = 0; // 0 mirrors B, 1 concrete, 2 thin mat, 3 thick mat
    int32 AuthoredKind = 1; // 0 is the explicit no-injury control
    int32 AuthoredSite = 3;
    double RoadSpeedKmh = 40.0;
    double ExposureMinutes = 60.0;
    double Intensity = 1.0;
};

struct FLabImpact
{
    double Speed = 0.0;
    double Energy = 0.0;
    double StoppingDistance = 0.0;
    double AverageG = 0.0;
    double FlightSeconds = 0.0;
};

struct FLabInjury
{
    EHumanRegion Region;
    EHumanInjury Kind;
    const TCHAR* Site;
    double Severity;
    double Bleeding;
    double Contamination = 0.0;
    bool bRetainedObject = false;
    FName EvidenceBone = NAME_None;
    FVector LocalOffset = FVector::ZeroVector;
    double InitialLitres = 0;
};

struct FLabCase
{
    const TCHAR* Name;
    const TCHAR* Brief;
    TArray<FLabInjury> Injuries;
    double CoolingCPerHour = 0.0;
    double InitialSeconds = 0.0;
};

const TArray<FLabCase>& GetLabCases();
FLabCase ConfigureLabCase(int32 Index, const FLabSettings& Settings, FLabImpact& Impact, double MassKg);
FName LabSiteBone(const FLabInjury& Injury);
FString LabCarePlan(const FHumanBodyState& Body);
void ApplyLabInjury(UHumanPhysiologyComponent& Patient,const FLabInjury& Injury);
void StartLabCase(UHumanPhysiologyComponent& Patient, const FLabCase& Scenario);
int32 ApplyLabCare(UHumanPhysiologyComponent& Patient, ELabCareStage Stage);
FString DescribeLabCare(const FHumanBodyState& Body, ELabCareStage Stage);
FString DescribeLabPatient(const UHumanPhysiologyComponent& Patient, const FLabCase& Scenario);
