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

#pragma once

#include <Reporter\FormattedLengthUnitValue.h>
#include <Units\IndirectMeasure.h>

#include <functional>
#include <string>

/// Rounding and text of the dimensions in the WSDOT girder schedule.
///
/// The girder schedule report and its export to Excel must always agree, so both get their dimensions from this class.
/// Dimensions are rounded to 1/8", up or to the nearest, and stirrup spacings to the nearest 1/4". Slab offsets, "A", are rounded as defined in the project criteria library.
/// In SI units, dimensions aren't rounded here.
class CGirderScheduleDimensions
{
public:
   enum class Dimension
   {
      GirderHeight,         ///< H
      GirderWidth,          ///< W of slab beams
      TopFlangeWidth,       ///< W of deck bulb tees
      TopFlangeThickness,
      VoidDiameter,
      PlanLength,
      BearingDistance,      ///< P1 and P2
      StrandLocation,       ///< E, FCL and Fo
      DebondLength,
      SlabOffset,           ///< "A"
      Camber,               ///< C, D, precamber and the vertical deflection at shipping
      StirrupSpacing,
      StirrupZoneLength,
      StirrupHeight,        ///< H1
      LiftingLoopLocation,
      ShippingSupport,      ///< L1 and L2
      WheelSpacing          ///< Wcc
   };

   /// @param bUSUnits true if the display units are US units
   /// @param componentDim display units of component dimensions
   /// @param spanLength display units of lengths
   /// @param roundSlabOffset rounds a slab offset as defined in the project criteria
   /// @param slabOffsetTolerance the project criteria round the slab offset to a multiple of this value, 0 if they don't round
   CGirderScheduleDimensions(bool bUSUnits, const WBFL::Units::LengthData& componentDim, const WBFL::Units::LengthData& spanLength,
      std::function<Float64(Float64)> roundSlabOffset, Float64 slabOffsetTolerance);

   /// The dimension for a report
   WBFL::Reporter::FormattedLengthUnitValue GetReportContent(Dimension dimension, Float64 value) const;

   /// The dimension in plain text, such as 5'-10 1/8". For US units only.
   std::_tstring GetText(Dimension dimension, Float64 value) const;

   /// H1 = Hg + "A" + 3", with the slab offset as it is given in the schedule
   Float64 GetStirrupHeight(Float64 Hg, Float64 slabOffset) const;

private:
   Float64 RoundSlabOffset(Float64 slabOffset) const;
   Uint16 GetSlabOffsetDenominator() const;

   bool m_bUSUnits;
   const WBFL::Units::LengthData& m_ComponentDim;
   const WBFL::Units::LengthData& m_SpanLength;
   std::function<Float64(Float64)> m_RoundSlabOffset;
   Float64 m_SlabOffsetTolerance;
};
