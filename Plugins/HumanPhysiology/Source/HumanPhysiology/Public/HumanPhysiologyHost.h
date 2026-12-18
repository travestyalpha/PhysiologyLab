#pragma once

#include "HumanPhysiologyModel.h"
#include "GameFramework/SaveGame.h"
#include "HumanPhysiologyHost.generated.h"

UENUM(BlueprintType)
enum class EHumanAction : uint8 { Damage, Heal };

UENUM(BlueprintType)
enum class EHumanResult : uint8 { Rejected, DuplicateOrOld, Blocked, Applied };

// One strictly increasing sequence per patient life, including blocked hits and healing.
USTRUCT(BlueprintType)
struct HUMANPHYSIOLOGY_API FHumanGameInput
{
    GENERATED_BODY()
    UPROPERTY(BlueprintReadWrite, SaveGame, Category="Physiology") int32 Version = 1;
    UPROPERTY(BlueprintReadWrite, SaveGame, Category="Physiology") int64 Sequence = 0;
    UPROPERTY(BlueprintReadWrite, SaveGame, Category="Physiology") EHumanAction Action = EHumanAction::Damage;
    UPROPERTY(BlueprintReadWrite, SaveGame, Category="Physiology") double Points = 0;
    UPROPERTY(BlueprintReadWrite, SaveGame, Category="Physiology") double ArmourFraction = 0;
    UPROPERTY(BlueprintReadWrite, SaveGame, Category="Physiology") EHumanRegion Region = EHumanRegion::LeftLeg;
    UPROPERTY(BlueprintReadWrite, SaveGame, Category="Physiology") EHumanInjury Injury = EHumanInjury::Contusion;
    UPROPERTY(BlueprintReadWrite, SaveGame, Category="Physiology") double InitialLitres = 0;
    UPROPERTY(BlueprintReadWrite, SaveGame, Category="Physiology") double LitresPerHour = -1;
    UPROPERTY(BlueprintReadWrite, SaveGame, Category="Physiology") int32 TargetInjuryId = 0;
};

USTRUCT(BlueprintType)
struct HUMANPHYSIOLOGY_API FHumanEffects
{
    GENERATED_BODY()
    UPROPERTY(BlueprintReadOnly, SaveGame, Category="Physiology") int32 Version = 1;
    UPROPERTY(BlueprintReadOnly, SaveGame, Category="Physiology") double Mobility = 1;
    UPROPERTY(BlueprintReadOnly, SaveGame, Category="Physiology") double StaminaCapacity = 1;
    UPROPERTY(BlueprintReadOnly, SaveGame, Category="Physiology") double Pain = 0;
    UPROPERTY(BlueprintReadOnly, SaveGame, Category="Physiology") bool bIncapacitated = false;
    UPROPERTY(BlueprintReadOnly, SaveGame, Category="Physiology") bool bDead = false;
    UPROPERTY(BlueprintReadOnly, SaveGame, Category="Physiology") bool bHasCirculation = false;
    UPROPERTY(BlueprintReadOnly, SaveGame, Category="Physiology") bool bHasWoundProgression = false;
    UPROPERTY(BlueprintReadOnly, SaveGame, Category="Physiology") EHumanDetail Detail = EHumanDetail::Detailed;
};

USTRUCT(BlueprintType)
struct HUMANPHYSIOLOGY_API FHumanChange
{
    GENERATED_BODY()
    UPROPERTY(BlueprintReadOnly, SaveGame, Category="Physiology") int32 Version = 1;
    UPROPERTY(BlueprintReadOnly, SaveGame, Category="Physiology") FName Event;
    UPROPERTY(BlueprintReadOnly, SaveGame, Category="Physiology") double SimulatedSeconds = 0;
    UPROPERTY(BlueprintReadOnly, SaveGame, Category="Physiology") int32 InjuryId = 0;
    UPROPERTY(BlueprintReadOnly, SaveGame, Category="Physiology") int64 LastSequence = 0;
    UPROPERTY(BlueprintReadOnly, SaveGame, Category="Physiology") FHumanEffects Effects;
};

USTRUCT(BlueprintType)
struct HUMANPHYSIOLOGY_API FHumanSnapshot
{
    GENERATED_BODY()
    UPROPERTY(BlueprintReadOnly, SaveGame, Category="Physiology") int32 Version = 1;
    UPROPERTY(BlueprintReadOnly, SaveGame, Category="Physiology") FHumanProfile Profile;
    UPROPERTY(BlueprintReadOnly, SaveGame, Category="Physiology") FHumanBodyState State;
    UPROPERTY(BlueprintReadOnly, SaveGame, Category="Physiology") TArray<FHumanClinicalEvent> Timeline;
    UPROPERTY(BlueprintReadOnly, SaveGame, Category="Physiology") int64 LastSequence = 0;
    UPROPERTY(BlueprintReadOnly, SaveGame, Category="Physiology") bool bAutomatic = true;
    UPROPERTY(BlueprintReadOnly, SaveGame, Category="Physiology") double Rate = 1;
    UPROPERTY(BlueprintReadOnly, SaveGame, Category="Physiology") double Exertion = 1.3;
    UPROPERTY(BlueprintReadOnly, SaveGame, Category="Physiology") double Stress = 0;
};

UCLASS(BlueprintType)
class HUMANPHYSIOLOGY_API UHumanPatientSave : public USaveGame
{
    GENERATED_BODY()
public:
    UPROPERTY(BlueprintReadWrite, SaveGame, Category="Physiology") FHumanSnapshot Patient;
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FHumanChanged, const FHumanChange&, Change);
DECLARE_MULTICAST_DELEGATE_OneParam(FHumanChangedNative, const FHumanChange&);
