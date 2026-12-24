///////////////////////////////////////////////////////////////////////
// PGSuper - Prestressed Girder SUPERstructure Design and Analysis
// Copyright (C) 1999-2026  Washington State Department of Transportation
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

// Tests of the rounding and text of the dimensions in the WSDOT girder schedule (WSDOTAgent\GirderScheduleDimensions.h),
// which are used by both the girder schedule report and its export to Excel.

#include "..\WSDOTAgent\StdAfx.h"
#include "CppUnitTest.h"
#include "..\WSDOTAgent\GirderScheduleDimensions.h"

#include <Units\Convert.h>
#include <Units\Measure.h>
#include <MathEx.h>

using namespace Microsoft::VisualStudio::CppUnitTestFramework;
using WBFL::Units::Measure;
using Dimension = CGirderScheduleDimensions::Dimension;

namespace PGSuperUnitTests
{
   TEST_CLASS(GirderScheduleDimensionsTests)
   {
      static Float64 Inch(Float64 value) { return WBFL::Units::ConvertToSysUnits(value, Measure::Inch); }

      /// Slab offsets are rounded to the nearest multiple of a tolerance (inch), or up. 0 for no rounding.
      static CGirderScheduleDimensions Create(bool bUSUnits, Float64 slabOffsetTolerance = 0.25, bool bRoundUp = false)
      {
         static const WBFL::Units::LengthData inch(Measure::Inch, 0.001, 8, 3, WBFL::System::NumericFormatTool::Format::Fixed);
         static const WBFL::Units::LengthData feet(Measure::Feet, 0.001, 8, 3, WBFL::System::NumericFormatTool::Format::Fixed);
         static const WBFL::Units::LengthData millimeter(Measure::Millimeter, 0.001, 8, 1, WBFL::System::NumericFormatTool::Format::Fixed);
         static const WBFL::Units::LengthData meter(Measure::Meter, 0.001, 8, 3, WBFL::System::NumericFormatTool::Format::Fixed);

         const Float64 tolerance = Inch(slabOffsetTolerance);
         auto round = [tolerance, bRoundUp](Float64 slabOffset)
         {
            if (tolerance == 0) return slabOffset;
            return bRoundUp ? CeilOff(slabOffset - 1.0e-5, tolerance) : RoundOff(slabOffset + 1.0e-5, tolerance);
         };
         return CGirderScheduleDimensions(bUSUnits, bUSUnits ? inch : millimeter, bUSUnits ? feet : meter, round, tolerance);
      }

      static void Check(LPCTSTR expected, const CGirderScheduleDimensions& dimensions, Dimension dimension, Float64 inches)
      {
         Assert::AreEqual(expected, dimensions.GetText(dimension, Inch(inches)).c_str());
      }

   public:
      TEST_METHOD(RoundedUp)
      {
         auto dimensions = Create(true);
         for (auto dimension : { Dimension::GirderHeight, Dimension::GirderWidth, Dimension::BearingDistance, Dimension::StrandLocation,
            Dimension::Camber, Dimension::StirrupHeight, Dimension::WheelSpacing })
         {
            Check(_T("5'-10 1/8\""), dimensions, dimension, 70.01);
            Check(_T("5'-10\""), dimensions, dimension, 70.0);
            Check(_T("3 3/8\""), dimensions, dimension, 3.3);
         }
      }

      TEST_METHOD(RoundedToNearest)
      {
         auto dimensions = Create(true);
         for (auto dimension : { Dimension::TopFlangeWidth, Dimension::TopFlangeThickness, Dimension::VoidDiameter, Dimension::PlanLength,
            Dimension::DebondLength, Dimension::StirrupZoneLength, Dimension::LiftingLoopLocation, Dimension::ShippingSupport })
         {
            Check(_T("5'-10\""), dimensions, dimension, 70.01);
            Check(_T("5'-10 1/8\""), dimensions, dimension, 70.1);
            Check(_T("3 1/4\""), dimensions, dimension, 3.3);
         }
      }

      TEST_METHOD(StirrupSpacing)
      {
         // to the nearest 1/4"
         auto dimensions = Create(true);
         Check(_T("3 1/2\""), dimensions, Dimension::StirrupSpacing, 3.5);
         Check(_T("3 1/2\""), dimensions, Dimension::StirrupSpacing, 3.6);
         Check(_T("3 3/4\""), dimensions, Dimension::StirrupSpacing, 3.65);
         Check(_T("1'-6\""), dimensions, Dimension::StirrupSpacing, 18.0);
      }

      TEST_METHOD(SlabOffsets)
      {
         Check(_T("8 1/4\""), Create(true), Dimension::SlabOffset, 8.3);
         Check(_T("8 1/2\""), Create(true, 0.25, true), Dimension::SlabOffset, 8.3);
         Check(_T("8\""), Create(true, 1.0), Dimension::SlabOffset, 8.3);

         // finer than 1/8"
         Check(_T("8 5/16\""), Create(true, 1.0 / 16), Dimension::SlabOffset, 8.3);
         Check(_T("8 5/16\""), Create(true, 1.0 / 32), Dimension::SlabOffset, 8.3);

         // not a fraction of an inch: as close as possible
         Check(_T("8 19/64\""), Create(true, 0.1), Dimension::SlabOffset, 8.3);

         // the project criteria don't round
         Check(_T("8 1/4\""), Create(true, 0.0), Dimension::SlabOffset, 8.3);
      }

      TEST_METHOD(StirrupHeight)
      {
         // H1 agrees with the slab offset in the schedule: 8 1/4" + 58" + 3"
         auto dimensions = Create(true);
         Assert::AreEqual(_T("5'-9 1/4\""), dimensions.GetText(Dimension::StirrupHeight, dimensions.GetStirrupHeight(Inch(58), Inch(8.3))).c_str());

         // SI: not rounded
         Assert::AreEqual(Inch(58 + 8.3 + 3), Create(false).GetStirrupHeight(Inch(58), Inch(8.3)), 1e-9);
      }

      TEST_METHOD(Text)
      {
         auto dimensions = Create(true);
         Check(_T("0\""), dimensions, Dimension::Camber, 0.0);
         Check(_T("0 1/4\""), dimensions, Dimension::Camber, 0.25);
         Check(_T("-0 1/4\""), dimensions, Dimension::Camber, -0.25);
         Check(_T("-2 1/2\""), dimensions, Dimension::Camber, -2.5);
         Check(_T("1'-0 1/4\""), dimensions, Dimension::Camber, 12.25);
         Check(_T("100'-0\""), dimensions, Dimension::PlanLength, 1200.0);
      }

      TEST_METHOD(ReportContent)
      {
         // the report has the same value, with marks for the parts of a fraction
         Assert::AreEqual(_T("5'-10^1_/_8^\""), Create(true).GetReportContent(Dimension::GirderHeight, Inch(70.01)).AsString().c_str());

         // SI
         auto si = Create(false);
         Assert::AreEqual(_T("   210.8 mm"), si.GetReportContent(Dimension::SlabOffset, 0.21082).AsString().c_str());
         Assert::AreEqual(_T("  30.480 m"), si.GetReportContent(Dimension::PlanLength, 30.48).AsString().c_str());
      }
   };
}
