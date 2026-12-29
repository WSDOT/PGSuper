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

#include "stdafx.h"
#include "HarpedStrandOffsetCalculator.h"
#include <PsgLib/GirderLibraryEntry.h>
#include <GenericBridgeModel/GirderSection.h>
#include <GeomModel/ShapeProperties.h>
#include <System/Checks.h>
#include <algorithm>

namespace Native = WBFL::GenericBridge; // the classes of the COM library have the same names

namespace
{
   Native::StrandFill GetFill(const GirderLibraryEntry& girderEntry, bool isEnd, const Native::StrandFill& endFill)
   {
      return isEnd || !girderEntry.OddNumberOfHarpedStrands() ? endFill : Native::CreateHarpingPointFill(endFill, !girderEntry.IsDifferentHarpedGridAtEndsUsed());
   }

   Float64 RemoveNoise(Float64 value)
   {
      return IsZero(value) ? 0.0 : value;
   }
}

CHarpedStrandOffsetCalculator::CHarpedStrandOffsetCalculator(const GirderLibraryEntry& girderEntry, pgsTypes::AdjustableStrandType type, const Native::StrandGrid& grid, bool isEnd, Float64 Hg, const Native::StrandFill& endFill) :
   m_GirderEntry(girderEntry), m_Limits(CStrandModelBuilder::GetAdjustmentLimits(girderEntry, type, isEnd, Hg)), m_IsEnd(isEnd), m_Hg(Hg),
   m_Strands(grid, GetFill(girderEntry, isEnd, endFill))
{
}

CHarpedStrandOffsetCalculator::Range CHarpedStrandOffsetCalculator::GetRange() const
{
   const auto range = Native::HarpedStrandMover::GetAdjustmentRange(m_Strands, m_Limits);
   return range ? Range{ RemoveNoise(range->Bottom), RemoveNoise(range->Top) } : Range{ 0.0, 0.0 };
}

Float64 CHarpedStrandOffsetCalculator::GetAbsoluteOffset(HarpedStrandOffsetType measurementType, Float64 offset) const
{
   if (m_Strands.GetStrandCount() == 0) return 0.0;

   // elevations are measured up from the top of the girder
   const auto box = m_Strands.GetBoundingBox();
   const auto get_absolute_offset = [&]
   {
      switch (measurementType)
      {
      case hsoLEGACY:
      {
         if (!m_IsEnd) return offset;
         // the highest strand is moved to the highest grid point and then down
         const auto& points = m_Strands.GetGrid().GetPoints();
         const Float64 top = std::max_element(points.begin(), points.end(), [](const auto& a, const auto& b) { return a.Y() < b.Y(); })->Y();
         return top - box.Top() - offset;
      }
      case hsoCGFROMTOP: return -m_Strands.GetCG().Y() - offset;
      case hsoCGFROMBOTTOM: return offset - (m_Hg + m_Strands.GetCG().Y());
      case hsoTOP2TOP: return -box.Top() - offset;
      case hsoTOP2BOTTOM: return offset - (m_Hg + box.Top());
      case hsoBOTTOM2BOTTOM: return offset - (m_Hg + box.Bottom());
      default:
      {
         PRECONDITIONX(measurementType == hsoECCENTRICITY, _T("unknown type of harped strand offset"));
         const auto section = m_GirderEntry.GetBeamFactory()->CreateGirderSection(nullptr, m_GirderEntry.GetDimensions(), -1, -1);
         return section->GetShape().GetProperties().GetYbottom() - (m_Hg + m_Strands.GetCG().Y()) - offset;
      }
      }
   };
   const Float64 absoluteOffset = get_absolute_offset();
   return m_IsEnd ? absoluteOffset : RemoveNoise(absoluteOffset);
}
