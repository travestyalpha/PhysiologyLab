#include "LabMonitor.h"

#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

namespace LabMonitor
{
    const FChannel& Channel(int32 Id)
    {
        static const FLinearColor Green(0.23f, 0.94f, 0.65f), Gold(1, 0.68f, 0.22f),
            Blue(0.22f, 0.72f, 1), Pink(1, 0.40f, 0.48f), Lilac(0.71f, 0.59f, 1);
        static const FChannel Labels[] = {
            {TEXT("Pulse"), TEXT("bpm"), 0, 12, Green},
            {TEXT("Core temperature"), TEXT("°C"), 1, 0.6, Gold},
            {TEXT("Systolic pressure"), TEXT("mmHg"), 0, 12, Pink},
            {TEXT("Diastolic pressure"), TEXT("mmHg"), 0, 10, Pink},
            {TEXT("Breathing"), TEXT("breaths/min"), 0, 6, Blue},
            {TEXT("Consciousness"), TEXT("state"), 0, 4, Lilac},
            {TEXT("Circulating blood"), TEXT("L"), 3, 0.25, Pink},
            {TEXT("Loss rate"), TEXT("L/h"), 3, 0.2, Pink},
            {TEXT("Cumulative loss"), TEXT("L"), 3, 0.1, Pink},
            {TEXT("Perfusion"), TEXT("index"), 2, 0.1, Blue},
            {TEXT("Pain"), TEXT("%"), 0, 10, Gold},
            {TEXT("Oxygen delivery"), TEXT("index"), 2, 0.1, Blue},
            {TEXT("Walking capacity"), TEXT("%"), 0, 10, Green},
            {TEXT("Work capacity"), TEXT("%"), 0, 10, Green},
            {TEXT("Internal loss"), TEXT("L"), 3, 0.1, Lilac},
            {TEXT("External loss"), TEXT("L"), 3, 0.1, Gold},
            {TEXT("Initial loss"), TEXT("L"), 3, 0.05, Blue}
        };
        static_assert(UE_ARRAY_COUNT(Labels) == Count);
        return Labels[Id];
    }

    const TCHAR* ProfileName(int32 Profile)
    {
        static const TCHAR* Names[] = {TEXT("Observer"), TEXT("First aid"), TEXT("Medic"),
            TEXT("Paramedic / ambulance"), TEXT("ER / trauma"), TEXT("Surgery / ICU"), TEXT("All available")};
        return Names[Profile];
    }

    const TCHAR* SourceName(ESource Source)
    {
        switch (Source)
        {
        case ESource::Manual: return TEXT("Observation");
        case ESource::Sensor: return TEXT("Sensor");
        case ESource::Cuff: return TEXT("Cuff");
        case ESource::Probe: return TEXT("Probe");
        case ESource::Offline: return TEXT("Disconnected");
        case ESource::Model: return TEXT("Model");
        default: return TEXT("Unavailable");
        }
    }

    FString Format(int32 Id, double Value)
    {
        if (Id == Awareness)
        {
            static const TCHAR* States[] = {TEXT("Alert"), TEXT("Impaired"), TEXT("Confused"), TEXT("Unresponsive"), TEXT("Dead")};
            return States[FMath::Clamp(FMath::RoundToInt(Value), 0, 4)];
        }
        return FString::Printf(TEXT("%.*f"), Channel(Id).Decimals, Value);
    }

    FString Time(double Seconds)
    {
        const int64 T = FMath::FloorToInt64(FMath::Max(0.0, Seconds));
        return T < 3600 ? FString::Printf(TEXT("%02d:%02d"), int32(T/60), int32(T%60))
            : FString::Printf(TEXT("%lld:%02d:%02d"), T/3600, int32((T/60)%60), int32(T%60));
    }

    FLayout::FLayout()
    {
        for (int32 Id=0; Id<Count; ++Id) { Order.Add(Id); }
    }

    void FLayout::Toggle(int32 Id)
    {
        Enabled ^= Bit(Id);
        Pinned &= Enabled;
    }

    void FLayout::Pin(int32 Id)
    {
        Enabled |= Bit(Id);
        Pinned ^= Bit(Id);
    }

    void FLayout::Move(int32 Id, int32 By)
    {
        const int32 A = Order.IndexOfByKey(Id);
        for (int32 B=A+By; Order.IsValidIndex(B) && By != 0; B+=By)
        {
            if (!!(Pinned & Bit(Order[B])) == !!(Pinned & Bit(Id))) { Order.Swap(A, B); break; }
        }
    }

