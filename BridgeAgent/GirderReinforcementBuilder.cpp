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
#include "GirderReinforcementBuilder.h"
#include <GenericBridgeModel/GirderRebarRow.h>
#include <LRFD/RebarPool.h>
#include <PsgLib/ClosureJointData.h>
#include <PsgLib/PrecastSegmentData.h>
#include <PsgLib/SplicedGirderData.h>
#include <PsgLib/StrandData.h>

namespace Native = WBFL::GenericBridge; // the classes of the COM library have the same names

CGirderReinforcementBuilder::CGirderReinforcementBuilder(const CSplicedGirderData& girder, const Native::SuperstructureMember& member) :
   m_Girder(girder), m_Member(member)
{
}

Native::SegmentReinforcement CGirderReinforcementBuilder::CreateReinforcement(SegmentIndexType segIdx, const Intervals& intervals) const
{
   const auto& segment = *m_Girder.GetSegment(segIdx);
   const auto& strands = segment.Strands;
   const auto create_strand = [&](pgsTypes::StrandType type, IntervalIndexType stressIntervalIdx, IntervalIndexType removalIntervalIdx = INVALID_INDEX)
   {
      return std::make_shared<Native::PrestressingStrand>(*strands.GetStrandMaterial(type), stressIntervalIdx, removalIntervalIdx);
   };

   Native::SegmentReinforcement reinforcement;
   reinforcement.StrandMaterials = { create_strand(pgsTypes::Straight, intervals.StressStrands), create_strand(pgsTypes::Harped, intervals.StressStrands),
      create_strand(pgsTypes::Temporary, GetTemporaryStrandStressingInterval(segment, intervals), intervals.RemoveTemporaryStrands) };
   reinforcement.Rebar = CreateSegmentRebar(segment, intervals);
   if (segment.GetClosureJoint(pgsTypes::metEnd)) reinforcement.ClosureJointRebar = CreateClosureJointRebar(segment, intervals);
   return reinforcement;
}

IntervalIndexType CGirderReinforcementBuilder::GetTemporaryStrandStressingInterval(const CPrecastSegmentData& segment, const Intervals& intervals)
{
   switch (segment.Strands.GetTemporaryStrandUsage())
   {
   case pgsTypes::ttsPTBeforeLifting: return intervals.Lifting;
   case pgsTypes::ttsPTAfterLifting: return intervals.Lifting + 1;
   case pgsTypes::ttsPTBeforeShipping: return intervals.Hauling;
   default: return intervals.StressStrands; // pretensioned
   }
}

Native::RebarLayout CGirderReinforcementBuilder::CreateSegmentRebar(const CPrecastSegmentData& segment, const Intervals& intervals) const
{
   using Row = Native::GirderRebarRow;
   const auto& model = m_Member.GetSegment(segment.GetSegmentKey().segmentIndex);
   Native::RebarLayout layout;
   for (const auto& row : segment.LongitudinalRebarData.RebarRows)
   {
      Float64 start, end;
      if (row.BarSize == WBFL::Materials::Rebar::Size::bsNone || row.NumberOfBars == 0 || !row.GetRebarStartEnd(model.GetLength(), &start, &end)) continue;

      // the bars work together with the concrete from the release of the prestressing
      const auto bars = CreateBars(segment.LongitudinalRebarData, row, intervals.Release);
      const auto face = row.Face == pgsTypes::TopFace ? Row::Face::Top : Row::Face::Bottom;
      const Float64 distance = row.Cover + bars.Rebar->GetNominalDiameter() / 2;

      // bars at the bottom are bent where the depth of the girder starts or stops to change. Each part is a bar of its own.
      std::vector<Float64> breaks{ start };
      if (face == Row::Face::Bottom)
         for (const Float64 Xs : GetDepthChanges(segment))
            if (::IsLT(breaks.back(), Xs) && ::IsLT(Xs, end)) breaks.push_back(Xs);
      breaks.push_back(end);
      for (size_t i = 1; i < breaks.size(); i++)
      {
         auto part = bars;
         // The hooks stand for bars that are extended out of the girder. They are fully developed everywhere in the girder.
         part.LeftHook = i == 1 && row.IsLeftEndExtended() ? Native::HookType::Hook90 : Native::HookType::None;
         part.RightHook = i == breaks.size() - 1 && row.IsRightEndExtended() ? Native::HookType::Hook90 : Native::HookType::None;
         layout.AddRow(std::make_shared<Row>(model, breaks[i - 1], breaks[i], face, distance, part));
      }
   }
   return layout;
}

