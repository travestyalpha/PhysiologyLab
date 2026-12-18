#pragma once

#include "HumanPhysiologyModel.h"

// Read-only telemetry. No display setting is consulted by the physiology clock.
namespace LabMonitor
{
    enum EChannel : int32
    {
        Pulse, Temperature, Systolic, Diastolic, Breathing, Awareness,
        Volume, LossRate, TotalLoss, Perfusion, Pain, Delivery, Walking, Working, InternalLoss, ExternalLoss, InitialLoss, Count
    };
    enum EProfile : int32 { Observer, FirstAid, Medic, Ambulance, ER, ICU, All, Profiles };
    enum class ESource : uint8 { None, Manual, Sensor, Cuff, Probe, Offline, Model };
    enum class EAccess : uint8 { Sandbox, Learner, Instructor };

    struct FChannel
    {
        const TCHAR* Name;
        const TCHAR* Unit;
        int32 Decimals;
        double MinSpan;
        FLinearColor Color;
    };
    const FChannel& Channel(int32 Id);
    const TCHAR* ProfileName(int32 Profile);
    const TCHAR* SourceName(ESource Source);
    FString Format(int32 Id, double Value);
    FString Time(double Seconds);
    constexpr uint32 Bit(int32 Id) { return 1u << Id; }
    constexpr uint32 AllMask = (1u << Count) - 1;
    constexpr uint32 Pressure = Bit(Systolic) | Bit(Diastolic);

    struct FLayout
    {
        int32 Profile = All;
        uint32 Enabled = AllMask;
        uint32 Pinned = 0;
        TArray<int32> Order;
        FLayout();
        void Toggle(int32 Id);
        void Pin(int32 Id);
        void Move(int32 Id, int32 By);
        TArray<int32> Sorted() const;
        FString Encode() const;
        bool Decode(const FString& Text);
    };

    struct FPoint
    {
        double Seconds = 0;
        double Values[Count] = {};
        ESource Sources[Awareness + 1] = {};
        uint32 Observed = 0;
        bool bBreak = false;
    };

    struct FEvent
    {
        double Seconds;
        FString Label;
    };

    struct FReading
    {
        bool bValid = false;
        double Value = 0;
        double Age = 0;
        ESource Source = ESource::None;
        ESource Status = ESource::None;
    };

    class FMonitor
    {
    public:
        FLayout Layout;
        FLayout Custom;
        bool bHasCustom = false;
        bool bCustom = false;
        bool bCompare = false;
        int32 Region = 0;  // Metro, rural, remote. Illustrative inventory constraints.
        int32 Era = 1;     // Historic, modern, speculative.
        int32 Interval = 60;
        double Window = 30;
        double Frozen = -1;
        double Cursor = -1;
        FString Notice;
        TArray<FString> Audit;

        void Initialize();
        void SetAccess(EAccess Mode, int32 Role);
        bool Restricted() const { return Access != EAccess::Sandbox && !bReveal; }
        bool IsInstructor() const { return Access == EAccess::Instructor; }
        bool CanSelect(int32 Profile) const;
        bool Override(bool bOn);
        bool SetProfile(int32 Profile);
        bool Restore();
        bool Save(const FString& LayoutPath = FString());
        bool LoadCustom(const FString& LayoutPath);
        uint32 Available() const;
        ESource Source(int32 Patient, int32 Id) const;
        void SetConnected(int32 Patient, uint32 Channels, bool bOn);
        void SetInterval(int32 Seconds);
        bool Connected(int32 Patient, int32 Id) const;
        void Reset();
        EAccess GetAccess() const { return Access; }
        const FPoint& Latest(int32 Patient) const { return Tracks[Patient].Points.Last(); }
        bool Capture(int32 Patient, const FHumanBodyState& Body, const FHumanVitals& Vitals,
            bool bForce = false, bool bManual = false, bool bGap = false);
        void Mark(int32 Patient, const FString& Label);
        void SetFrozen(double At);
        double Last(int32 Patient) const;
        double Now() const { return FMath::Max(Last(0), Last(1)); }
        int32 Num(int32 Patient) const { return Tracks[Patient].Points.Num(); }
        double Stamp(int32 Patient, int32 Index) const { return Tracks[Patient].Points[Index].Seconds; }
        int32 AtOrBefore(int32 Patient, double At) const;
        int32 FirstInWindow(int32 Patient, double Left) const;
        bool Sample(int32 Patient, int32 Index, int32 Id, double& Value, ESource& Kind, bool& bBreak) const;
        FReading Read(int32 Patient, int32 Id, double At) const;
        const TArray<FEvent>& Events(int32 Patient) const { return Tracks[Patient].Marks; }

    private:
        struct FTrack
        {
            TArray<FPoint> Points;
            TArray<FEvent> Marks;
            double Next[Awareness+1] = {};
        };
        FTrack Tracks[2];
        uint32 Attached[2] = {AllMask, AllMask};
        EAccess Access = EAccess::Sandbox;
        int32 Ceiling = Ambulance;
        bool bReveal = false;
        FLayout BeforeOverride;
        bool bWasCustom = false;
        int32 FrozenSize[2] = {};
    };
}
