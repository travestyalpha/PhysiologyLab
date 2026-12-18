#pragma once

#include "CoreMinimal.h"
#include "HumanPhysiologyModel.generated.h"

UENUM(BlueprintType)
enum class EHumanDetail : uint8 { Simple, Standard, Detailed };

UENUM(BlueprintType)
enum class EHumanRegion : uint8
{
    Head, Chest, Abdomen, LeftArm, RightArm, LeftLeg, RightLeg, LeftFoot, RightFoot
};

UENUM(BlueprintType)
enum class EHumanInjury : uint8
{
    Contusion, Sprain, Fracture, Laceration, Burn, InternalBleeding, Abrasion, PenetratingWound
};

UENUM(BlueprintType)
enum class EHumanCare : uint8
{
    Pressure, Dressing, Splint, DefinitiveBleedControl,
    CoolBurn, SupportObject, Tourniquet, WoundCare, TreatInfection, SurgicalWoundCare,
    ChestDrainage, FractureStabilization
};

UENUM(BlueprintType)
enum class EHumanConsciousness : uint8
{
    Alert, Impaired, Confused, Unresponsive, Dead
};

UENUM(BlueprintType)
enum class EHumanIncident : uint8
{
    AnkleSprain, IsolatedFracture, ExternalBleeding, MixedBluntTrauma, CatastrophicTrauma
};

USTRUCT(BlueprintType)
struct HUMANPHYSIOLOGY_API FHumanProfile
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category="Physiology", meta=(ClampMin="30", ClampMax="250"))
    double MassKg = 70.0;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category="Physiology", meta=(ClampMin="45", ClampMax="100"))
    double BloodMlPerKg = 70.0;
};

USTRUCT(BlueprintType)
struct HUMANPHYSIOLOGY_API FHumanInjuryRecord
{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly, SaveGame, Category="Physiology") int32 Id = 0;
    UPROPERTY(BlueprintReadOnly, SaveGame, Category="Physiology") EHumanRegion Region = EHumanRegion::Chest;
    UPROPERTY(BlueprintReadOnly, SaveGame, Category="Physiology") EHumanInjury Kind = EHumanInjury::Contusion;
    UPROPERTY(BlueprintReadOnly, SaveGame, Category="Physiology") double Severity = 0.0;
    UPROPERTY(BlueprintReadOnly, SaveGame, Category="Physiology") double BleedingLitresPerHour = 0.0;
    UPROPERTY(BlueprintReadOnly, SaveGame, Category="Physiology") double HealingFraction = 0.0;
    UPROPERTY(BlueprintReadOnly, SaveGame, Category="Physiology") bool bPressure = false;
    UPROPERTY(BlueprintReadOnly, SaveGame, Category="Physiology") bool bDressed = false;
    UPROPERTY(BlueprintReadOnly, SaveGame, Category="Physiology") bool bSplinted = false;
    UPROPERTY(BlueprintReadOnly, SaveGame, Category="Physiology") bool bDefinitiveControl = false;
    UPROPERTY(BlueprintReadOnly, SaveGame, Category="Physiology") double Contamination = 0.0;
    UPROPERTY(BlueprintReadOnly, SaveGame, Category="Physiology") double InfectionBurden = 0.0;
    UPROPERTY(BlueprintReadOnly, SaveGame, Category="Physiology") bool bCooled = false;
    UPROPERTY(BlueprintReadOnly, SaveGame, Category="Physiology") bool bRetainedObject = false;
    UPROPERTY(BlueprintReadOnly, SaveGame, Category="Physiology") bool bObjectSupported = false;
    UPROPERTY(BlueprintReadOnly, SaveGame, Category="Physiology") bool bTourniquet = false;
    UPROPERTY(BlueprintReadOnly, SaveGame, Category="Physiology") bool bCleaned = false;
    UPROPERTY(BlueprintReadOnly, SaveGame, Category="Physiology") bool bInfectionTreated = false;
    UPROPERTY(BlueprintReadOnly, SaveGame, Category="Physiology") double BloodLostLitres = 0.0;
    UPROPERTY(BlueprintReadOnly, SaveGame, Category="Physiology") double OnsetSeconds = 0.0;
    UPROPERTY(BlueprintReadOnly, SaveGame, Category="Physiology") double InitialLossLitres = 0.0;
    UPROPERTY(BlueprintReadOnly, SaveGame, Category="Physiology") bool bInitialApplied = false;
    UPROPERTY(BlueprintReadOnly, SaveGame, Category="Physiology") bool bExternalLoss = false;
    UPROPERTY(BlueprintReadOnly, SaveGame, Category="Physiology") double PleuralBloodLitres = 0.0;
    UPROPERTY(BlueprintReadOnly, SaveGame, Category="Physiology") bool bDrainage = false;
    UPROPERTY(BlueprintReadOnly, SaveGame, Category="Physiology") bool bStabilized = false;
};

