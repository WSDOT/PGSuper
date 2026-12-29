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

// Tests of the strands of a segment (BridgeAgent\SegmentStrandModel.h)

#include "stdafx.h"
#include "CppUnitTest.h"
#include <SegmentStrandModel.h>
#include <ThreeGirderBridge.h>
#include <System/ExpectThrow.h>

using namespace Microsoft::VisualStudio::CppUnitTestFramework;
using namespace WBFL::GenericBridge;
namespace Fixture = GenericBridgeModelUnitTests::ThreeGirderBridge;

namespace BridgeAgentUnitTests
{
   TEST_CLASS(SegmentStrandModelTests)
   {
      using Model = CSegmentStrandModel;

      static Model::Grids Grids()
      {
         Model::Grids grids;
         grids.Straight.fill(StrandGrid({ { 0.0, 1.0 }, { 0.5, 1.0 } }));
         grids.Temporary.fill(StrandGrid({ { 0.5, 3.0 } }));
         grids.Harped.fill(StrandGrid({ { 0.1, 2.0 } }));
         grids.HarpingPoints = { 0.0, 20.0, 30.0, 50.0 };
         return grids;
      }

      static Model::Arrangement Arrangement(StrandIndexType nHarped)
      {
         Model::Arrangement arrangement;
         arrangement.Fill = { StrandFill{ 1, 2 }, StrandFill{ nHarped }, StrandFill{ 0 } };
         arrangement.HarpedOffset = { 1.0, 0.0, 0.0, 1.0 };
         return arrangement;
      }

      static std::unique_ptr<GirderSegment> Segment()
      {
         return std::make_unique<PrismaticSegment>(SegmentLayout{ 50.0, 0.0, 0.0 }, Fixture::OneFlange(), Fixture::Concrete());
      }

   public:
      TEST_METHOD(StrandsFollowTheArrangement)
      {
         const auto segment = Segment();
         Model model(*segment, Grids());
         Assert::IsTrue(model.GetStrands().GetStrandCount(StrandType::Straight) == 0);
         model.SetArrangement(Arrangement(2));
         Assert::IsTrue(model.GetStrands().GetStrandCount(StrandType::Straight) == 3);
         Assert::IsTrue(model.GetStrands().GetStrandCount(StrandType::Harped) == 2);
         Assert::IsTrue(model.GetStrands().GetStrandCount(StrandType::Temporary) == 0);
         Assert::IsTrue(model.GetArrangement().Fill[0] == StrandFill{ 1, 2 });
      }

      TEST_METHOD(OtherStrandsDoNotChangeTheSegment)
      {
         const auto segment = Segment();
         Model model(*segment, Grids());
         model.SetArrangement(Arrangement(2));
         Assert::IsTrue(model.CreateStrands(Arrangement(0)).GetStrandCount(StrandType::Harped) == 0);
         Assert::IsTrue(model.GetStrands().GetStrandCount(StrandType::Harped) == 2);
      }

      TEST_METHOD(HarpedStrandsAreMovedUpAtTheEnds)
      {
         const auto segment = Segment();
         const Model model(*segment, Grids());
         const auto arrangement = Arrangement(2);
         Assert::AreEqual(3.0, model.CreateFilledHarpedGrid(Model::Start, arrangement).GetStrands().front().Y(), 1e-12);
         Assert::AreEqual(2.0, model.CreateFilledHarpedGrid(Model::Left, arrangement).GetStrands().front().Y(), 1e-12);
      }

      TEST_METHOD(HarpedStrandsAreNotEndToEnd)
      {
         const auto segment = Segment();
         const Model model(*segment, Grids());
         WBFL::System::ExpectThrow<WBFL::System::XProgrammingError>([&] { model.CreateFilledGrid(StrandType::Harped, GirderEnd::Start, { 2 }); });
      }
   };
}
