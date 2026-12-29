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
#include "GirderRebarChecker.h"
#include <GeomModel/Shape.h>
#include <LRFD/RebarPool.h>
#include <PsgLib/GirderLabel.h>
#include <PsgLib/ClosureJointData.h>
#include <PsgLib/PrecastSegmentData.h>
#include <PsgLib/SplicedGirderData.h>
#include <Units/Convert.h>

namespace
{
   bool HasBars(const CLongitudinalRebarData::RebarRow& row)
   {
      return row.BarSize != WBFL::Materials::Rebar::Size::bsNone && 0 < row.NumberOfBars;
   }

   Float64 GetBarDiameter(const CLongitudinalRebarData& rebar, const CLongitudinalRebarData::RebarRow& row)
   {
      return WBFL::LRFD::RebarPool::GetInstance()->GetRebar(rebar.BarType, rebar.BarGrade, row.BarSize)->GetNominalDimension();
   }

   // Returns what the clear distance is less than, or an empty string
   std::_tstring GetSpacingProblem(Float64 clear, Float64 db, const CGirderRebarChecker::Concrete& concrete)
   {
      if (clear < db) return _T("the nominal diameter of the bar (See LRFD 5.10.3.1.2)");
      if (clear < 1.33 * concrete.MaxAggregateSize) return _T("1.33 times the maximum size of the coarse aggregate (See LRFD 5.10.3.1.2)");
      if (clear < WBFL::Units::ConvertToSysUnits(1.0, WBFL::Units::Measure::Inch)) return _T("1.0 inch (See LRFD 5.10.3.1.2)");
      if (concrete.Type == pgsTypes::PCI_UHPC && clear < concrete.FiberLength) return _T("the fiber length (See PCI UHPC SDG E.10.2)");
      return {};
   }
}

CGirderRebarChecker::CGirderRebarChecker(const CSplicedGirderData& girder, const WBFL::GenericBridge::SuperstructureMember& member) : m_Girder(girder), m_Member(member)
{
}

void CGirderRebarChecker::Check(const GetConcrete& getConcrete, const GetLabel& getLabel, const ReportProblem& report) const
{
   const auto nSegments = m_Girder.GetSegmentCount();
   for (SegmentIndexType segIdx = 0; segIdx < nSegments; segIdx++)
   {
      const CSegmentKey segmentKey(m_Girder.GetGirderKey(), segIdx);
      if (!m_Girder.GetSegment(segIdx)->LongitudinalRebarData.RebarRows.empty()) CheckSpacing(segmentKey, getConcrete(segmentKey), getLabel, report);
      if (segIdx + 1 < nSegments) CheckClosureJoint(segmentKey, report);
   }
}

void CGirderRebarChecker::CheckSpacing(const CSegmentKey& segmentKey, const Concrete& concrete, const GetLabel& getLabel, const ReportProblem& report) const
{
   const auto& rebar = m_Girder.GetSegment(segmentKey.segmentIndex)->LongitudinalRebarData;
   const Float64 length = m_Member.GetSegment(segmentKey.segmentIndex).GetLength();
   for (IndexType rowIdx = 0; rowIdx < rebar.RebarRows.size(); rowIdx++)
   {
      const auto& row = rebar.RebarRows[rowIdx];
      Float64 start, end;
      if (!HasBars(row) || row.NumberOfBars < 2 || !row.GetRebarStartEnd(length, &start, &end)) continue;

      const Float64 db = GetBarDiameter(rebar, row);
      const auto problem = GetSpacingProblem(row.BarSpacing - db, db, concrete);
      if (problem.empty()) continue;

      std::_tostringstream os;
      os << getLabel(segmentKey) << _T(": Clearance between longitudinal bars in row ") << LABEL_INDEX(rowIdx) << _T(" is less than ") << problem << std::endl;
      report(segmentKey, os.str());
   }
}

void CGirderRebarChecker::CheckClosureJoint(const CSegmentKey& segmentKey, const ReportProblem& report) const
{
   using Bias = WBFL::GenericBridge::SectionBias;
   const auto get_height = [](const auto& segment, Float64 Xs, Bias bias) { return segment.CreateGirderSection(Xs, bias)->GetShape().GetBoundingBox().Height(); };
   const auto& before = m_Member.GetSegment(segmentKey.segmentIndex);
   const Float64 height = Min(get_height(before, before.GetLength(), Bias::Left), get_height(m_Member.GetSegment(segmentKey.segmentIndex + 1), 0.0, Bias::Right));

   const auto& rebar = m_Girder.GetSegment(segmentKey.segmentIndex)->GetClosureJoint(pgsTypes::metEnd)->GetRebar();
   for (IndexType rowIdx = 0; rowIdx < rebar.RebarRows.size(); rowIdx++)
   {
      const auto& row = rebar.RebarRows[rowIdx];
      if (!HasBars(row) || row.Face != pgsTypes::TopFace || row.Cover + GetBarDiameter(rebar, row) / 2 <= height) continue;

      std::_tostringstream os;
      os << CLOSURE_LABEL(segmentKey) << _T(": bars in row ") << LABEL_INDEX(rowIdx) << _T(" are outside of the girder section. These bars will be ignored.") << std::endl;
      report(segmentKey, os.str());
   }
}
