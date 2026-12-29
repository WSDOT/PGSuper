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

// Tests of the vertical adjustment of harped strands (BridgeAgent\HarpedStrandOffsetCalculator.h)

#include "stdafx.h"
#include "CppUnitTest.h"
#include <HarpedStrandOffsetCalculator.h>
#include <PsgLib/GirderLibraryEntry.h>
#include <GenericBridgeModel/GirderSection.h>
#include <GeomModel/ShapeProperties.h>

using namespace Microsoft::VisualStudio::CppUnitTestFramework;

namespace BridgeAgentUnitTests
{
   // The girder is 4 deep. The strand grid has a pair of strands 1 and a pair 2 below the top.
   TEST_CLASS(HarpedStrandOffsetCalculatorTests)
   {
      using StrandGrid = WBFL::GenericBridge::StrandGrid;
      using StrandFill = WBFL::GenericBridge::StrandFill;

      static GirderLibraryEntry Girder()
      {
         GirderLibraryEntry entry;
         entry.EnableOddNumberOfHarpedStrands(false);
         entry.SetEndAdjustmentLimits(pgsTypes::TopFace, 0.5, pgsTypes::BottomFace, 0.5);
         entry.SetHPAdjustmentLimits(pgsTypes::TopFace, 0.75, pgsTypes::BottomFace, 0.25);
         entry.SetStraightAdjustmentLimits(pgsTypes::TopFace, 0.9, pgsTypes::BottomFace, 0.1);
         return entry;
      }

      static CHarpedStrandOffsetCalculator Calculator(const GirderLibraryEntry& girder, bool isEnd, const StrandFill& fill = { 2, 2 }, pgsTypes::AdjustableStrandType type = pgsTypes::asHarped)
      {
         return CHarpedStrandOffsetCalculator(girder, type, StrandGrid({ { 0.1, -1.0 }, { 0.1, -2.0 } }), isEnd, 4.0, fill);
      }

      static void CheckRange(Float64 bottom, Float64 top, const CHarpedStrandOffsetCalculator& calculator)
      {
         const auto range = calculator.GetRange();
         Assert::AreEqual(bottom, range.Bottom, 1.0e-9);
         Assert::AreEqual(top, range.Top, 1.0e-9);
      }

   public:
      TEST_METHOD(RangeComesFromTheLimitsOfTheLibrary)
      {
         const auto girder = Girder();
         CheckRange(-1.5, 0.5, Calculator(girder, true));
         CheckRange(-1.75, 0.25, Calculator(girder, false));
         CheckRange(-1.9, 0.1, Calculator(girder, true, { 2, 2 }, pgsTypes::asStraight));
         CheckRange(-1.5, 1.5, Calculator(girder, true, { 0, 2 })); // only the lower pair
      }

      TEST_METHOD(MeasurementsFromTheTopAndTheBottom)
      {
         const auto girder = Girder();
         for (const bool isEnd : { true, false })
         {
            const auto calculator = Calculator(girder, isEnd);
            Assert::AreEqual(0.50, calculator.GetAbsoluteOffset(hsoCGFROMTOP, 1.0), 1.0e-9);
            Assert::AreEqual(0.50, calculator.GetAbsoluteOffset(hsoCGFROMBOTTOM, 3.0), 1.0e-9);
            Assert::AreEqual(0.75, calculator.GetAbsoluteOffset(hsoTOP2TOP, 0.25), 1.0e-9);
            Assert::AreEqual(0.50, calculator.GetAbsoluteOffset(hsoTOP2BOTTOM, 3.5), 1.0e-9);
            Assert::AreEqual(0.25, calculator.GetAbsoluteOffset(hsoBOTTOM2BOTTOM, 2.25), 1.0e-9);
         }
      }

      TEST_METHOD(OldMeasurementStartsAtTheHighestGridPointAtTheEnds)
      {
         const auto girder = Girder();
         Assert::AreEqual(0.75, Calculator(girder, true, { 0, 2 }).GetAbsoluteOffset(hsoLEGACY, 0.25), 1.0e-9);
         Assert::AreEqual(0.25, Calculator(girder, false, { 0, 2 }).GetAbsoluteOffset(hsoLEGACY, 0.25), 1.0e-9);
      }

      TEST_METHOD(EccentricityIsMeasuredFromTheCentroidOfTheGirder)
      {
         const auto girder = Girder();
         const auto shape = girder.GetBeamFactory()->CreateGirderSection(nullptr, girder.GetDimensions(), -1, -1);
         const Float64 Yb = shape->GetShape().GetProperties().GetYbottom();
         // the strands are at 2.5 from the bottom, and 0.1 below the centroid when they are adjusted
         Assert::AreEqual(Yb - 0.1 - 2.5, Calculator(girder, true).GetAbsoluteOffset(hsoECCENTRICITY, 0.1), 1.0e-9);
      }

      TEST_METHOD(NothingToAdjustWithoutStrands)
      {
         const auto girder = Girder();
         const auto calculator = Calculator(girder, true, { 0, 0 });
         CheckRange(0.0, 0.0, calculator);
         Assert::AreEqual(0.0, calculator.GetAbsoluteOffset(hsoCGFROMTOP, 1.0));
      }
   };
}
