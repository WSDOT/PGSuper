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

// Tests of the slope of harped strands (BridgeAgent\SegmentStrands.h)

#include "stdafx.h"
#include "CppUnitTest.h"
#include <SegmentStrands.h>
#include <ThreeGirderBridge.h>
#include "StrandFixture.h"

using namespace Microsoft::VisualStudio::CppUnitTestFramework;
using namespace WBFL::GenericBridge;
namespace Fixture = GenericBridgeModelUnitTests::ThreeGirderBridge;

namespace BridgeAgentUnitTests
{
   // The girder is 6 deep at its start and 4 at its end, 50 along. The harping points are at 20 and 30, where it is 5.2 and 4.8 deep.
   TEST_CLASS(SegmentStrandsTests)
   {
      static FlangedGirderSection Section(Float64 height)
      {
         auto beam = Fixture::OneFlange().GetBeam();
         beam.SetHeight(height);
         return FlangedGirderSection(beam);
      }

      static std::unique_ptr<GirderSegment> Segment()
      {
         return std::make_unique<TaperedSegment>(SegmentLayout{ 50.0, 0.0, 0.0 }, Section(6.0), Section(4.0), Fixture::Concrete());
      }

   public:
      // The strands go up 0.8 in 20, 0.4 in 10 and 0.8 in 20
      TEST_METHOD(StrandsAlongTheBottomOfAHaunchedSegmentHaveTheSlopeOfTheBottom)
      {
         const auto segment = Segment();
         const auto strands = CreateHarpedStrands(*segment, { -5.0, -4.2, -3.8, -3.0 }); // 1.0 from the bottom
         Assert::AreEqual(25.0, strands.GetAverageHarpedStrandSlope(10.0), 1.0e-6);
         Assert::AreEqual(25.0, strands.GetMaxHarpedStrandSlope(25.0), 1.0e-6); // between the harping points
         Assert::AreEqual(25.0, strands.GetMaxHarpedStrandSlope(40.0), 1.0e-6);
         Assert::IsFalse(strands.IsHarpedStrandDrapeUpsideDown());
      }

      TEST_METHOD(LevelStrandsOfAHaunchedSegmentHaveNoSlope)
      {
         const auto segment = Segment();
         const auto strands = CreateHarpedStrands(*segment, { -3.0, -3.0, -3.0, -3.0 });
         Assert::AreEqual(Float64_Max, strands.GetAverageHarpedStrandSlope(10.0));
         Assert::AreEqual(Float64_Max, strands.GetMaxHarpedStrandSlope(40.0));
         Assert::AreEqual(Float64_Max, strands.GetAverageHarpedStrandSlope(25.0)); // between the harping points
      }

      TEST_METHOD(DrapeIsUpsideDownIfTheStrandsAreHigherAtTheHarpingPoints)
      {
         const PrismaticSegment segment(SegmentLayout{ 50.0, 0.0, 0.0 }, Section(4.0), Fixture::Concrete());
         Assert::IsTrue(CreateHarpedStrands(segment, { -3.0, -1.0, -1.0, -3.0 }).IsHarpedStrandDrapeUpsideDown());
         Assert::IsFalse(CreateHarpedStrands(segment, { -1.0, -3.0, -3.0, -1.0 }).IsHarpedStrandDrapeUpsideDown());
         Assert::IsFalse(CreateHarpedStrands(segment, { -3.0, -3.0, -3.0, -3.0 }).IsHarpedStrandDrapeUpsideDown());
      }

      TEST_METHOD(SlopeInAPrismaticSegment)
      {
         const PrismaticSegment segment(SegmentLayout{ 50.0, 0.0, 0.0 }, Section(4.0), Fixture::Concrete());
         const auto strands = CreateHarpedStrands(segment, { -1.0, -3.0, -3.0, -1.0 });
         Assert::AreEqual(-10.0, strands.GetAverageHarpedStrandSlope(10.0), 1.0e-6);
         Assert::AreEqual(10.0, strands.GetMaxHarpedStrandSlope(40.0), 1.0e-6);
      }

      // The top goes up at the ends and the bottom is level. The girder is 50 deep and 52 at its ends, and 50.08 at the harping points.
      TEST_METHOD(ThickenedTopFlangeDoesNotChangeTheSlope)
      {
         WBFL::Geometry::BulbTee beam;
         beam.SetW1(2); beam.SetW2(2); beam.SetW3(5); beam.SetW4(2); beam.SetW5(10); beam.SetW6(20);
         beam.SetD1(5); beam.SetD2(2); beam.SetD3(2); beam.SetD4(6); beam.SetD5(3); beam.SetD6(2); beam.SetD7(30);
         beam.SetT1(6); beam.SetT2(6); beam.SetC1(0); beam.SetC2(10); beam.SetN1(0); beam.SetN2(0);
         const ThickenedFlangeSegment segment(SegmentLayout{ 50.0, 0.0, 0.0 }, BulbTeeSection(beam), Fixture::Concrete(), ThickenedFlangeSegment::Thickening::Ends, 2.0);
         Assert::AreEqual(52.0, segment.CreateGirderSection(0.0, SectionBias::Right)->GetShape().GetBoundingBox().Height(), 1.0e-6);

         const auto level = CreateHarpedStrands(segment, { -47.0, -45.08, -45.08, -47.0 }); // 5 from the bottom
         Assert::AreEqual(Float64_Max, level.GetAverageHarpedStrandSlope(10.0));
         Assert::AreEqual(Float64_Max, level.GetMaxHarpedStrandSlope(40.0));

         const auto harped = CreateHarpedStrands(segment, { -45.0, -45.08, -45.08, -45.0 }); // from 7 to 5 from the bottom
         Assert::AreEqual(-10.0, harped.GetAverageHarpedStrandSlope(10.0), 1.0e-6);
         Assert::AreEqual(10.0, harped.GetMaxHarpedStrandSlope(40.0), 1.0e-6);
      }

      TEST_METHOD(StrandsEnteredOneByOneHaveTheirActualSlope)
      {
         const auto segment = Segment();
         const auto inGrids = CreateHarpedStrands(*segment, { -5.0, -4.2, -3.8, -3.0 });
         const CSegmentStrands strands(*segment, inGrids.GetStrands(), { 0.0, 20.0, 30.0, 50.0 });
         Assert::AreEqual(25.0, strands.GetAverageHarpedStrandSlope(10.0), 1.0e-6);
      }
   };
}
