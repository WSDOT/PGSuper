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

// Tests of the pattern that strands are added in (BridgeAgent\StrandFillPattern.h)

#include "stdafx.h"
#include "CppUnitTest.h"
#include <StrandFillPattern.h>
#include <PsgLib/StrandData.h>
#include <System/ExpectThrow.h>

using namespace Microsoft::VisualStudio::CppUnitTestFramework;
using WBFL::System::ExpectThrow;
using WBFL::System::XProgrammingError;

namespace BridgeAgentUnitTests
{
   TEST_CLASS(StrandFillPatternTests)
   {
      using Fill = CStrandFillPattern::StrandFill;

      // Two strands beside the center of the girder, one at the center, and two beside it
      static CStrandFillPattern Pattern() { return CStrandFillPattern({ 2, 1, 2 }); }

      // Harped strands where an odd number is possible
      static CStrandFillPattern OddPattern() { return CStrandFillPattern({ 2, 2 }, true); }

   public:
      TEST_METHOD(FillsThatFitExactly)
      {
         Assert::IsTrue(Pattern().GetMaxStrandCount() == 5);
         Assert::IsTrue(Pattern().FindFill(0) == Fill{ 0, 0, 0 });
         Assert::IsTrue(Pattern().FindFill(2) == Fill{ 2, 0, 0 });
         Assert::IsTrue(Pattern().FindFill(3) == Fill{ 2, 1, 0 });
         Assert::IsTrue(Pattern().FindFill(5) == Fill{ 2, 1, 2 });
         Assert::IsFalse(Pattern().FindFill(1).has_value());
         Assert::IsFalse(Pattern().FindFill(4).has_value());
         Assert::IsFalse(Pattern().FindFill(6).has_value());
      }

      TEST_METHOD(FillsThatDoNotFitHaveOneMore)
      {
         Assert::IsTrue(Pattern().CreateFill(1) == Fill{ 2, 0, 0 });
         Assert::IsTrue(Pattern().CreateFill(4) == Fill{ 2, 1, 2 });
         Assert::IsTrue(Pattern().CreateFill(9) == Fill{ 2, 1, 2 });
      }

      TEST_METHOD(OddNumberOfHarpedStrandsStartsWithOne)
      {
         Assert::IsTrue(OddPattern().FindFill(1) == Fill{ 1, 0 });
         Assert::IsTrue(OddPattern().FindFill(3) == Fill{ 1, 2 });
         Assert::IsTrue(OddPattern().FindFill(4) == Fill{ 2, 2 });
         Assert::IsFalse(OddPattern().FindFill(5).has_value());
      }

      TEST_METHOD(GridPointsSelectedDirectly)
      {
         CDirectStrandFillCollection direct;
         direct.AddFill({ 1, 2 }); // only one fits
         direct.AddFill({ 2, 1 });
         Assert::IsTrue(Pattern().CreateFill(direct) == Fill{ 0, 1, 1 });
         direct.AddFill({ 3, 2 });
         ExpectThrow<XProgrammingError>([&] { Pattern().CreateFill(direct); });
      }

      TEST_METHOD(GridPointOfAStrand)
      {
         const GridIndexType expected[]{ 0, 0, 1, 2, 2 };
         for (StrandIndexType i = 0; i < 5; i++) Assert::IsTrue(Pattern().GetGridIndex(i) == expected[i]);
         ExpectThrow<XProgrammingError>([] { Pattern().GetGridIndex(5); });
      }

      TEST_METHOD(StrandsOfAGridPoint)
      {
         Assert::IsTrue(Pattern().GetStrands(0) == std::pair<StrandIndexType, StrandIndexType>(0, 1));
         Assert::IsTrue(Pattern().GetStrands(1) == std::pair<StrandIndexType, StrandIndexType>(2, INVALID_INDEX));
         Assert::IsTrue(Pattern().GetStrands(2) == std::pair<StrandIndexType, StrandIndexType>(3, 4));
         ExpectThrow<XProgrammingError>([] { Pattern().GetStrands(3); });
      }

      TEST_METHOD(NextNumberOfStrands)
      {
         const StrandIndexType expected[]{ 2, 2, 3, 5, 5, INVALID_INDEX };
         for (StrandIndexType n = 0; n < 6; n++) Assert::IsTrue(Pattern().GetNext(n) == expected[n]);
         Assert::IsTrue(Pattern().GetNext(INVALID_INDEX) == INVALID_INDEX);
         Assert::IsTrue(OddPattern().GetNext(1) == 2);
         Assert::IsTrue(CStrandFillPattern({}, true).GetNext(0) == INVALID_INDEX);
      }

      TEST_METHOD(PreviousNumberOfStrands)
      {
         const StrandIndexType expected[]{ 0, 0, 2, 3, 3, 5 };
         for (StrandIndexType n = 1; n < 7; n++) Assert::IsTrue(Pattern().GetPrevious(n) == expected[n - 1]);
         Assert::IsTrue(OddPattern().GetPrevious(4) == 3);
         ExpectThrow<XProgrammingError>([] { Pattern().GetPrevious(0); });
         ExpectThrow<XProgrammingError>([] { Pattern().GetPrevious(INVALID_INDEX); });
      }

      TEST_METHOD(PatternOfStrandGrids)
      {
         using Grid = CSegmentStrandModel::StrandGrid;
         CSegmentStrandModel::Grids grids;
         grids.Straight.fill(Grid({ { 0.0, 1.0 }, { 2.0, 1.0 } }));
         grids.Temporary.fill(Grid({ { 3.0, 1.0 } }));
         // the first point is at the center at the ends, and beside it at the harping points
         grids.Harped.fill(Grid({ { 0.0, 1.0 }, { 0.0, 2.0 } }));
         grids.Harped[CSegmentStrandModel::Left] = Grid({ { 1.0, 1.0 }, { 0.0, 2.0 } });
         Assert::IsTrue(CStrandFillPattern::Create(grids, pgsTypes::Straight).GetMaxFill() == Fill{ 1, 2 });
         Assert::IsTrue(CStrandFillPattern::Create(grids, pgsTypes::Temporary).GetMaxFill() == Fill{ 2 });
         Assert::IsTrue(CStrandFillPattern::Create(grids, pgsTypes::Harped).GetMaxFill() == Fill{ 2, 1 });
         Assert::IsFalse(CStrandFillPattern::Create(grids, pgsTypes::Harped).FindFill(1).has_value());
         grids.CanHaveOddHarpedStrands = true;
         Assert::IsTrue(CStrandFillPattern::Create(grids, pgsTypes::Harped).FindFill(1) == Fill{ 1, 0 });
         ExpectThrow<XProgrammingError>([&] { CStrandFillPattern::Create(grids, pgsTypes::Permanent); });
      }
   };
}