    TArray<int32> FLayout::Sorted() const
    {
        TArray<int32> Result;
        for (int32 Pass : {1,0})
        {
            for (int32 Id : Order) { if (int32(!!(Pinned & Bit(Id))) == Pass) { Result.Add(Id); } }
        }
        return Result;
    }

    FString FLayout::Encode() const
    {
        FString Result = FString::Printf(TEXT("1,%d,%u,%u"), Profile, Enabled, Pinned);
        for (int32 Id : Order) { Result += FString::Printf(TEXT(",%d"), Id); }
        return Result;
    }

    bool FLayout::Decode(const FString& Text)
    {
        TArray<FString> Fields;
        Text.ParseIntoArray(Fields, TEXT(","), false);
        // M1/M2 layouts keep their old ordering and visibility. New channels start unpinned.
        if (Fields.Num()==18 && Fields[0]==TEXT("1"))
        {
            return Decode(Text+TEXT(",14,15,16"));
        }
        if (Fields.Num() != Count+4 || Fields[0] != TEXT("1")) { return false; }
        for (const auto& Field : Fields) { if (!Field.IsNumeric() || Field.Len() > 6) { return false; } }
        FLayout Candidate;
        Candidate.Profile = FCString::Atoi(*Fields[1]);
        Candidate.Enabled = FCString::Atoi(*Fields[2]);
        Candidate.Pinned = FCString::Atoi(*Fields[3]);
        if (Candidate.Profile < 0 || Candidate.Profile >= Profiles || (Candidate.Enabled & ~AllMask)
            || (Candidate.Pinned & ~Candidate.Enabled)) { return false; }
        uint32 Seen = 0;
        for (int32 I=0; I<Count; ++I)
        {
            const int32 Id = FCString::Atoi(*Fields[I+4]);
            if (Id < 0 || Id >= Count || (Seen & Bit(Id))) { return false; }
            Seen |= Bit(Id);
            Candidate.Order[I] = Id;
        }
        if (Candidate.Encode() != Text) { return false; }
        *this = MoveTemp(Candidate);
        return true;
    }

    static FString CustomPath() { return FPaths::ProjectSavedDir() / TEXT("MonitorLayout.txt"); }

    bool FMonitor::LoadCustom(const FString& LayoutPath)
    {
        FString Saved;
        bHasCustom = FFileHelper::LoadFileToString(Saved, *LayoutPath) && Custom.Decode(Saved.TrimStartAndEnd());
        return bHasCustom;
    }

    void FMonitor::Initialize()
    {
        LoadCustom(CustomPath());
        const TCHAR* Cmd = FCommandLine::Get();
        const bool bLearner = FParse::Param(Cmd, TEXT("LabLearner"));
        const bool bInstructor = !bLearner && FParse::Param(Cmd, TEXT("LabInstructor"));
        int32 Role = Ambulance;
        FParse::Value(Cmd, TEXT("LabRole="), Role);
        SetAccess(bLearner ? EAccess::Learner : bInstructor ? EAccess::Instructor : EAccess::Sandbox, Role);
    }

    void FMonitor::SetAccess(EAccess Mode, int32 Role)
    {
        Access = Mode;
        Ceiling = FMath::Clamp(Role, int32(Observer), int32(ICU));
        bReveal = false;
        SetProfile(Restricted() ? Ceiling : All);
    }

    bool FMonitor::Override(bool bOn)
    {
        if (!IsInstructor() || bReveal == bOn) { return false; }
        const FString Entry = FString::Printf(TEXT("%s  Instructor reveal %s"), *Time(Now()), bOn ? TEXT("ON") : TEXT("OFF"));
        Audit.Add(Entry);
        UE_LOG(LogTemp, Display, TEXT("Lab monitor audit | %s"), *Entry);
        bReveal = bOn;
        if (bOn) { BeforeOverride = Layout; bWasCustom = bCustom; SetProfile(All); }
        else { Layout = BeforeOverride; bCustom = bWasCustom; }
        return true;
    }

    bool FMonitor::CanSelect(int32 Profile) const
    {
        return Profile >= 0 && Profile < Profiles && (!Restricted() || Profile <= Ceiling);
    }

    uint32 FMonitor::Available() const
    {
        const int32 P = Layout.Profile;
        if (!CanSelect(P)) { return 0; }
        if (P == All) { return AllMask; }
        uint32 Mask = Bit(Awareness);
        if (P >= FirstAid) { Mask |= Bit(Pulse) | Bit(Breathing); }
        if (P >= Medic && Era != 0 && Region != 2) { Mask |= Bit(Temperature) | Pressure; }
        return Mask;
    }

