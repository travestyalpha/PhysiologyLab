#include "LabFall.h"

namespace LabFall
{
    const TArray<FName>& Joints()
    {
        static const TArray<FName> Names={TEXT("pelvis"),TEXT("spine_02"),TEXT("spine_05"),TEXT("neck_01"),TEXT("head"),
            TEXT("upperarm_l"),TEXT("lowerarm_l"),TEXT("hand_l"),TEXT("upperarm_r"),TEXT("lowerarm_r"),TEXT("hand_r"),
            TEXT("thigh_l"),TEXT("calf_l"),TEXT("foot_l"),TEXT("thigh_r"),TEXT("calf_r"),TEXT("foot_r")};
        return Names;
    }

    FSurface Surface(const FLabSettings& Settings, int32 Lane)
    {
        if (Lane==0 && Settings.LaneA)
        {
            return Settings.LaneA==1 ? FSurface{} : FSurface{ELabSurface::CrashMat,Settings.LaneA==2 ? 10. : 30.};
        }
        return {Settings.Surface,Settings.Surface==ELabSurface::CrashMat ? Settings.MatCm : 0.};
    }

    FString FSurface::Label() const
    {
        return Kind==ELabSurface::CrashMat ? FString::Printf(TEXT("Mat %.0f cm"),Cm)
            : FString(Kind==ELabSurface::Concrete ? TEXT("Concrete") : TEXT("Turf"));
    }

    const TCHAR* Request(ELabLanding Landing)
    {
        return Landing==ELabLanding::LeftSide ? TEXT("Left side") : Landing==ELabLanding::Back ? TEXT("Back") : TEXT("Feet");
    }

    const TCHAR* Site(EHumanRegion Region)
    {
        static const TCHAR* Labels[]={TEXT("Head"),TEXT("Chest"),TEXT("Abdomen"),TEXT("Left arm"),TEXT("Right arm"),
            TEXT("Left leg"),TEXT("Right leg"),TEXT("Left foot"),TEXT("Right foot")};
        return Labels[int32(Region)];
    }

    const TCHAR* KindName(int32 Choice)
    {
        static const TCHAR* Names[]={TEXT("No injury"),TEXT("Fracture"),TEXT("Contusion"),TEXT("Laceration"),TEXT("Internal bleed")};
        return Names[Choice];
    }

    FLabInjury Preset(const FLabSettings& Settings)
    {
        using I=EHumanInjury;
        const I Kinds[]={I::Contusion,I::Fracture,I::Contusion,I::Laceration,I::InternalBleeding};
        const EHumanRegion Region=EHumanRegion(Settings.AuthoredSite);
        FLabInjury Injury{Region,Kinds[Settings.AuthoredKind],Site(Region),0.62,0};
        if (Settings.AuthoredKind==3 || Settings.AuthoredKind==4)
        {
            Injury.InitialLitres=0.05;
            Injury.Bleeding=1.2;
        }
        return Injury;
    }

    bool MapRegion(FName Bone,EHumanRegion& Out)
    {
        const FString Name=Bone.ToString();
        const bool Left=Name.EndsWith(TEXT("_l"));
        using R=EHumanRegion;
        if (Name==TEXT("head") || Name.StartsWith(TEXT("neck"))) { Out=R::Head; }
        else if (Name==TEXT("pelvis") || Name==TEXT("spine_01") || Name==TEXT("spine_02")) { Out=R::Abdomen; }
        else if (Name.StartsWith(TEXT("spine_")) || Name.StartsWith(TEXT("clavicle"))) { Out=R::Chest; }
        else if (!Left && !Name.EndsWith(TEXT("_r"))) { return false; }
        else if (Name.Contains(TEXT("arm")) || Name.StartsWith(TEXT("hand"))) { Out=Left?R::LeftArm:R::RightArm; }
        else if (Name.StartsWith(TEXT("thigh")) || Name.StartsWith(TEXT("calf"))) { Out=Left?R::LeftLeg:R::RightLeg; }
        else if (Name.StartsWith(TEXT("foot")) || Name.StartsWith(TEXT("ball"))) { Out=Left?R::LeftFoot:R::RightFoot; }
        else { return false; }
        return true;
    }

    FString FContact::Region() const
    {
        EHumanRegion R;
        return MapRegion(Bone,R) ? Site(R) : TEXT("Unmapped");
    }

    FString FHistory::Match() const
    {
        using R=EHumanRegion;
        R Region;
        if (bFallback) {return TEXT("Fallback / first contact missed");}
        if (!Hits.Num() || !MapRegion(Hits[0].Bone,Region)) {return TEXT("Unresolved");}
        if (Hits[0].bOffPad) { return TEXT("Off pad"); }
        if (Requested==ELabLanding::Back && (Region==R::Chest || Region==R::Abdomen))
        {
            return TEXT("Trunk / orientation unknown");
        }
        if (Requested==ELabLanding::LeftSide && (Region==R::Chest || Region==R::Abdomen || Region==R::Head))
        {
            return TEXT("Side unknown");
        }
        const bool MatchLeft=Region==R::LeftArm || Region==R::LeftLeg || Region==R::LeftFoot;
        const bool MatchFeet=Region==R::LeftFoot || Region==R::RightFoot;
        return ((Requested==ELabLanding::LeftSide && MatchLeft) || (Requested==ELabLanding::Feet && MatchFeet))
            ? TEXT("Consistent") : TEXT("Mismatch");
    }

    FString FHistory::Summary() const
    {
        return FString::Printf(TEXT("%s requested / %s first\n%s  ·  %s"),Request(Requested),
            Hits.IsEmpty()?TEXT("Unknown"):*Hits[0].Region(),*Match(),*Pad.Label());
    }

    bool FHistory::Append(const FContact& C,FLabCase& Actual)
    {
        if (Hits.Num()>=8192) { ++Omitted; return false; }
        auto& Hit=Hits.Add_GetRef(C);
        EHumanRegion R;
        // A provisional game response to a resolved contact. The requested pose is never an input.
        if (!bPhysics || C.bOffPad || !C.bVelocity || !MapRegion(C.Bone,R) || C.Approach()<0.75 ||
            !FMath::IsFinite(C.Score()) || C.Score()<55 ||
            Actual.Injuries.ContainsByPredicate([R](const FLabInjury& I){return I.Region==R;})) { return false; }
        const bool Trunk=R==EHumanRegion::Chest || R==EHumanRegion::Abdomen;
        const bool Limb=!Trunk && R!=EHumanRegion::Head;
        const bool Internal=Trunk && C.Score()>=210;
        const bool Fracture=Limb && C.Score()>=150;
        const auto Kind=Internal ? EHumanInjury::InternalBleeding : Fracture ? EHumanInjury::Fracture : EHumanInjury::Contusion;
        const double Strength=FMath::Clamp(C.Score()/340.,0.1,1.);
        FLabInjury Record{R,Kind,Site(R),Strength,Internal?1.2*Strength:0.0};
        Record.EvidenceBone=C.Bone;
        Record.InitialLitres=Internal?0.05*Strength:0;
        Hit.SiteIndex=Actual.Injuries.Add(Record);
        return true;
    }
}
