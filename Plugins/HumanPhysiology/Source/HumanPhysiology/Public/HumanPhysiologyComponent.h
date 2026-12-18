#pragma once

#include "Components/ActorComponent.h"
#include "HumanPhysiologyModel.h"
#include "HumanPhysiologyComponent.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FHumanConsciousnessChanged, EHumanConsciousness, NewState);

UCLASS(ClassGroup=(Simulation), meta=(BlueprintSpawnableComponent))
class HUMANPHYSIOLOGY_API UHumanPhysiologyComponent : public UActorComponent
{
    GENERATED_BODY()

public:
    UHumanPhysiologyComponent();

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

    void Record(FName Event, int32 InjuryId = 0);
    void NotifyConsciousnessChange(EHumanConsciousness Previous);
};
