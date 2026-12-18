#include "LabTrial.h"

#include "JsonObjectConverter.h"
#include "Serialization/JsonWriter.h"
#include "Misc/EngineVersion.h"

namespace LabTrial
{
    using namespace LabMonitor;
    static const TCHAR* Page =
#include "TrialPage.inl"
    ;

    struct FEvidence { int32 PMID; const TCHAR* Scope; };
    // Background for one question in each case. No fitted coefficients or clinical protocols.
    static FEvidence Context(int32 Case)
    {
        if (Case==0) { return {32346772,TEXT("Standing-height hip impact and posture. Does not establish high-drop thresholds.")}; }
        if (Case==1) { return {25712295,TEXT("Wet clothing and insulation in a cold chamber. The lab uses a separate assumed cooling rate.")}; }
        if (Case>=2 && Case<=5) { return {12003882,TEXT("Driver air bags and mortality. Population evidence cannot predict an occupant injury.")}; }
        if (Case==9) { return {26808839,TEXT("Burn registry and cooling outcomes. No calibration of the modeled healing curve.")}; }
        if (Case==6 || Case==12 || Case==14) { return {37596184,TEXT("Prehospital extremity trauma observations. Context for reviewing decisions only.")}; }
        if (Case==7) { return {24426956,TEXT("Mountain biking hand and wrist injury patterns. No estimate of risk at this road speed.")}; }
        if (Case==11) { return {2350156,TEXT("Shoulder and chest wall impalement case report. Anatomy differs from the lab arm case.")}; }
        return {21349628,TEXT("Major trauma registry. Compare trends cautiously. Vital signs cannot specify exact volume lost.")};
    }

    static bool Has(const FPoint& Point, int32 C, bool Learner)
    {
        return !Learner || (C<=Awareness && (Point.Observed & Bit(C)) &&
            Point.Sources[C]!=ESource::None && Point.Sources[C]!=ESource::Offline && Point.Sources[C]!=ESource::Model);
    }

