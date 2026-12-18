#pragma once
#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/HUD.h"
#include "HumanPhysiologyComponent.h"
#include "HumanMonitorComponent.h"
#include "DistrictDemo.generated.h"

UCLASS()
class UDistrictSave : public USaveGame
{
    GENERATED_BODY()
public:
    UPROPERTY(SaveGame) TArray<FHumanSnapshot> Patients;
    UPROPERTY(SaveGame) TArray<double> Progress;
    UPROPERTY(SaveGame) double Protection=0.;
};

UCLASS()
class ADistrictMode : public AGameModeBase
{
    GENERATED_BODY()
public:
    ADistrictMode();
    virtual void BeginPlay() override;
    virtual void Tick(float Delta) override;
    UPROPERTY() TArray<TObjectPtr<UHumanPhysiologyComponent>> People;
    UPROPERTY() TArray<TObjectPtr<UHumanMonitorComponent>> Monitors;
    double Pace[3]={};
    bool bPlaying=true;
    double Armour=.25;
    EHumanObservation Access=EHumanObservation::FullModel;
    FString Notice;
private:
    void StartCase();
    void UpdateDisplay();
    void Advance(double Seconds);
    bool CheckHost();
    bool SaveCase(const FString& Slot);
    bool LoadCase(const FString& Slot);
    int32 Frame=0;
    bool bSmoke=false;
    bool bPass=false;
    double Pending=0;
};

UCLASS()
class ADistrictHUD : public AHUD
{
    GENERATED_BODY()
public:
    virtual void DrawHUD() override;
};