    bool FMonitor::SetProfile(int32 Profile)
    {
        if (!CanSelect(Profile)) { return false; }
        Layout = FLayout();
        Layout.Profile = Profile;
        bCustom = false;
        Notice.Reset();
        return true;
    }

    bool FMonitor::Save(const FString& LayoutPath)
    {
        const FString File = LayoutPath.IsEmpty() ? CustomPath() : LayoutPath;
        if (!CanSelect(Layout.Profile) || !FFileHelper::SaveStringToFile(Layout.Encode(), *File)) { return false; }
        Custom = Layout;
        bCustom = bHasCustom = true;
        return true;
    }

    bool FMonitor::Restore()
    {
        if (!bHasCustom || !CanSelect(Custom.Profile)) { return false; }
        Layout = Custom;
        bCustom = true;
        return true;
    }

    bool FMonitor::Connected(int32 Patient, int32 Id) const { return (Attached[Patient] & Bit(Id)) != 0; }

    void FMonitor::SetConnected(int32 Patient, uint32 Channels, bool bOn)
    {
        if (bOn) { Attached[Patient] |= Channels; }
        else { Attached[Patient] &= ~Channels; }
    }

    void FMonitor::SetInterval(int32 Seconds)
    {
        Interval = FMath::Clamp(Seconds, 1, 3600);
        for (int32 P=0; P<2; ++P)
        {
            for (int32 Id : {Temperature, Systolic, Diastolic})
            {
                Tracks[P].Next[Id] = Last(P) + Interval;
            }
        }
    }

    ESource FMonitor::Source(int32 Patient, int32 Id) const
    {
        if (!(Available() & Bit(Id))) { return ESource::None; }
        if (Layout.Profile == All) { return ESource::Model; }
        if (Id == Awareness) { return ESource::Manual; }
        const bool bBasic = Layout.Profile < Ambulance || Era == 0 || Region == 2;
        if (bBasic && (Id == Pulse || Id == Breathing)) { return ESource::Manual; }
        if (!Connected(Patient, Id)) { return ESource::Offline; }
        if (Id == Temperature) { return Layout.Profile >= ER && Region == 0 ? ESource::Sensor : ESource::Probe; }
        if (Bit(Id) & Pressure) { return Layout.Profile == ICU && Region == 0 ? ESource::Sensor : ESource::Cuff; }
        return ESource::Sensor;
    }

    void FMonitor::Reset()
    {
        if (bReveal) { Override(false); }
        for (FTrack& Track : Tracks) { Track = FTrack(); }
        Frozen = Cursor = -1;
        Notice.Reset();
    }

    double FMonitor::Last(int32 Patient) const
    {
        const auto& Points = Tracks[Patient].Points;
        return Points.IsEmpty() ? 0.0 : Points.Last().Seconds;
    }

    void FMonitor::Mark(int32 Patient, const FString& Label)
    {
        auto& Marks = Tracks[Patient].Marks;
        if (Marks.Num() >= 256) { Marks.RemoveAt(0, 32, EAllowShrinking::No); }
        Marks.Add({Last(Patient), Label});
    }

    void FMonitor::SetFrozen(double At)
    {
        if (Frozen < 0 || At > Frozen)
        {
            for (int32 P=0; P<2; ++P) { FrozenSize[P] = Num(P); }
        }
        Frozen = At < 0 ? -1 : FMath::Clamp(At, 0.0, Now());
        Cursor = -1;
    }

