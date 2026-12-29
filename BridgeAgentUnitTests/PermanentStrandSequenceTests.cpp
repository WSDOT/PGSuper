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

// Tests of the numbers of permanent strands that a girder can have (BridgeAgent\PermanentStrandSequence.h)

#include "stdafx.h"
#include "CppUnitTest.h"
#include <PermanentStrandSequence.h>
#include <PsgLib/GirderLibraryEntry.h>

using namespace Microsoft::VisualStudio::CppUnitTestFramework;

namespace BridgeAgentUnitTests
{
   TEST_CLASS(PermanentStrandSequenceTests)
   {
      // One straight strand in the center, a pair of harped strands and a pair of straight strands
      static CPermanentStrandSequence Sequence(bool oddHarped)
      {
         GirderLibraryEntry entry;
         entry.EnableOddNumberOfHarpedStrands(oddHarped);
         entry.AddStraightStrandCoordinates(0.0, 0.1, 0.0, 0.1, true);
         entry.AddStraightStrandCoordinates(0.1, 0.1, 0.1, 0.1, true);
         entry.AddHarpedStrandCoordinates(0.05, 0.5, 0.05, 0.2, 0.05, 0.5);
         entry.AddStrandToPermStrandGrid(GirderLibraryEntry::stStraight, 0);
         entry.AddStrandToPermStrandGrid(GirderLibraryEntry::stAdjustable, 0);
         entry.AddStrandToPermStrandGrid(GirderLibraryEntry::stStraight, 1);
         return CPermanentStrandSequence(entry);
      }

   public:
      TEST_METHOD(PairsAreAddedTogether)
      {
         const auto sequence = Sequence(false);
         Assert::IsTrue(sequence.GetMaxStrandCount() == 5);
         Assert::IsTrue(sequence.GetNext(INVALID_INDEX) == 0);
         Assert::IsTrue(sequence.GetNext(0) == 1);
         Assert::IsTrue(sequence.GetNext(1) == 3);
         Assert::IsTrue(sequence.GetNext(3) == 5);
         Assert::IsTrue(sequence.GetNext(5) == INVALID_INDEX);
      }

      TEST_METHOD(PairsAreRemovedTogether)
      {
         const auto sequence = Sequence(false);
         Assert::IsTrue(sequence.GetPrevious(9) == 5);
         Assert::IsTrue(sequence.GetPrevious(5) == 3);
         Assert::IsTrue(sequence.GetPrevious(4) == 3); // not possible itself
         Assert::IsTrue(sequence.GetPrevious(1) == 0);
         Assert::IsTrue(sequence.GetPrevious(0) == INVALID_INDEX);
      }

      TEST_METHOD(OddNumberOfHarpedStrands)
      {
         const auto sequence = Sequence(true);
         Assert::IsTrue(sequence.GetNext(1) == 2);
         Assert::IsTrue(sequence.GetNext(3) == 5); // straight strands are still pairs
         Assert::IsTrue(sequence.GetPrevious(3) == 2);
      }

      TEST_METHOD(GirderWithoutStrands)
      {
         const CPermanentStrandSequence sequence{ GirderLibraryEntry() };
         Assert::IsTrue(sequence.GetMaxStrandCount() == 0);
         Assert::IsTrue(sequence.GetNext(0) == INVALID_INDEX);
      }
   };
}
