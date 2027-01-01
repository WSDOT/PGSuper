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

// Tests of the order of points of interest (BridgeAgent\\StrandPoiOrder.h)

#include "stdafx.h"
#include "CppUnitTest.h"
#include <StrandPoiOrder.h>

using namespace Microsoft::VisualStudio::CppUnitTestFramework;

namespace BridgeAgentUnitTests
{
   TEST_CLASS(StrandPoiOrderTests)
   {
      static constexpr AdjustableStrandOffsets None{};
      static constexpr AdjustableStrandOffsets All{ true, true, true };

   public:
      // UBeam_With_End_Blocks: debonding ends at the end block, and the library does not let harped strands be adjusted.
      // The camber used to depend on the order. It does not any more, see SectionTransitions.h.
      TEST_METHOD(DebondPointsAreFirstWithoutAdjustableOffsets)
      {
         for (const auto type : { pgsTypes::asHarped, pgsTypes::asStraight, pgsTypes::asStraightOrHarped })
         {
            Assert::IsFalse(AreStrandPointsOfInterestLast(pgsTypes::sdtTotal, type, None));
         }
      }

      TEST_METHOD(EitherHarpedOffsetPutsDebondPointsLast)
      {
         Assert::IsTrue(AreStrandPointsOfInterestLast(pgsTypes::sdtStraightHarped, pgsTypes::asHarped, { true, false, false }), L"ends");
         Assert::IsTrue(AreStrandPointsOfInterestLast(pgsTypes::sdtStraightHarped, pgsTypes::asHarped, { false, true, false }), L"harping points");
      }

      TEST_METHOD(OnlyTheOffsetsOfTheStrandTypeCount)
      {
         Assert::IsFalse(AreStrandPointsOfInterestLast(pgsTypes::sdtDirectSelection, pgsTypes::asHarped, { false, false, true }));
         Assert::IsFalse(AreStrandPointsOfInterestLast(pgsTypes::sdtDirectSelection, pgsTypes::asStraight, { true, true, false }));
         Assert::IsTrue(AreStrandPointsOfInterestLast(pgsTypes::sdtDirectSelection, pgsTypes::asStraight, { false, false, true }));
      }

      TEST_METHOD(StrandsEnteredDirectlyHaveNoOffsets)
      {
         Assert::IsFalse(AreStrandPointsOfInterestLast(pgsTypes::sdtDirectRowInput, pgsTypes::asHarped, All), L"rows");
         Assert::IsFalse(AreStrandPointsOfInterestLast(pgsTypes::sdtDirectStrandInput, pgsTypes::asHarped, All), L"strands");
      }
   };
}