// Where the depth of the segment starts or stops to change linearly, in increasing order
std::vector<Float64> CGirderReinforcementBuilder::GetDepthChanges(const CPrecastSegmentData& segment) const
{
   const auto variation = segment.GetVariationType();
   const bool isDouble = variation == pgsTypes::svtDoubleLinear;
   if (!isDouble && variation != pgsTypes::svtLinear) return {};

   const auto& model = m_Member.GetSegment(segment.GetSegmentKey().segmentIndex);
   const auto& layout = model.GetLayout();
   // the lengths are measured from the supports, not from the ends of the segment
   const Float64 left = segment.GetVariationLength(pgsTypes::sztLeftPrismatic) - layout.StartOffset;
   const Float64 right = segment.GetVariationLength(pgsTypes::sztRightPrismatic) - layout.EndOffset;
   const Float64 length = model.GetLength();
   if (!isDouble) return { left, length - right };
   return { left, left + segment.GetVariationLength(pgsTypes::sztLeftTapered), length - right - segment.GetVariationLength(pgsTypes::sztRightTapered), length - right };
}

Native::RebarLayout CGirderReinforcementBuilder::CreateClosureJointRebar(const CPrecastSegmentData& segment, const Intervals& intervals) const
{
   const auto segIdx = segment.GetSegmentKey().segmentIndex;
   const auto& before = m_Member.GetSegment(segIdx);
   const auto& after = m_Member.GetSegment(segIdx + 1);
   const Float64 start = before.GetLength();
   const Float64 end = start + before.GetLayout().EndOffset + after.GetLayout().StartOffset;
   const auto get_height = [](const Native::GirderSegment& model, Float64 Xs, Native::SectionBias bias) { return model.CreateGirderSection(Xs, bias)->GetShape().GetBoundingBox().Height(); };
   const Float64 startHeight = get_height(before, start, Native::SectionBias::Left);
   const Float64 endHeight = get_height(after, 0.0, Native::SectionBias::Right);

   const auto& rebar = segment.GetClosureJoint(pgsTypes::metEnd)->GetRebar();
   Native::RebarLayout layout;
   for (const auto& row : rebar.RebarRows)
   {
      if (row.BarSize == WBFL::Materials::Rebar::Size::bsNone || row.NumberOfBars == 0) continue;
      auto bars = CreateBars(rebar, row, intervals.CastClosureJoint + 2); // cast, cure, then work together with the girder
      const Float64 distance = row.Cover + bars.Rebar->GetNominalDiameter() / 2;
      const bool isTop = row.Face == pgsTypes::TopFace;
      const Float64 startY = isTop ? -distance : distance - startHeight;
      const Float64 endY = isTop ? -distance : distance - endHeight;
      if (startY < -startHeight || endY < -endHeight) continue; // the bars aren't in the girder
      bars.LeftHook = row.bExtendedLeft ? Native::HookType::Hook90 : Native::HookType::None;
      bars.RightHook = row.bExtendedRight ? Native::HookType::Hook90 : Native::HookType::None;
      layout.AddRow(std::make_shared<Native::StraightRebarRow>(start, end, WBFL::Geometry::Point2d(0, startY), WBFL::Geometry::Point2d(0, endY), bars));
   }
   return layout;
}

Native::RebarRow::Bars CGirderReinforcementBuilder::CreateBars(const CLongitudinalRebarData& rebar, const CLongitudinalRebarData::RebarRow& row, IntervalIndexType intervalIdx) const
{
   const auto* pBar = WBFL::LRFD::RebarPool::GetInstance()->GetRebar(rebar.BarType, rebar.BarGrade, row.BarSize);
   Native::RebarRow::Bars bars;
   bars.Rebar = std::make_shared<Native::Rebar>(*pBar, intervalIdx);
   bars.Count = row.NumberOfBars;
   bars.Spacing = row.BarSpacing;
   bars.Arrangement = Native::RowArrangement::HorizontallyCentered;
   return bars;
}
