#pragma once
#include "HumanPhysiologyHost.h"

// An event from the simulation, independent of the mesh pool or camera.
// The host routes to the correct person and supplies one persistent command sequence.
// Point values and site are authored game settings. No inference from vehicle speed.
template<class TTrafficEvent>
bool MakePedestrianInput(const TTrafficEvent& Hit, int32 ExpectedPerson, int64 Sequence,
    double Points, double Armour, FHumanGameInput& Out)
{
    if (ExpectedPerson<0 || Hit.Ped!=ExpectedPerson || Sequence<=0 || !FMath::IsFinite(Hit.Time)) {return false;}
    Out=FHumanGameInput();
    Out.Sequence=Sequence;
    Out.Points=Points;
    Out.ArmourFraction=Armour;
    Out.Region=EHumanRegion::LeftLeg;
    Out.Injury=EHumanInjury::Laceration;
    Out.InitialLitres=.04;
    Out.LitresPerHour=1.2;
    return true;
}
