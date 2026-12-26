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

// Tests of the moment rating factor (PgsExt\MomentRatingFactor.h)

#include <windows.h>
#include "CppUnitTest.h"
#include <PgsExt\MomentRatingFactor.h>

using namespace Microsoft::VisualStudio::CppUnitTestFramework;
using PGS::ComputeMomentRatingFactor;

namespace PGSuperUnitTests
{
   TEST_CLASS(MomentRatingFactorTests)
   {
      // Every case is tested for positive and for negative moment, which mirrors the moments
      static void Check(double expected, double C, double D, double L)
      {
         Assert::AreEqual(expected, ComputeMomentRatingFactor(true, C, D, L), 1e-9, L"positive moment");
         Assert::AreEqual(expected, ComputeMomentRatingFactor(false, -C, -D, -L), 1e-9, L"negative moment");
      }

   public:
      TEST_METHOD(OrdinarySection)
      {
         Check(2.0, 1000.0, 400.0, 300.0);
         Check(3.0, 1000.0, -200.0, 400.0); // the dead load offsets the live load
      }

      TEST_METHOD(DeadLoadExceedsCapacity)
      {
         Check(0.0, 1000.0, 1200.0, 300.0);
         Check(0.0, 1000.0, 1200.0, 0.0); // overloaded without a live load
         Check(0.0, 0.0, 1200.0, 300.0);
         Check(0.0, 0.0, 1200.0, 0.0);
         Check(0.0, 1000.0, 1200.0, -300.0);
      }

      TEST_METHOD(NoLiveLoadEffect)
      {
         Check(DBL_MAX, 1000.0, 400.0, 0.0);
         Check(DBL_MAX, 1000.0, 400.0, -300.0); // opposite to the direction that is rated
         Check(DBL_MAX, 1000.0, 1000.0, 0.0);
      }

      TEST_METHOD(NoCapacityAndNoDemand)
      {
         Check(DBL_MAX, 0.0, 0.0, 0.0);
         Check(DBL_MAX, 0.0, 6.0e-6, 0.0); // round off
         Check(DBL_MAX, 0.0, -6.0e-6, 1.0e-6);
         Check(DBL_MAX, -0.0, 0.0, 0.0);
      }

      TEST_METHOD(NoCapacityAndDeadLoadOffsetsLiveLoad)
      {
         // positive moment at an interior pier
         Check(2.0, 0.0, -1000.0, 500.0);
         Check(0.5, -0.0, -250.0, 500.0);
         Check(DBL_MAX, 0.0, -1000.0, 0.0);
      }

      TEST_METHOD(NoCapacityForLiveLoad)
      {
         Check(0.0, 0.0, 0.0, 500.0);
         Check(0.0, 0.0, 6.0e-6, 500.0);
         Check(0.0, 0.0, -6.0e-6, 500.0);
         Check(0.0, 1000.0, 1000.0, 500.0);
      }
   };
}