    template<class Writer>
    static void WriteImpact(Writer& W,const FTrack& Track)
    {
        const auto& F=Track.Fall;
        W->WriteValue(TEXT("floorLitres"),Track.Surface.Reached);
        W->WriteArrayStart(TEXT("floorDeposits"));
        for (const auto& Cell : Track.Surface.Cells)
        {
            W->WriteObjectStart();
            W->WriteValue(TEXT("site"),Cell.SiteId);
            W->WriteValue(TEXT("litres"),Cell.Litres);
            W->WriteValue(TEXT("firstS"),Cell.FirstS);
            W->WriteValue(TEXT("lastS"),Cell.LastS);
            W->WriteValue(TEXT("xCm"),Cell.Point.X);
            W->WriteValue(TEXT("yCm"),Cell.Point.Y);
            W->WriteValue(TEXT("zCm"),Cell.Point.Z);
            W->WriteObjectEnd();
        }
        W->WriteArrayEnd();
        if (F.Height<=0) {return;}
        W->WriteObjectStart(TEXT("fall"));
        W->WriteValue(TEXT("heightM"),F.Height);
        W->WriteValue(TEXT("matMassKg"),F.Pad.Cm>0 ? 20.0 : 0.0);
        W->WriteValue(TEXT("regionMap"),TEXT("Pelvis and low spine map to the abdomen proxy. Upper spine and clavicle map to chest. Limb sites use bone side. A first contact is not a diagnosis."));
        W->WriteValue(TEXT("mode"), F.bPhysics?TEXT("Physics"):TEXT("Authored case"));
        W->WriteValue(TEXT("requested"),LabFall::Request(F.Requested));
        W->WriteValue(TEXT("match"),F.Match());
        W->WriteValue(TEXT("fallback"),F.bFallback);
        W->WriteValue(TEXT("omitted"),F.Omitted);
        W->WriteValue(TEXT("surface"),F.Pad.Label());
        W->WriteValue(TEXT("thicknessCm"),F.Pad.Cm);
        W->WriteValue(TEXT("strokeCm"),F.Pad.StrokeCm());
        W->WriteValue(TEXT("springPerS2"),F.Pad.Stiffness());
        W->WriteValue(TEXT("dampingPerS"),F.Pad.Damping());
        W->WriteValue(TEXT("peakTravelCm"),F.PeakTravel);
        W->WriteValue(TEXT("peakReboundCm"),F.PeakRebound);
        W->WriteValue(TEXT("releaseS"),F.ReleaseTime);
        if (!F.bPhysics) { W->WriteValue(TEXT("assigned"),F.Assigned); }
        W->WriteValue(TEXT("frameLayout"),TEXT("scene seconds, game interval seconds, selected live speed"));
        W->WriteArrayStart(TEXT("gameFrames"));
        for (const auto& Frame : F.Frames)
        {
            W->WriteArrayStart();
            W->WriteValue(Frame.SceneS);
            W->WriteValue(Frame.DeltaS);
            W->WriteValue(Frame.LiveSpeed);
            W->WriteArrayEnd();
        }
        W->WriteArrayEnd();
        W->WriteValue(TEXT("launchMps"),F.LaunchMps.ToString());
        W->WriteValue(TEXT("spinDegS"),F.SpinDeg.ToString());
        W->WriteValue(TEXT("rules"),TEXT("First qualifying callback per mapped region. Score = 0.5 × downward relative approach × absolute vertical impulse. Minimum approach 0.75 m/s and score 55. Limb fracture from 150, trunk internal loss from 210, otherwise contusion. Simulation settings only."));
        W->WriteValue(TEXT("sampling"),TEXT("Frame timestamps. Bone centre velocity and pad velocity from the previous physics frame. Unreal callback impulses can combine solver contacts. First 1.25 s, up to 8192 callbacks. First means callback order within a frame."));
        W->WriteArrayStart(TEXT("contacts"));
        for (const auto& H : F.Hits)
        {
            W->WriteObjectStart();
            W->WriteValue(TEXT("sceneS"),H.Seconds);
            W->WriteValue(TEXT("bone"),H.Bone.ToString());
            W->WriteValue(TEXT("region"),H.Region());
            W->WriteValue(TEXT("offPad"),H.bOffPad);
            W->WriteValue(TEXT("siteId"),H.SiteIndex+1);
            W->WriteValue(TEXT("compressionCm"),H.CompressionCm);
            W->WriteValue(TEXT("padMps"),H.PadSpeed);
            W->WriteArrayStart(TEXT("pointCm"));
            for (double V : {H.PositionCm.X,H.PositionCm.Y,H.PositionCm.Z}) {W->WriteValue(V);}
            W->WriteArrayEnd();
            W->WriteArrayStart(TEXT("impulseNs"));
            for (double V : {H.ImpulseNs.X,H.ImpulseNs.Y,H.ImpulseNs.Z}) {W->WriteValue(V);}
            W->WriteArrayEnd();
            if (H.bVelocity)
            {
                W->WriteArrayStart(TEXT("beforeMps"));
                for (double V : {H.BeforeMps.X,H.BeforeMps.Y,H.BeforeMps.Z}) {W->WriteValue(V);}
                W->WriteArrayEnd();
                W->WriteValue(TEXT("approachMps"),H.Approach());
                W->WriteValue(TEXT("score"),H.Score());
            }
            W->WriteObjectEnd();
        }
        W->WriteArrayEnd();
        W->WriteArrayStart(TEXT("joints"));
        for (const auto& Name : LabFall::Joints()) {W->WriteValue(Name.ToString());}
        W->WriteArrayEnd();
        W->WriteValue(TEXT("poseLayout"),TEXT("scene seconds, pad travel cm, then x y z in cm relative to lane for each joint"));
        W->WriteArrayStart(TEXT("poses"));
        for (const auto& Pose : F.Poses)
        {
            W->WriteArrayStart();
            W->WriteValue(Pose.Seconds);
            W->WriteValue(Pose.Travel);
            for (const auto& V : Pose.Points)
            {
                for (double X : {V.X,V.Y,V.Z}) {W->WriteValue(FMath::RoundToDouble(X*10)/10.);}
            }
            W->WriteArrayEnd();
        }
        W->WriteArrayEnd();
        W->WriteObjectEnd();
    }

