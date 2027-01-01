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

// Tests of the moments of strands where the section changes abruptly (AnalysisAgent\\SectionTransitions.h)

#include "stdafx.h"
#include "CppUnitTest.h"
#include <..\AnalysisAgent\SectionTransitions.h>

using namespace Microsoft::VisualStudio::CppUnitTestFramework;
using namespace PGS::Analysis;

namespace BridgeAgentUnitTests
{
   TEST_CLASS(SectionTransitionsTests)
   {
      static constexpr Float64 Tolerance = 1.0e-9;

      // 100 long with end blocks of 6. The centroid is 20 below the top in the end blocks, and 25 between them.
      static std::vector<SectionTransition> EndBlocks()
      {
         return { { 6.0, { 0.0, -20.0 }, { 0.0, -25.0 } }, { 94.0, { 0.0, -25.0 }, { 0.0, -20.0 } } };
      }

      /// Moment in the girder at a location, from the moments to the left of it
      static Float64 Moment(const std::vector<EquivPretensionLoad>& loads, Float64 x)
      {
         Float64 moment = 0.0;
         for (const auto& load : loads) if (load.Xs < x) moment += load.Mx;
         return moment;
      }

      static Float64 AxialForce(const std::vector<EquivPretensionLoad>& loads)
      {
         Float64 force = 0.0;
         for (const auto& load : loads) force += load.P;
         return force;
      }

   public:
      TEST_METHOD(EccentricityAndPositionAreOpposites)
      {
         const WBFL::Geometry::Point2d centroid(1.0, -20.0), strands(3.0, -50.0);
         const auto eccentricity = GetEccentricity(centroid, strands);
         Assert::AreEqual(2.0, eccentricity.X(), Tolerance);
         Assert::AreEqual(30.0, eccentricity.Y(), Tolerance);
         Assert::IsTrue(GetStrandPosition(centroid, eccentricity) == strands);
      }

      TEST_METHOD(TwoMomentsInOppositeDirections)
      {
         std::vector<EquivPretensionLoad> loads;
         AddTransitionMoments(loads, EndBlocks().front(), 10.0, { 0.0, -50.0 }, 0.0, 100.0);
         Assert::IsTrue(loads.size() == 2);
         Assert::AreEqual(30.0, loads[0].eye, Tolerance);
         Assert::AreEqual(-300.0, loads[0].Mx, Tolerance); // end block, e = 50 - 20
         Assert::AreEqual(25.0, loads[1].eye, Tolerance);
         Assert::AreEqual(250.0, loads[1].Mx, Tolerance); // e = 50 - 25
         Assert::AreEqual(6.0, loads[0].Xs, Tolerance);
         Assert::AreEqual(6.0, loads[1].Xs, Tolerance);
         Assert::AreEqual(0.0, AxialForce(loads), Tolerance);
      }

      TEST_METHOD(MomentIsForceTimesEccentricityEverywhere)
      {
         const Float64 P = 10.0;
         std::vector<EquivPretensionLoad> loads(1);
         loads[0].Mx = P * 30.0; // at the start, in the end block
         for (const auto& transition : EndBlocks()) AddTransitionMoments(loads, transition, P, { 0.0, -50.0 }, 0.0, 100.0);
         Assert::AreEqual(P * 30.0, Moment(loads, 3.0), Tolerance);
         Assert::AreEqual(P * 25.0, Moment(loads, 50.0), Tolerance);
         Assert::AreEqual(P * 30.0, Moment(loads, 97.0), Tolerance); // the moment at the end brings it back to zero
      }

      TEST_METHOD(LateralMomentHasTheOppositeSign)
      {
         const SectionTransition transition{ 6.0, { 0.0, -20.0 }, { 1.0, -20.0 } };
         std::vector<EquivPretensionLoad> loads;
         AddTransitionMoments(loads, transition, 10.0, { 3.0, -50.0 }, 0.0, 100.0);
         Assert::AreEqual(30.0, loads[0].My, Tolerance);
         Assert::AreEqual(-20.0, loads[1].My, Tolerance);
      }

      TEST_METHOD(ChangeIsBetweenTheLocations)
      {
         const auto transitions = EndBlocks();
         Assert::AreEqual(-5.0, GetEccentricityChange(transitions, 0.0, 40.0), Tolerance);
         Assert::AreEqual(5.0, GetEccentricityChange(transitions, 60.0, 100.0), Tolerance);
         Assert::AreEqual(0.0, GetEccentricityChange(transitions, 0.0, 100.0), Tolerance);
         Assert::AreEqual(0.0, GetEccentricityChange(transitions, 6.0, 94.0), Tolerance); // not the ones at the locations
         Assert::AreEqual(0.0, GetEccentricityChange({}, 0.0, 100.0), Tolerance);
      }

      TEST_METHOD(FindsTheTransitionAtALocation)
      {
         const auto transitions = EndBlocks();
         Assert::IsTrue(FindTransition(transitions, 94.0) == &transitions[1]);
         Assert::IsNull(FindTransition(transitions, 50.0));
      }
   };
}
