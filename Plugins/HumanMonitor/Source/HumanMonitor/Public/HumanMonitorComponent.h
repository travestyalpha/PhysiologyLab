#pragma once
#include "Components/ActorComponent.h"
#include "HumanMonitorComponent.generated.h"

class UHumanPhysiologyComponent;
class UCanvas;

UENUM(BlueprintType)
enum class EHumanObservation : uint8 { Hidden, Movement, Pulse, FullModel };

UCLASS(ClassGroup=(Simulation), meta=(BlueprintSpawnableComponent))
class HUMANMONITOR_API UHumanMonitorComponent : public UActorComponent
{
    GENERATED_BODY()
public:
    UFUNCTION(BlueprintCallable,Category="Human Monitor")
    void Observe(UHumanPhysiologyComponent* Patient, EHumanObservation Access);

    UFUNCTION(BlueprintCallable,Category="Human Monitor")
    void ClearHistory();

    UFUNCTION(BlueprintCallable,Category="Human Monitor")
    void DrawTrends(UCanvas* Canvas, FVector2D Origin, FVector2D Size);

    UFUNCTION(BlueprintPure,Category="Human Monitor")
    int32 VisibleChannels() const;

private:
    TWeakObjectPtr<UHumanPhysiologyComponent> Source;
    EHumanObservation Mode=EHumanObservation::Hidden;
    struct FSample { double Time, Walk, Pulse, Volume; };
    TArray<FSample> Samples;
};
