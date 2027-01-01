///////////////////////////////////////////////////////////////////////
// PGSuper - Prestressed Girder SUPERstructure Design and Analysis
// Copyright © 1999-2026  Washington State Department of Transportation
//                        Bridge and Structures Office
//
// This program is free software; you can redistribute it and/or modify
// it under the terms of the Alternate Route Open Source License as 
// published by the Washington State Department of Transportation, 
// Bridge and Structures Office.
//
// This program is distributed in the hope that it will be useful, but 
// distribution is AS IS, WITHOUT ANY WARRANTY; without even the implied 
// warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See 
// the Alternate Route Open Source License for more details.
//
// You should have received a copy of the Alternate Route Open Source 
// License along with this program; if not, write to the Washington 
// State Department of Transportation, Bridge and Structures Office, 
// P.O. Box  47340, Olympia, WA 98503, USA or e-mail 
// Bridge_Support@wsdot.wa.gov
///////////////////////////////////////////////////////////////////////

#include "stdafx.h"
#include "SectionTransitions.h"
#include <algorithm>

using WBFL::Geometry::Point2d;

Point2d PGS::Analysis::GetEccentricity(const Point2d& centroid, const Point2d& strands)
{
   return Point2d(strands.X() - centroid.X(), centroid.Y() - strands.Y());
}

Point2d PGS::Analysis::GetStrandPosition(const Point2d& centroid, const Point2d& eccentricity)
{
   return Point2d(centroid.X() + eccentricity.X(), centroid.Y() - eccentricity.Y());
}

const PGS::Analysis::SectionTransition* PGS::Analysis::FindTransition(const std::vector<SectionTransition>& transitions, Float64 location)
{
   const auto found = std::find_if(transitions.begin(), transitions.end(), [location](const auto& transition) { return IsEqual(transition.Location, location); });
   return found == transitions.end() ? nullptr : &*found;
}

Float64 PGS::Analysis::GetEccentricityChange(const std::vector<SectionTransition>& transitions, Float64 start, Float64 end)
{
   Float64 change = 0.0;
   for (const auto& transition : transitions)
   {
      if (IsLT(start, transition.Location) && IsLT(transition.Location, end)) change += transition.RightCentroid.Y() - transition.LeftCentroid.Y();
   }
   return change;
}

void PGS::Analysis::AddTransitionMoments(std::vector<EquivPretensionLoad>& loads, const SectionTransition& transition, Float64 P, const Point2d& strands, Float64 precamber, Float64 segmentLength)
{
   auto addLoad = [&](Float64 force, const Point2d& eccentricity)
   {
      EquivPretensionLoad load;
      load.Xs = transition.Location;
      load.Xe = segmentLength;
      load.P = force;
      load.ex = eccentricity.X();
      load.eye = eccentricity.Y();
      load.Precamber = precamber;
      load.Ls = segmentLength;
      load.Mx = force * eccentricity.Y();
      load.My = -force * eccentricity.X(); // strands on the right bend the girder to the left
      loads.push_back(load);
   };
   addLoad(-P, GetEccentricity(transition.LeftCentroid, strands)); // the strands end at the left side...
   addLoad(P, GetEccentricity(transition.RightCentroid, strands)); // ... and begin again at the right side
}
