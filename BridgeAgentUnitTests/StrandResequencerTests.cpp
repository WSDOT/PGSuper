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

// Tests of the order of the strands when straight strands are raised (EngAgent\\StrandResequencer.h)

#include "stdafx.h"
#include "CppUnitTest.h"
#include <../EngAgent/StrandResequencer.h>

using namespace Microsoft::VisualStudio::CppUnitTestFramework;

namespace BridgeAgentUnitTests
{
   TEST_CLASS(StrandResequencerTests)
   {
      // A pair of straight strands, one at the center, another pair, and a pair of adjustable strands
      static void SetStrands(GirderLibraryEntry& girder)
      {
         girder.AddStraightStrandCoordinates(0.1, 0.1, 0.1, 0.1, false);
         girder.AddStraightStrandCoordinates(0.0, 0.1, 0.0, 0.1, false);
         girder.AddStraightStrandCoordinates(0.2, 0.1, 0.2, 0.1, false);
         girder.AddHarpedStrandCoordinates(0.1, 1.0, 0.1, 1.0, 0.1, 1.0);
         girder.AddStrandToPermStrandGrid(GirderLibraryEntry::stStraight, 0);
         girder.AddStrandToPermStrandGrid(GirderLibraryEntry::stStraight, 1);
         girder.AddStrandToPermStrandGrid(GirderLibraryEntry::stAdjustable, 0);
         girder.AddStrandToPermStrandGrid(GirderLibraryEntry::stStraight, 2);
      }

   public:
      // The fill has one item for every grid point. It had one for every strand, and the bridge model refuses strands without a grid point.
      TEST_METHOD(FillHasOneItemForEveryGridPoint)
      {
         GirderLibraryEntry girder;
         SetStrands(girder);
         const pgsStrandResequencer sequence(&girder);
         Assert::IsTrue(sequence.CreateStrandFill(GirderLibraryEntry::stStraight, 0) == ConfigStrandFillVector{ 0, 0, 0 });
         Assert::IsTrue(sequence.CreateStrandFill(GirderLibraryEntry::stStraight, 3) == ConfigStrandFillVector{ 2, 1, 0 });
         Assert::IsTrue(sequence.CreateStrandFill(GirderLibraryEntry::stStraight, 5) == ConfigStrandFillVector{ 2, 1, 2 });
         Assert::IsTrue(sequence.CreateStrandFill(GirderLibraryEntry::stAdjustable, 2) == ConfigStrandFillVector{ 2 });
      }

      TEST_METHOD(MovedStrandIsFilledFirst)
      {
         GirderLibraryEntry girder;
         SetStrands(girder);
         pgsStrandResequencer sequence(&girder);
         sequence.MovePermLibraryIndexToNewLocation(3, 0);
         Assert::IsTrue(sequence.CreateStrandFill(GirderLibraryEntry::stStraight, 2) == ConfigStrandFillVector{ 0, 0, 2 });
         Assert::IsTrue(sequence.GetNextNumPermanentStrands(0) == 2);
      }
   };
}
