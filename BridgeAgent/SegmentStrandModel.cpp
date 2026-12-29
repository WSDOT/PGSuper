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
#include "SegmentStrandModel.h"
#include <System/Checks.h>

namespace Native = WBFL::GenericBridge; // the classes of the COM library have the same names

CSegmentStrandModel::CSegmentStrandModel(const Native::GirderSegment& segment, Grids grids) :
   m_Segment(&segment), m_Grids(std::move(grids)), m_Strands(segment)
{
}

const CSegmentStrandModel::Grids& CSegmentStrandModel::GetGrids() const
{
   return m_Grids;
}

void CSegmentStrandModel::SetArrangement(Arrangement arrangement)
{
   m_Strands = CreateStrands(arrangement);
   m_Arrangement = std::move(arrangement);
}

const CSegmentStrandModel::Arrangement& CSegmentStrandModel::GetArrangement() const
{
   return m_Arrangement;
}

const Native::GirderStrands& CSegmentStrandModel::GetStrands() const
{
   return m_Strands;
}

Native::GirderStrands CSegmentStrandModel::CreateStrands(const Arrangement& arrangement) const
{
   Native::GirderStrands strands(*m_Segment);
   SetEndToEndStrands(strands, StrandType::Straight, arrangement);
   SetEndToEndStrands(strands, StrandType::Temporary, arrangement);
   SetHarpedStrands(strands, arrangement);
   return strands;
}

Native::FilledStrandGrid CSegmentStrandModel::CreateFilledGrid(StrandType type, GirderEnd end, const StrandFill& fill) const
{
   PRECONDITIONX(type != StrandType::Harped, _T("harped strands have their own function"));
   const auto& grids = type == StrandType::Straight ? m_Grids.Straight : m_Grids.Temporary;
   return Native::FilledStrandGrid(grids[static_cast<size_t>(end)], fill);
}

Native::FilledStrandGrid CSegmentStrandModel::CreateFilledHarpedGrid(HarpingPoint point, const Arrangement& arrangement) const
{
   const auto& endFill = arrangement.Fill[static_cast<size_t>(StrandType::Harped)];
   const bool isEnd = point == Start || point == End;
   const auto fill = isEnd || !m_Grids.CanHaveOddHarpedStrands ? endFill : Native::CreateHarpingPointFill(endFill, m_Grids.HasSameHarpedGrid);
   const Float64 offset = arrangement.HarpedOffset[point];
   const auto& mover = arrangement.Mover[point];
   return Native::FilledStrandGrid(m_Grids.Harped[point], fill, mover ? mover->CreateAdjustment(offset) : Native::StrandAdjustment{ 0.0, offset });
}

void CSegmentStrandModel::SetEndToEndStrands(Native::GirderStrands& strands, StrandType type, const Arrangement& arrangement) const
{
   const auto& fill = arrangement.Fill[static_cast<size_t>(type)];
   const auto start = CreateFilledGrid(type, GirderEnd::Start, fill);
   if (start.GetStrandCount() == 0) return;

   std::vector<Native::GirderStrands::Debonded> debonded;
   if (type == StrandType::Straight)
      for (StrandIndexType strandIdx = 0; strandIdx < start.GetStrandCount(); strandIdx++)
      {
         const auto gridIdx = start.GetGridIndex(strandIdx);
         debonded.push_back({ arrangement.Debonding.GetLength(gridIdx, GirderEnd::Start), arrangement.Debonding.GetLength(gridIdx, GirderEnd::End) });
      }

   const bool isStraight = type == StrandType::Temporary && m_Grids.AreTemporaryStrandsStraight; // straight strands have a constant distance from the bottom of the girder
   strands.SetStrands(type, Native::StrandPath({ { 0.0, start.GetStrands() }, { m_Segment->GetLength(), CreateFilledGrid(type, GirderEnd::End, fill).GetStrands() } },
      isStraight ? Native::StrandPath::Alignment::Straight : Native::StrandPath::Alignment::FollowsGirder), std::move(debonded));
}

void CSegmentStrandModel::SetHarpedStrands(Native::GirderStrands& strands, const Arrangement& arrangement) const
{
   std::vector<Native::StrandPath::Section> sections;
   for (const auto point : { Start, Left, Right, End })
   {
      sections.push_back({ m_Grids.HarpingPoints[point], CreateFilledHarpedGrid(point, arrangement).GetStrands() });
   }
   if (!sections.front().Strands.empty()) strands.SetStrands(StrandType::Harped, Native::StrandPath(std::move(sections), Native::StrandPath::Alignment::Straight));
}
