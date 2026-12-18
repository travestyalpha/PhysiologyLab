#pragma once

#include "Components/ActorComponent.h"
#include "HumanPhysiologyHost.h"
#include "HumanPhysiologyComponent.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FHumanConsciousnessChanged, EHumanConsciousness, NewState);

UCLASS(ClassGroup=(Simulation), meta=(BlueprintSpawnableComponent))
class HUMANPHYSIOLOGY_API UHumanPhysiologyComponent : public UActorComponent
{
    GENERATED_BODY()

public:
    UHumanPhysiologyComponent();

    // Applies on reset. A restored patient's own detail always wins.
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Physiology")
    EHumanDetail StartingDetail = EHumanDetail::Detailed;

    UPROPERTY(BlueprintAssignable, Category="Physiology")
    FHumanChanged OnPhysiologyChanged;
    FHumanChangedNative ChangedNative;

    UFUNCTION(BlueprintCallable, Category="Physiology|Game")
    EHumanResult SubmitGameInput(const FHumanGameInput& Input, int32& InjuryId);

    UFUNCTION(BlueprintPure, Category="Physiology|Game")
    FHumanEffects GetEffects() const;

    UFUNCTION(BlueprintPure, Category="Physiology|Game")
    int64 GetLastSequence() const { return LastSequence; }

    UFUNCTION(BlueprintPure, Category="Physiology|Observer")
    double GetPatientTime() const {return Body.SimulatedSeconds;}

    UFUNCTION(BlueprintPure, Category="Physiology|Observer")
    double GetBloodLitres() const {return Body.BloodLitres;}

    UFUNCTION(BlueprintPure, Category="Physiology|Save")
    FHumanSnapshot CaptureSnapshot() const;

    UFUNCTION(BlueprintCallable, Category="Physiology|Save")
    bool RestoreSnapshot(const FHumanSnapshot& Snapshot);

    UFUNCTION(BlueprintCallable, Category="Physiology|Clock")
    bool ConfigureClock(bool bAutomatic, double Rate);

    // Logical resident state, excluding allocator slack and actor/engine overhead.
    int64 GetPatientBytes() const;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Physiology") FHumanProfile Profile;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Physiology|Clock")
    bool bAdvanceAutomatically = true;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Physiology|Clock", meta=(ClampMin="0", ClampMax="3600"))
    double SimulationRate = 1.0;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Physiology|Activity", meta=(ClampMin="1", ClampMax="11.3"))
    double ExertionMet = 1.3;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Physiology|Activity", meta=(ClampMin="0", ClampMax="1"))
    double AcuteStress = 0.0;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Physiology|Testing")
    bool bStartWithTestIncident = false;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Physiology|Testing", meta=(EditCondition="bStartWithTestIncident"))
    EHumanIncident StartingIncident = EHumanIncident::IsolatedFracture;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Physiology|Testing")
    bool bShowDebugVitals = false;

    UPROPERTY(BlueprintAssignable, Category="Physiology")
    FHumanConsciousnessChanged OnConsciousnessChanged;

    UFUNCTION(BlueprintCallable, Category="Physiology")
    int32 ApplyInjury(EHumanRegion Region, EHumanInjury Injury, double Severity, double BleedingLitresPerHour = -1.0);

    UFUNCTION(BlueprintCallable, Category="Physiology")
    bool ApplyInitialLoss(int32 InjuryId, double Litres);

    UFUNCTION(BlueprintCallable, Category="Physiology")
    bool ApplyTreatment(int32 InjuryId, EHumanCare Care);

    UFUNCTION(BlueprintCallable, Category="Physiology")
    bool SetWoundContext(int32 InjuryId, double Contamination, bool bRetainedObject);

    UFUNCTION(BlueprintCallable, Category="Physiology")
    bool SetColdExposure(double CoolingCPerHour);

    UFUNCTION(BlueprintCallable, Category="Physiology")
    bool StartRewarming();

    UFUNCTION(BlueprintCallable, Category="Physiology")
    bool ApplyBloodReplacement(double Litres);

    UFUNCTION(BlueprintCallable, Category="Physiology|Testing")
    TArray<int32> ApplyTestIncident(EHumanIncident Incident);

    UFUNCTION(BlueprintCallable, Category="Physiology|Clock")
    void AdvanceSimulation(double SimulatedSeconds);

    UFUNCTION(BlueprintCallable, Category="Physiology|Testing")
    void ResetBody();

    UFUNCTION(BlueprintPure, Category="Physiology|Observer")
    FHumanBodyState GetBodyState() const { return Body; }

    UFUNCTION(BlueprintPure, Category="Physiology|Observer")
    FHumanVitals GetVitals() const;

    UFUNCTION(BlueprintPure, Category="Physiology|Observer")
    TArray<FHumanClinicalEvent> GetTimeline() const { return Timeline; }

protected:
    virtual void BeginPlay() override;
    virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* TickFunction) override;

private:
    UPROPERTY(SaveGame) FHumanBodyState Body;
    UPROPERTY(SaveGame) TArray<FHumanClinicalEvent> Timeline;

    UPROPERTY(SaveGame) int64 LastSequence = 0;
    bool bPublishing = false;
    bool bRestoredBeforePlay = false;
    void Publish(FName Event, int32 InjuryId = 0);
    void Record(FName Event, int32 InjuryId = 0);
    void NotifyConsciousnessChange(EHumanConsciousness Previous);
};