USTRUCT(BlueprintType)
struct HUMANPHYSIOLOGY_API FHumanBodyState
{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly, SaveGame, Category="Physiology") EHumanDetail Detail = EHumanDetail::Detailed;
    UPROPERTY(BlueprintReadOnly, SaveGame, Category="Physiology") double NormalBloodLitres = 4.9;
    UPROPERTY(BlueprintReadOnly, SaveGame, Category="Physiology") double BloodLitres = 4.9;
    UPROPERTY(BlueprintReadOnly, SaveGame, Category="Physiology") double RedCellFraction = 1.0;
    UPROPERTY(BlueprintReadOnly, SaveGame, Category="Physiology") double TotalBloodLostLitres = 0.0;
    UPROPERTY(BlueprintReadOnly, SaveGame, Category="Physiology") double InitialLossLitres = 0.0;
    UPROPERTY(BlueprintReadOnly, SaveGame, Category="Physiology") double InternalLossLitres = 0.0;
    UPROPERTY(BlueprintReadOnly, SaveGame, Category="Physiology") double ExternalLossLitres = 0.0;
    UPROPERTY(BlueprintReadOnly, SaveGame, Category="Physiology") double RegeneratedLitres = 0.0;
    UPROPERTY(BlueprintReadOnly, SaveGame, Category="Physiology") double BloodReplacedLitres = 0.0;
    UPROPERTY(BlueprintReadOnly, SaveGame, Category="Physiology") double CoreTemperatureC = 37.0;
    UPROPERTY(BlueprintReadOnly, SaveGame, Category="Physiology") double ColdExposureCPerHour = 0.0;
    UPROPERTY(BlueprintReadOnly, SaveGame, Category="Physiology") bool bRewarming = false;
    UPROPERTY(BlueprintReadOnly, SaveGame, Category="Physiology") double SimulatedSeconds = 0.0;
    UPROPERTY(BlueprintReadOnly, SaveGame, Category="Physiology") bool bDead = false;
    UPROPERTY(BlueprintReadOnly, SaveGame, Category="Physiology") FName CauseOfDeath;
    UPROPERTY(BlueprintReadOnly, SaveGame, Category="Physiology") TArray<FHumanInjuryRecord> Injuries;

    UPROPERTY(SaveGame) double Compensation = 0.0;
    UPROPERTY(SaveGame) double LowPerfusionSeconds = 0.0;
    UPROPERTY(SaveGame) double PlasmaReplenishedLitres = 0.0;
    UPROPERTY(SaveGame) int32 NextInjuryId = 1;
};

USTRUCT(BlueprintType)
struct HUMANPHYSIOLOGY_API FHumanVitals
{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly, Category="Physiology") int32 PulseBpm = 72;
    UPROPERTY(BlueprintReadOnly, Category="Physiology") int32 BreathsPerMinute = 14;
    UPROPERTY(BlueprintReadOnly, Category="Physiology") int32 SystolicMmHg = 120;
    UPROPERTY(BlueprintReadOnly, Category="Physiology") int32 DiastolicMmHg = 78;
    UPROPERTY(BlueprintReadOnly, Category="Physiology") double Perfusion = 1.0;
    UPROPERTY(BlueprintReadOnly, Category="Physiology") double VentilationReserve = 1.0;
    UPROPERTY(BlueprintReadOnly, Category="Physiology") double OxygenDeliveryIndex = 1.0;
    UPROPERTY(BlueprintReadOnly, Category="Physiology") double Pain = 0.0;
    UPROPERTY(BlueprintReadOnly, Category="Physiology") double WalkingCapacity = 1.0;
    UPROPERTY(BlueprintReadOnly, Category="Physiology") double WorkCapacity = 1.0;
    UPROPERTY(BlueprintReadOnly, Category="Physiology") EHumanConsciousness Consciousness = EHumanConsciousness::Alert;
};

USTRUCT(BlueprintType)
struct HUMANPHYSIOLOGY_API FHumanClinicalEvent
{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly, SaveGame, Category="Physiology") double SimulatedSeconds = 0.0;
    UPROPERTY(BlueprintReadOnly, SaveGame, Category="Physiology") FName Event;
    UPROPERTY(BlueprintReadOnly, SaveGame, Category="Physiology") int32 InjuryId = 0;
};

namespace HumanPhysiology
{
    HUMANPHYSIOLOGY_API FHumanBodyState CreateBody(const FHumanProfile& Profile);
    HUMANPHYSIOLOGY_API int32 Injure(FHumanBodyState& Body, EHumanRegion Region, EHumanInjury Kind,
        double Severity, double BleedingOverride);
    HUMANPHYSIOLOGY_API bool InitialLoss(FHumanBodyState& Body, int32 InjuryId, double Litres);
    HUMANPHYSIOLOGY_API bool Treat(FHumanBodyState& Body, int32 InjuryId, EHumanCare Care);
    HUMANPHYSIOLOGY_API bool ReplaceBlood(FHumanBodyState& Body, double Litres);
    HUMANPHYSIOLOGY_API void Advance(FHumanBodyState& Body, double Seconds);
    HUMANPHYSIOLOGY_API FHumanVitals EstimateVitals(const FHumanBodyState& Body, double ExertionMet = 1.3,
        double AcuteStress = 0.0);
}