    static FString Finding(const FTrack& Track, const FHumanInjuryRecord& Injury)
    {
        const FString Site = Track.ActualSites.IsValidIndex(Injury.Id-1)
            ? FString(Track.ActualSites[Injury.Id-1].Site) : UEnum::GetDisplayValueAsText(Injury.Region).ToString();
        return FString::Printf(TEXT("Site %d · %s / %s / %.3f L at onset / %.3f L lost / %.3f L/h / %s"),Injury.Id,*Site,
            *UEnum::GetDisplayValueAsText(Injury.Kind).ToString(),Injury.InitialLossLitres,Injury.BloodLostLitres,Injury.BleedingLitresPerHour,
            Injury.HealingFraction>=1 ? TEXT("resolved") : TEXT("unresolved"));
    }

    static FString Outcome(const FTrack& Track)
    {
        const auto& B = Track.Final;
        if (!Track.bOnset) { return TEXT("No incident recorded"); }
        if (B.bDead) { return FString(TEXT("Model stopped / "))+B.CauseOfDeath.ToString(); }
        return FString::Printf(TEXT("%s / %.3f L lost / %.3f L replaced%s"),
            *Format(Awareness,Track.Samples.Last().Values[Awareness]),B.TotalBloodLostLitres,B.BloodReplacedLitres,
            B.bRewarming ? TEXT(" / rewarming") : B.ColdExposureCPerHour>0 ? TEXT(" / ongoing cooling") : TEXT(""));
    }

    FString FRun::Review(bool bLearner) const
    {
        bLearner |= Learner();
        FString Text = Plan + TEXT("    /    ") + Reason + TEXT("\n") + Objective;
        if (!bLearner && !bBranch && Reference>=0 && Status==EStatus::Completed)
        {
            auto Read=[this](const FTrack& T){
                return Reference==0?T.Impulse:Reference==1?1000.*T.Final.ExternalLossLitres:T.Final.CoreTemperatureC;
            };
            double A=Read(Tracks[0]), B=Read(Tracks[1]);
            Text+=FString::Printf(TEXT("\n\n%s     /     A  %.2f     /     B  %.2f     /     B − A  %+.2f"),
                Reference==0?TEXT("Peak impulse (N·s)"):Reference==1?TEXT("External loss (mL)"):TEXT("Core temperature (°C)"),A,B,B-A);
        }
        for (int32 I=0; I<2; ++I)
        {
            const auto& Track = Tracks[I];
            Text += TEXT("\n\n") + Track.Name + TEXT("    /    ");
            if (Track.Samples.IsEmpty()) { Text += TEXT("No samples"); continue; }
            Text += Time(Track.Samples.Last().Seconds) + (bLearner ? TEXT("    /    Observations") : TEXT("    /    ")+Outcome(Track));
            Text += TEXT("\n");
            for (int32 C : {Pulse, Temperature, Systolic, Diastolic, Breathing, Awareness})
            {
                const FPoint* First=nullptr;
                const FPoint* Last=nullptr;
                for (const auto& Pt : Track.Samples)
                {
                    if (Has(Pt,C,bLearner)) { if (!First) { First=&Pt; } Last=&Pt; }
                }
                if (!First) { continue; }
                Text += FString::Printf(TEXT("%s  %s → %s %s%s%s"), Channel(C).Name,*Format(C,First->Values[C]),
                    *Format(C,Last->Values[C]),C==Awareness?TEXT(""):Channel(C).Unit,bLearner ? *(TEXT(" @ ")+Time(Last->Seconds)) : TEXT(""),
                    (C==Temperature || C==Diastolic)?TEXT("\n"):TEXT("       "));
            }
            if (!bLearner && Track.Fall.Height>0)
            {
                Text+=TEXT("\n")+Track.Fall.Summary()+FString::Printf(TEXT("  /  %.2f cm travel  /  %.2f N·s peak"),Track.Fall.PeakTravel,Track.Impulse);
            }
            if (!bLearner) { for (const auto& Injury : Track.Final.Injuries) { Text += TEXT("\n")+Finding(Track,Injury); } }
        }
        if (!bLearner && bBranch && !Tracks[0].Samples.IsEmpty() && !Tracks[1].Samples.IsEmpty())
        {
            const auto& A=Tracks[0].Samples.Last();
            const auto& B=Tracks[1].Samples.Last();
            if (FMath::IsNearlyEqual(A.Seconds,B.Seconds))
            {
                Text += FString::Printf(TEXT("\n\nMATCHED ENDPOINT    /    B minus A    /    %+.3f L cumulative loss    /    %+.0f bpm"),
                    B.Values[TotalLoss]-A.Values[TotalLoss],B.Values[Pulse]-A.Values[Pulse]);
            }
            else { Text += TEXT("\n\nDifferent terminal times. Use recorded replay to inspect matched times."); }
        }
        Text += TEXT("\n\nRECORDED ACTIONS\n");
        for (const auto& E : Events)
        {
            if (!bLearner || !E.bPrivate)
            {
                Text += Time(E.Seconds)+TEXT("    ")+(E.Patient<0 ? TEXT("Both") : *Tracks[E.Patient].Name)+TEXT("    ")+E.Action+TEXT("\n");
            }
        }
        return Text;
    }

