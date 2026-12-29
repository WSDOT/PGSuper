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
#include "StrandFillPattern.h"
#include <PsgLib/GirderLibraryEntry.h>
#include <PsgLib/StrandData.h>
#include <System/Checks.h>
#include <numeric>

CStrandFillPattern::CStrandFillPattern(StrandFill maxFill, bool canHaveSingleStrand) :
   m_MaxFill(std::move(maxFill)),
   m_MaxStrandCount(std::accumulate(m_MaxFill.begin(), m_MaxFill.end(), StrandIndexType(0))),
   m_CanHaveAnyNumber(canHaveSingleStrand && !m_MaxFill.empty() && m_MaxFill.front() == 2)
{
}

CStrandFillPattern CStrandFillPattern::Create(const GirderLibraryEntry& girderEntry, pgsTypes::StrandType type)
{
   const auto get_count = [](Float64 X) { return StrandIndexType(IsZero(X) ? 1 : 2); };
   StrandFill maxFill;
   if (type == pgsTypes::Harped)
   {
      // a grid point can be at the center of the girder in one of the grids and beside it in the other one
      const bool hasEndGrid = girderEntry.GetAdjustableStrandType() == pgsTypes::asHarped && girderEntry.IsDifferentHarpedGridAtEndsUsed();
      for (GridIndexType gridIdx = 0; gridIdx < girderEntry.GetNumHarpedStrandCoordinates(); gridIdx++)
      {
         Float64 Xstart, Ystart, Xhp, Yhp, Xend, Yend;
         girderEntry.GetHarpedStrandCoordinates(gridIdx, &Xstart, &Ystart, &Xhp, &Yhp, &Xend, &Yend);
         maxFill.push_back(Max(get_count(Xhp), get_count(hasEndGrid ? Xstart : Xhp)));
      }
      return CStrandFillPattern(std::move(maxFill), girderEntry.OddNumberOfHarpedStrands());
   }

   Float64 Xstart, Ystart, Xend, Yend;
   if (type == pgsTypes::Straight)
   {
      for (GridIndexType gridIdx = 0; gridIdx < girderEntry.GetNumStraightStrandCoordinates(); gridIdx++)
      {
         bool canDebond;
         girderEntry.GetStraightStrandCoordinates(gridIdx, &Xstart, &Ystart, &Xend, &Yend, &canDebond);
         maxFill.push_back(get_count(Xstart));
      }
   }
   else
   {
      PRECONDITIONX(type == pgsTypes::Temporary, _T("not a type of strand that has its own grid"));
      for (GridIndexType gridIdx = 0; gridIdx < girderEntry.GetNumTemporaryStrandCoordinates(); gridIdx++)
      {
         girderEntry.GetTemporaryStrandCoordinates(gridIdx, &Xstart, &Ystart, &Xend, &Yend);
         maxFill.push_back(get_count(Xstart));
      }
   }
   return CStrandFillPattern(std::move(maxFill));
}

CStrandFillPattern CStrandFillPattern::Create(const CSegmentStrandModel::Grids& grids, pgsTypes::StrandType type)
{
   PRECONDITIONX(type != pgsTypes::Permanent, _T("not a type of strand that has its own grid"));
   const bool isHarped = type == pgsTypes::Harped;
   const auto& grid = isHarped ? grids.Harped[CSegmentStrandModel::Start] : (type == pgsTypes::Straight ? grids.Straight : grids.Temporary).front();
   StrandFill maxFill;
   for (GridIndexType gridIdx = 0; gridIdx < grid.GetPoints().size(); gridIdx++)
   {
      // a grid point can be at the center of the girder in one of the grids and beside it in the other one
      maxFill.push_back(isHarped ? Max(grid.GetMaxStrandCount(gridIdx), grids.Harped[CSegmentStrandModel::Left].GetMaxStrandCount(gridIdx)) : grid.GetMaxStrandCount(gridIdx));
   }
   return CStrandFillPattern(std::move(maxFill), isHarped && grids.CanHaveOddHarpedStrands);
}

const CStrandFillPattern::StrandFill& CStrandFillPattern::GetMaxFill() const
{
   return m_MaxFill;
}

StrandIndexType CStrandFillPattern::GetMaxStrandCount() const
{
   return m_MaxStrandCount;
}

std::optional<CStrandFillPattern::StrandFill> CStrandFillPattern::FindFill(StrandIndexType nStrands) const
{
   auto fill = CreateFill(nStrands);
   const auto count = std::accumulate(fill.begin(), fill.end(), StrandIndexType(0));
   if (count == nStrands) return fill;
   if (count < nStrands || !m_CanHaveAnyNumber) return std::nullopt;
   fill.front() = 1;
   return fill;
}

CStrandFillPattern::StrandFill CStrandFillPattern::CreateFill(StrandIndexType nStrands) const
{
   StrandFill fill(m_MaxFill.size(), 0);
   StrandIndexType count = 0;
   for (size_t gridIdx = 0; gridIdx < fill.size() && count < nStrands; gridIdx++)
   {
      fill[gridIdx] = m_MaxFill[gridIdx];
      count += fill[gridIdx];
   }
   return fill;
}

CStrandFillPattern::StrandFill CStrandFillPattern::CreateFill(const CDirectStrandFillCollection& directFill) const
{
   StrandFill fill(m_MaxFill.size(), 0);
   for (const auto& item : directFill)
   {
      PRECONDITION_INDEX(item.permStrandGridIdx, fill.size());
      fill[item.permStrandGridIdx] = Min(item.numFilled, m_MaxFill[item.permStrandGridIdx]);
   }
   return fill;
}

GridIndexType CStrandFillPattern::GetGridIndex(StrandIndexType strandIdx) const
{
   PRECONDITION_INDEX(strandIdx, m_MaxStrandCount);
   GridIndexType gridIdx = 0;
   for (StrandIndexType count = m_MaxFill[0]; count <= strandIdx; count += m_MaxFill[gridIdx]) gridIdx++;
   return gridIdx;
}

std::pair<StrandIndexType, StrandIndexType> CStrandFillPattern::GetStrands(GridIndexType gridIdx) const
{
   PRECONDITION_INDEX(gridIdx, m_MaxFill.size());
   const auto first = std::accumulate(m_MaxFill.begin(), m_MaxFill.begin() + gridIdx, StrandIndexType(0));
   return { first, m_MaxFill[gridIdx] == 2 ? first + 1 : INVALID_INDEX };
}

StrandIndexType CStrandFillPattern::GetNext(StrandIndexType nStrands) const
{
   if (nStrands == INVALID_INDEX || m_MaxStrandCount <= nStrands) return INVALID_INDEX;
   if (m_CanHaveAnyNumber) return nStrands + 1;
   StrandIndexType count = 0;
   for (size_t gridIdx = 0; count <= nStrands; gridIdx++) count += m_MaxFill[gridIdx];
   return count;
}

StrandIndexType CStrandFillPattern::GetPrevious(StrandIndexType nStrands) const
{
   PRECONDITION(0 < nStrands);
   PRECONDITION(nStrands != INVALID_INDEX);
   if (m_MaxStrandCount < nStrands) return m_MaxStrandCount;
   if (m_CanHaveAnyNumber || nStrands == 1) return nStrands - 1;
   StrandIndexType count = 0;
   for (const auto n : m_MaxFill)
   {
      if (nStrands <= count + n) break;
      count += n;
   }
   return count;
}
