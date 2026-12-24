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

#include "StdAfx.h"
#include "GirderScheduleDimensions.h"
#include <Units\Convert.h>
#include <MathEx.h>

using namespace WBFL::Reporter;

static constexpr Uint16 QUARTERS = 4;
static constexpr Uint16 EIGHTHS = 8;

CGirderScheduleDimensions::CGirderScheduleDimensions(bool bUSUnits, const WBFL::Units::LengthData& componentDim, const WBFL::Units::LengthData& spanLength,
   std::function<Float64(Float64)> roundSlabOffset, Float64 slabOffsetTolerance) :
   m_bUSUnits(bUSUnits), m_ComponentDim(componentDim), m_SpanLength(spanLength), m_RoundSlabOffset(std::move(roundSlabOffset)), m_SlabOffsetTolerance(slabOffsetTolerance)
{
}

FormattedLengthUnitValue CGirderScheduleDimensions::GetReportContent(Dimension dimension, Float64 value) const
{
   const WBFL::Units::LengthData* pUnit = &m_ComponentDim;
   auto rounding = FormattedLengthUnitValue::RoundUp;
   Uint16 denominator = EIGHTHS;

   switch (dimension)
   {
   case Dimension::TopFlangeWidth:
   case Dimension::PlanLength:
   case Dimension::DebondLength:
   case Dimension::StirrupZoneLength:
   case Dimension::LiftingLoopLocation:
   case Dimension::ShippingSupport:
      pUnit = &m_SpanLength;
      rounding = FormattedLengthUnitValue::RoundOff;
      break;

   case Dimension::TopFlangeThickness:
   case Dimension::VoidDiameter:
      rounding = FormattedLengthUnitValue::RoundOff;
      break;

   case Dimension::StirrupSpacing:
      rounding = FormattedLengthUnitValue::RoundOff;
      denominator = QUARTERS;
      break;

   case Dimension::SlabOffset:
      // rounded by the project criteria
      value = RoundSlabOffset(value);
      rounding = FormattedLengthUnitValue::RoundOff;
      denominator = GetSlabOffsetDenominator();
      break;

   default:
      break;
   }

   FormattedLengthUnitValue content(&pUnit->UnitOfMeasure, pUnit->Tol, true, m_bUSUnits, denominator, true, rounding);
   content.SetFormat(pUnit->Format);
   content.SetWidth(pUnit->Width);
   content.SetPrecision(pUnit->Precision);
   content.SetValue(value);
   return content;
}

std::_tstring CGirderScheduleDimensions::GetText(Dimension dimension, Float64 value) const
{
   PRECONDITION(m_bUSUnits);

   // reports have marks around the parts of a fraction: 2^1_/_4^"
   auto text = GetReportContent(dimension, value).AsString();
   if (auto start = text.find(_T('^')); start != std::_tstring::npos)
   {
      text.erase(text.rfind(_T('^')), 1);
      text.replace(text.find(_T("_/_")), 3, _T("/"));
      const bool bWholeInches = 0 < start && _istdigit(text[start - 1]);
      text.replace(start, 1, bWholeInches ? _T(" ") : _T("0 "));
   }
   return text;
}

Float64 CGirderScheduleDimensions::GetStirrupHeight(Float64 Hg, Float64 slabOffset) const
{
   return Hg + RoundSlabOffset(slabOffset) + WBFL::Units::ConvertToSysUnits(3.0, WBFL::Units::Measure::Inch);
}

Float64 CGirderScheduleDimensions::RoundSlabOffset(Float64 slabOffset) const
{
   return m_bUSUnits ? m_RoundSlabOffset(slabOffset) : slabOffset;
}

Uint16 CGirderScheduleDimensions::GetSlabOffsetDenominator() const
{
   // eighths, or finer if the project criteria round to a smaller fraction
   const Float64 tolerance = WBFL::Units::ConvertFromSysUnits(m_SlabOffsetTolerance, WBFL::Units::Measure::Inch);
   for (Uint16 denominator = EIGHTHS; denominator <= 64; denominator *= 2)
   {
      if (const Float64 n = tolerance * denominator; IsEqual(n, std::round(n), 1.0e-6))
         return denominator;
   }
   return 64;
}