    template<typename T> static FString StructJson(const T& Value)
    {
        FString Result;
        FJsonObjectConverter::UStructToJsonObjectString(Value,Result,0,0,0,nullptr,false);
        return Result;
    }

    void FRun::Export(bool bLearner, FString& Json, FString& Csv, FString& Html) const
    {
        // Project the permitted data once. CSV, JSON and offline playback share this exact projection.
        bLearner |= Learner();
        Json.Reset();
        const int32 Width = bLearner ? int32(Awareness)+1 : int32(Count);
        const auto W = TJsonWriterFactory<TCHAR,TCondensedJsonPrintPolicy<TCHAR>>::Create(&Json);
        W->WriteObjectStart();
        W->WriteValue(TEXT("schema"),TEXT("physiology.trial/3.0"));
        W->WriteValue(TEXT("id"),Id);
        W->WriteValue(TEXT("startUtc"),StartUTC);
        W->WriteValue(TEXT("endUtc"),EndUTC);
        W->WriteValue(TEXT("status"),StatusName(Status));
        W->WriteValue(TEXT("reason"),Reason);
        W->WriteValue(TEXT("audience"),bLearner ? TEXT("Learner") : Role==EAccess::Instructor ? TEXT("Instructor") : TEXT("Sandbox"));
        W->WriteValue(TEXT("case"),Scenario.Name);
        W->WriteValue(TEXT("maturity"),Reference>=0 ? TEXT("Reference / 1.0") : TEXT("Sandbox / experimental"));
        if (Reference>=0)
        {
            W->WriteValue(TEXT("referenceId"),Reference==0?TEXT("fall"):Reference==1?TEXT("external"):TEXT("cold"));
            W->WriteValue(TEXT("variable"),Reference==0?TEXT("landing surface"):TEXT("first aid timing in B versus no care in A"));
        }
        W->WriteValue(TEXT("objective"),Objective);
        W->WriteValue(TEXT("endpoint"),Plan);
        W->WriteValue(TEXT("environment"),Environment);
        W->WriteValue(TEXT("engine"),FEngineVersion::Current().ToString());
        W->WriteValue(TEXT("build"),TEXT("PhysiologyLab 1.0.0"));
        W->WriteValue(TEXT("model"),TEXT("HumanPhysiology 1.0.0"));
        W->WriteValue(TEXT("review"),TEXT("Unreviewed simulation. No clinical or assessment validation."));
        W->WriteValue(TEXT("guideline"),TEXT("No protocol implemented. Jurisdiction and guideline version unassigned."));
        W->WriteValue(TEXT("limits"),TEXT("Authored cases and illustrative equipment. Contact and response estimates are provisional. Missing intervals stay unmeasured."));
        if (!bLearner)
        {
            W->WriteValue(TEXT("parent"),Parent);
            W->WriteValue(TEXT("seed"),Seed);
            W->WriteValue(TEXT("randomness"),TEXT("No stochastic injury draws. The scene solver is not seeded and can vary."));
            W->WriteValue(TEXT("comparison"),bBranch ?
                FString::Printf(TEXT("%s / delay %.0f vs %.0f s. Same Quinn snapshot at %.3f s, same team, 4.5 s animation allowance and step grid. No later dispatches."),Team(Stage),Delay,Alternative,Cut)
                : Reference==0 ? FString(TEXT("Matched release. A uses concrete. B uses the recorded surface. Neither lane receives care. Live frame timing affects the solver."))
                : Tracks[0].Fall.Height>0 ? FString(TEXT("Shared height and requested pose. Compare the recorded rigs, pads and solver contacts below. Only B can receive care."))
                : FString(TEXT("Same scenario and settings. A is the untreated reference. B can receive care. Body profiles and scene contacts are recorded separately.")));
            W->WriteValue(TEXT("branch"),bBranch);
            W->WriteArrayStart(TEXT("overrides"));
            for (const auto& Entry : Overrides) { W->WriteValue(Entry); }
            W->WriteArrayEnd();
            if (DispatchState.IsSet())
            {
                W->WriteRawJSONValue(TEXT("dispatchState"),StructJson(DispatchState.GetValue()));
                W->WriteValue(TEXT("dispatchDelayS"),Delay);
                W->WriteValue(TEXT("dispatchTeam"),Team(Stage));
            }
            const auto Ref=Context(CaseIndex);
            W->WriteValue(TEXT("pmid"),Ref.PMID);
            W->WriteValue(TEXT("scope"),Ref.Scope);
        }
        W->WriteArrayStart(TEXT("events"));
        for (const auto& E : Events)
        {
            if (bLearner && E.bPrivate) { continue; }
            W->WriteObjectStart();
            W->WriteValue(TEXT("track"),E.Patient);
            W->WriteValue(TEXT("s"),E.Seconds);
            W->WriteValue(TEXT("action"),E.Action);
            W->WriteObjectEnd();
        }
        W->WriteArrayEnd();
        W->WriteArrayStart(TEXT("channels"));
        Csv = TEXT("track,seconds,new_segment,sources,observed_mask");
        for (int32 C=0; C<Width; ++C)
        {
            W->WriteObjectStart();
            W->WriteValue(TEXT("name"),Channel(C).Name);
            W->WriteValue(TEXT("unit"),Channel(C).Unit);
            W->WriteValue(TEXT("digits"),Channel(C).Decimals);
            W->WriteObjectEnd();
            Csv += FString::Printf(TEXT(",%s [%s]"),Channel(C).Name,Channel(C).Unit);
        }
        W->WriteArrayEnd();
        W->WriteValue(TEXT("rowLayout"),TEXT("seconds, new segment (1), six source codes, observed bit mask, channel values in order. Consciousness 0..4 = Alert, Impaired, Confused, Unresponsive, Dead. A new segment breaks the trace."));
        W->WriteValue(TEXT("sources"),bLearner
            ? TEXT("N unavailable, M manual, S sensor, C cuff, P probe, X disconnected. Only actual measurements are included.")
            : TEXT("N unavailable, M manual, S sensor, C cuff, P probe, X disconnected, A model. Full records show model values. Observation bits mark actual instrument or manual samples."));
        Csv += TEXT("\r\n");
        W->WriteArrayStart(TEXT("tracks"));
        for (int32 I=0; I<2; ++I)
        {
            const auto& Track = Tracks[I];
            W->WriteObjectStart();
            W->WriteValue(TEXT("name"),Track.Name);
            W->WriteValue(TEXT("equipment"),Track.Setup);
            if (!bLearner && !bAbandoned && Track.Samples.Num())
            {
                WriteImpact(W,Track);
                W->WriteRawJSONValue(TEXT("profile"),StructJson(Track.Profile));
                W->WriteRawJSONValue(TEXT("initial"),StructJson(Track.Initial));
                W->WriteRawJSONValue(TEXT("final"),StructJson(Track.Final));
                W->WriteValue(TEXT("stress"),Track.Stress);
                W->WriteValue(TEXT("exertionMET"),Track.Exertion);
                W->WriteValue(TEXT("observed"),Track.Contact);
                W->WriteValue(TEXT("sceneSeconds"),Track.SceneTime);
                W->WriteValue(TEXT("peakImpulseNs"),Track.Impulse);
                W->WriteValue(TEXT("nominalSpeedMps"),Track.Speed);
                W->WriteValue(TEXT("outcome"),Outcome(Track));
                W->WriteArrayStart(TEXT("sites"));
                for (const auto& Injury : Track.Final.Injuries) { W->WriteValue(Finding(Track,Injury)); }
                W->WriteArrayEnd();
                W->WriteArrayStart(TEXT("interventions"));
                for (const auto& Event : Track.Care) { W->WriteRawJSONValue(StructJson(Event)); }
                W->WriteArrayEnd();
            }
            W->WriteArrayStart(TEXT("rows"));
            for (const FPoint& P : Track.Samples)
            {
                FString Codes;
                uint32 Seen=0;
                for (int32 C=0; C<=Awareness; ++C)
                {
                    Codes.AppendChar(TEXT("NMSCPXA")[int32(P.Sources[C])]);
                    if (Has(P,C,true)) { Seen |= Bit(C); }
                }
                const FString Prefix = FString::Printf(TEXT("%.17g,%d,"),P.Seconds,P.bBreak?1:0);
                FString Row = TEXT("[")+Prefix+TEXT("\"")+Codes+TEXT("\",")+FString::FromInt(Seen);
                Csv += (I==0 ? TEXT("A,") : TEXT("B,"))+Prefix+Codes+TEXT(",")+FString::FromInt(Seen);
                for (int32 C=0; C<Width; ++C)
                {
                    const bool Present = Has(P,C,bLearner);
                    const FString Cell = Present ? FString::Printf(TEXT("%.17g"),P.Values[C]) : FString();
                    Csv += TEXT(",")+Cell;
                    Row += TEXT(",")+(Present ? Cell : FString(TEXT("null")));
                }
                Csv += TEXT("\r\n");
                Row += TEXT("]");
                W->WriteRawJSONValue(Row);
            }
            W->WriteArrayEnd();
            W->WriteObjectEnd();
        }
        W->WriteArrayEnd();
        W->WriteObjectEnd();
        W->Close();
        // Drop the full-record renderer as well as its data in the learner edition.
        FString Template(Page);
        if (bLearner)
        {
            int32 Begin;
            while ((Begin=Template.Find(TEXT("/*full*/")))!=INDEX_NONE)
            {
                const int32 End=Template.Find(TEXT("/*end*/"),ESearchCase::CaseSensitive,ESearchDir::FromStart,Begin);
                check(End!=INDEX_NONE);
                Template.RemoveAt(Begin,End+7-Begin,EAllowShrinking::No);
            }
        }
        Html = Template.Replace(TEXT("@@DATA@@"),*Json.Replace(TEXT("<"),TEXT("\\u003c")));
    }
}