    bool FMonitor::Capture(int32 Patient, const FHumanBodyState& Body, const FHumanVitals& Vitals,
        bool bForce, bool bManual, bool bGap)
    {
        FTrack& Track = Tracks[Patient];
        auto& Points = Track.Points;
        const double T = Body.SimulatedSeconds;
        if (!Points.IsEmpty() && (T < Last(Patient) || (!bForce && !bManual &&
            (T==Last(Patient) || (!Body.bDead && T-Last(Patient) < 0.4999))))) { return false; }
        if (Points.Num() >= 32768)
        {
            Points.RemoveAt(0, 2048, EAllowShrinking::No);
            FrozenSize[Patient] = FMath::Max(0, FrozenSize[Patient]-2048);
        }
        const bool bNewSegment = bGap || (!Points.IsEmpty() && T - Points.Last().Seconds > 5.01);
        // Forced checks, equipment changes and treatment can share a timestamp.
        // Preserve the preceding sample, including a last reading before disconnection.
        FPoint& Pt = Points.AddDefaulted_GetRef();
        Pt.Seconds = T;
        Pt.bBreak |= bNewSegment;
        Pt.Values[Pulse] = Vitals.PulseBpm;
        Pt.Values[Temperature] = Body.CoreTemperatureC;
        Pt.Values[Systolic] = Vitals.SystolicMmHg;
        Pt.Values[Diastolic] = Vitals.DiastolicMmHg;
        Pt.Values[Breathing] = Vitals.BreathsPerMinute;
        Pt.Values[Awareness] = static_cast<double>(Vitals.Consciousness);
        Pt.Values[Volume] = Body.BloodLitres;
        Pt.Values[LossRate] = 0;
        for (const auto& Injury : Body.Injuries) { Pt.Values[LossRate] += Injury.BleedingLitresPerHour; }
        Pt.Values[TotalLoss] = Body.TotalBloodLostLitres;
        Pt.Values[InternalLoss] = Body.InternalLossLitres;
        Pt.Values[ExternalLoss] = Body.ExternalLossLitres;
        Pt.Values[InitialLoss] = Body.InitialLossLitres;
        Pt.Values[Perfusion] = Vitals.Perfusion;
        Pt.Values[Pain] = Vitals.Pain * 100;
        Pt.Values[Delivery] = Vitals.OxygenDeliveryIndex;
        Pt.Values[Walking] = Vitals.WalkingCapacity * 100;
        Pt.Values[Working] = Vitals.WorkCapacity * 100;
        for (int32 Id=0; Id<=Awareness; ++Id)
        {
            const ESource Kind = Source(Patient, Id);
            const ESource Previous = Points.Num()>1 ? Points[Points.Num()-2].Sources[Id] : ESource::None;
            Pt.Sources[Id] = Kind;
            const bool bTimed = Kind == ESource::Cuff || Kind == ESource::Probe;
            if (Kind == ESource::Sensor || (Kind == ESource::Manual && bManual)
                || (bTimed && (bManual || bNewSegment || Kind != Previous || T >= Track.Next[Id])))
            {
                Pt.Observed |= Bit(Id);
                Track.Next[Id] = T + Interval;
            }
        }
        return true;
    }

    int32 FMonitor::AtOrBefore(int32 Patient, double At) const
    {
        const auto& Points = Tracks[Patient].Points;
        int32 Low = 0, High = Frozen >= 0 ? FrozenSize[Patient] : Points.Num();
        while (Low < High)
        {
            const int32 Mid = (Low+High)/2;
            if (Points[Mid].Seconds <= At) { Low = Mid + 1; }
            else { High = Mid; }
        }
        return Low - 1;
    }

    int32 FMonitor::FirstInWindow(int32 Patient, double Left) const
    {
        // Include every observation at the left edge, even when the clock was paused.
        const auto& Points = Tracks[Patient].Points;
        int32 Low = 0, High = Frozen >= 0 ? FrozenSize[Patient] : Points.Num();
        while (Low < High)
        {
            const int32 Mid = (Low+High)/2;
            if (Points[Mid].Seconds < Left) { Low = Mid + 1; }
            else { High = Mid; }
        }
        return Low;
    }

    // All view and export callers use this projection. Raw values stay private to the recorder.
    bool FMonitor::Sample(int32 Patient, int32 Index, int32 Id, double& Value, ESource& Kind, bool& bBreak) const
    {
        Value = 0;
        Kind = ESource::None;
        bBreak = true;
        if (!(Available() & Bit(Id)) || !Tracks[Patient].Points.IsValidIndex(Index)) { return false; }
        const FPoint& Pt = Tracks[Patient].Points[Index];
        if (Layout.Profile == All) { Kind = ESource::Model; }
        else
        {
            Kind = Pt.Sources[Id];
            if (!(Pt.Observed & Bit(Id))) { return false; }
            const ESource Current=Source(Patient,Id);
            if (Current==ESource::Manual && Kind!=ESource::Manual) { return false; }
            if (Restricted() && Current!=ESource::Offline && Kind!=Current) { return false; }
        }
        bBreak = Pt.bBreak;
        Value = Pt.Values[Id];
        return true;
    }

    FReading FMonitor::Read(int32 Patient, int32 Id, double At) const
    {
        FReading Result;
        if (!(Available() & Bit(Id))) { return Result; }
        const int32 End = AtOrBefore(Patient, At);
        if (End < 0) { return Result; }
        Result.Status = Layout.Profile == All ? ESource::Model : Tracks[Patient].Points[End].Sources[Id];
        if (Layout.Profile!=All && Result.Status==ESource::Model) { Result.Status=ESource::None; }
        for (int32 I=End; I>=0; --I)
        {
            bool bGap;
            if (Sample(Patient, I, Id, Result.Value, Result.Source, bGap))
            {
                Result.bValid = true;
                Result.Age = At - Stamp(Patient,I);
                break;
            }
        }
        return Result;
    }
}
