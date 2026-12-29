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
#include "StrandModelBuilder.h"
#include "HarpedStrandOffsetCalculator.h"
#include "StrandFillPattern.h"
#include <PsgLib/GirderLibraryEntry.h>
#include <PsgLib/PrecastSegmentData.h>
#include <PsgLib/StrandData.h>
#include <GenericBridgeModel/GirderSection.h>
#include <GeomModel/Primitives.h>
#include <System/Checks.h>

namespace Native = WBFL::GenericBridge; // the classes of the COM library have the same names

namespace
{
   Native::HarpingPoints::Reference GetReference(GirderLibraryEntry::MeasurementLocation location)
   {
      using Reference = Native::HarpingPoints::Reference;
      switch (location)
      {
      case GirderLibraryEntry::mlCenterlineOfGirder: return Reference::CenterOfGirder;
      case GirderLibraryEntry::mlBearing: return Reference::Bearing;
      default: return Reference::EndOfGirder;
      }
   }

   Native::HarpingPoints::Measure GetMeasure(GirderLibraryEntry::MeasurementType type)
   {
      using Measure = Native::HarpingPoints::Measure;
      switch (type)
      {
      case GirderLibraryEntry::mtFractionOfSpanLength: return Measure::FractionOfSpanLength;
      case GirderLibraryEntry::mtFractionOfGirderLength: return Measure::FractionOfGirderLength;
      default: return Measure::Distance;
      }
   }
}

CStrandModelBuilder::CStrandModelBuilder(const CPrecastSegmentData& segment, const GirderLibraryEntry& girderEntry, const Native::GirderSegment& model) :
   m_Segment(segment), m_GirderEntry(girderEntry), m_Model(model)
{
}

std::unique_ptr<CSegmentStrandModel> CStrandModelBuilder::CreateModel(const std::array<Float64, 4>& harpingPoints, Float64 startEndDistance, Float64 endEndDistance) const
{
   const bool isRowInput = m_Segment.Strands.GetStrandDefinitionType() == pgsTypes::sdtDirectRowInput;
   auto grids = isRowInput ? CreateGridsFromRows(harpingPoints) : CreateGridsFromLibrary(startEndDistance, endEndDistance);
   const auto& strandRows = m_Segment.Strands.GetStrandRows();
   if (isRowInput && std::none_of(strandRows.begin(), strandRows.end(), [](const auto& row) { return row.m_StrandType == pgsTypes::Harped; }))
   {
      grids.HarpingPoints = GetLibraryHarpingPoints(startEndDistance, endEndDistance); // they aren't input
   }
   grids.HasSameHarpedGrid = !m_GirderEntry.IsDifferentHarpedGridAtEndsUsed();
   grids.CanHaveOddHarpedStrands = !isRowInput && m_GirderEntry.OddNumberOfHarpedStrands();
   grids.AreTemporaryStrandsStraight = m_Segment.Strands.GetTemporaryStrandUsage() == pgsTypes::ttsPretensioned;
   return std::make_unique<CSegmentStrandModel>(m_Model, std::move(grids));
}

CSegmentStrandModel::Arrangement CStrandModelBuilder::CreateArrangement(const CSegmentStrandModel& model) const
{
   const auto& strands = m_Segment.Strands;
   const auto definitionType = strands.GetStrandDefinitionType();
   PRECONDITIONX(definitionType != pgsTypes::sdtDirectStrandInput, _T("these strands aren't in strand grids"));

   CSegmentStrandModel::Arrangement arrangement;
   for (const auto type : { pgsTypes::Straight, pgsTypes::Harped, pgsTypes::Temporary })
   {
      const auto pattern = CStrandFillPattern::Create(model.GetGrids(), type);
      auto& fill = arrangement.Fill[type];
      if (definitionType == pgsTypes::sdtDirectSelection)
      {
         const auto* directFill = type == pgsTypes::Straight ? strands.GetDirectStrandFillStraight() : (type == pgsTypes::Harped ? strands.GetDirectStrandFillHarped() : strands.GetDirectStrandFillTemporary());
         fill = pattern.CreateFill(*directFill);
         continue;
      }
      const auto nStrands = strands.GetStrandCount(type);
      fill = type == pgsTypes::Straight ? pattern.CreateFill(nStrands) : pattern.FindFill(nStrands).value_or(Native::StrandFill{});
   }

   if (definitionType != pgsTypes::sdtDirectRowInput) arrangement.HarpedOffset = GetHarpedOffsets(model, arrangement.Fill[pgsTypes::Harped]);
   arrangement.Mover = CreateMovers(model);
   for (const auto& debond : strands.GetDebonding(pgsTypes::Straight)) arrangement.Debonding.Debond(debond.strandTypeGridIdx, debond.Length[pgsTypes::metStart], debond.Length[pgsTypes::metEnd]);
   return arrangement;
}

Native::GirderStrands CStrandModelBuilder::CreateStrands(const std::array<Float64, 4>& harpingPoints) const
{
   using Section = Native::StrandPath::Section;
   using Alignment = Native::StrandPath::Alignment;
   using Native::StrandType;

   const Float64 length = m_Model.GetLength();
   std::array<std::vector<Section>, 3> sections;
   sections[static_cast<size_t>(StrandType::Straight)] = { { 0.0 }, { length } };
   sections[static_cast<size_t>(StrandType::Temporary)] = { { 0.0 }, { length } };
   for (const Float64 Xs : harpingPoints) sections[static_cast<size_t>(StrandType::Harped)].push_back({ Xs });

   std::vector<Native::GirderStrands::Debonded> debonded; // of the straight strands
   for (const auto& strandRow : m_Segment.Strands.GetStrandRows())
   {
      const auto Y = GetElevations(strandRow, harpingPoints);
      if (strandRow.m_StrandType == pgsTypes::Harped)
      {
         auto& harped = sections[static_cast<size_t>(StrandType::Harped)];
         for (size_t i = 0; i < harped.size(); i++) harped[i].Strands.emplace_back(strandRow.m_Z, Y[i]);
         continue;
      }
      auto& ends = sections[static_cast<size_t>(strandRow.m_StrandType == pgsTypes::Straight ? StrandType::Straight : StrandType::Temporary)];
      ends.front().Strands.emplace_back(strandRow.m_Z, Y.front());
      ends.back().Strands.emplace_back(strandRow.m_Z, Y.back());
      if (strandRow.m_StrandType == pgsTypes::Straight)
      {
         const auto get_length = [&strandRow](pgsTypes::MemberEndType end) { return strandRow.m_bIsDebonded[end] ? strandRow.m_DebondLength[end] : 0.0; };
         debonded.push_back({ get_length(pgsTypes::metStart), get_length(pgsTypes::metEnd) });
      }
   }

   Native::GirderStrands strands(m_Model);
   const auto set_strands = [&](StrandType type, Alignment alignment, std::vector<Native::GirderStrands::Debonded> lengths = {})
   {
      auto& path = sections[static_cast<size_t>(type)];
      if (!path.front().Strands.empty()) strands.SetStrands(type, Native::StrandPath(std::move(path), alignment), std::move(lengths));
   };
   set_strands(StrandType::Straight, Alignment::FollowsGirder, std::move(debonded));
   set_strands(StrandType::Harped, Alignment::Straight);
   set_strands(StrandType::Temporary, m_Segment.Strands.GetTemporaryStrandUsage() == pgsTypes::ttsPretensioned ? Alignment::Straight : Alignment::FollowsGirder);
   return strands;
}

CSegmentStrandModel::HarpingPointArray<CSegmentStrandModel::MoverPtr> CStrandModelBuilder::CreateMovers(const CSegmentStrandModel& model) const
{
   const auto factory = m_GirderEntry.GetBeamFactory();
   CSegmentStrandModel::HarpingPointArray<CSegmentStrandModel::MoverPtr> movers;
   for (size_t i = 0; i < movers.size(); i++)
   {
      movers[i] = factory->CreateHarpedStrandMover(m_GirderEntry.GetDimensions(), GetHeight(model.GetGrids().HarpingPoints[i]));
   }
   return movers;
}

CStrandModelBuilder::Range CStrandModelBuilder::GetAdjustmentLimits(const GirderLibraryEntry& girderEntry, pgsTypes::AdjustableStrandType type, bool isEnd, Float64 Hg)
{
   pgsTypes::FaceType topFace, bottomFace;
   Float64 topLimit, bottomLimit;
   if (type == pgsTypes::asStraight) girderEntry.GetStraightAdjustmentLimits(&topFace, &topLimit, &bottomFace, &bottomLimit);
   else if (isEnd) girderEntry.GetEndAdjustmentLimits(&topFace, &topLimit, &bottomFace, &bottomLimit);
   else girderEntry.GetHPAdjustmentLimits(&topFace, &topLimit, &bottomFace, &bottomLimit);

   const auto get_elevation = [Hg](pgsTypes::FaceType face, Float64 limit) { return face == pgsTypes::BottomFace ? limit - Hg : -limit; };
   return { get_elevation(bottomFace, bottomLimit), get_elevation(topFace, topLimit) };
}

Native::StrandGrid CStrandModelBuilder::CreateGrid(const GirderLibraryEntry& girderEntry, pgsTypes::StrandType type, pgsTypes::MemberEndType end, Float64 Hg)
{
   PRECONDITIONX(type == pgsTypes::Straight || type == pgsTypes::Temporary, _T("harped strands have their own function"));
   Native::StrandGrid grid;
   const bool isStraight = type == pgsTypes::Straight;
   const auto nPoints = isStraight ? girderEntry.GetNumStraightStrandCoordinates() : girderEntry.GetNumTemporaryStrandCoordinates();
   for (GridIndexType gridIdx = 0; gridIdx < nPoints; gridIdx++)
   {
      Float64 Xstart, Ystart, Xend, Yend;
      bool canDebond;
      if (isStraight) girderEntry.GetStraightStrandCoordinates(gridIdx, &Xstart, &Ystart, &Xend, &Yend, &canDebond);
      else girderEntry.GetTemporaryStrandCoordinates(gridIdx, &Xstart, &Ystart, &Xend, &Yend);
      if (end == pgsTypes::metStart) grid.AddPoint({ Xstart, Ystart - Hg });
      else grid.AddPoint({ Xend, Yend - Hg });
   }
   return grid;
}

Native::StrandGrid CStrandModelBuilder::CreateHarpedGrid(const GirderLibraryEntry& girderEntry, bool isEnd, pgsTypes::MemberEndType end, Float64 Hg)
{
   const bool hasEndGrid = isEnd && girderEntry.GetAdjustableStrandType() == pgsTypes::asHarped && girderEntry.IsDifferentHarpedGridAtEndsUsed();
   Native::StrandGrid grid;
   for (GridIndexType gridIdx = 0; gridIdx < girderEntry.GetNumHarpedStrandCoordinates(); gridIdx++)
   {
      Float64 Xstart, Ystart, Xhp, Yhp, Xend, Yend;
      girderEntry.GetHarpedStrandCoordinates(gridIdx, &Xstart, &Ystart, &Xhp, &Yhp, &Xend, &Yend);
      if (!hasEndGrid) grid.AddPoint({ Xhp, Yhp - Hg });
      else if (end == pgsTypes::metStart) grid.AddPoint({ Xstart, Ystart - Hg });
      else grid.AddPoint({ Xend, Yend - Hg });
   }
   return grid;
}

Float64 CStrandModelBuilder::GetHeight(Float64 Xs) const
{
   return m_Model.CreateGirderSection(Xs, 0.0 < Xs ? Native::SectionBias::Left : Native::SectionBias::Right)->GetShape().GetBoundingBox().Height();
}

// The elevations of a row of strands, in girder coordinates
std::array<Float64, 4> CStrandModelBuilder::GetElevations(const CStrandRow& strandRow, const std::array<Float64, 4>& harpingPoints) const
{
   std::array<Float64, 4> Y;
   for (size_t i = 0; i < Y.size(); i++)
   {
      Y[i] = strandRow.m_Face[i] == pgsTypes::TopFace ? -strandRow.m_Y[i] : strandRow.m_Y[i] - GetHeight(harpingPoints[i]);
   }
   return Y;
}

CSegmentStrandModel::HarpingPointArray<Float64> CStrandModelBuilder::GetLibraryHarpingPoints(Float64 startEndDistance, Float64 endEndDistance) const
{
   Native::HarpingPoints harpingPoints;
   harpingPoints.Start = harpingPoints.End = m_GirderEntry.GetHarpingPointLocation();
   harpingPoints.From = GetReference(m_GirderEntry.GetHarpingPointReference());
   harpingPoints.As = GetMeasure(m_GirderEntry.GetHarpingPointMeasure());
   if (m_GirderEntry.IsMinHarpingPointLocationUsed()) harpingPoints.MinDistance = m_GirderEntry.GetMinHarpingPointLocation();
   const Float64 length = m_Model.GetLength();
   const auto [Xleft, Xright] = harpingPoints.GetLocations(length, startEndDistance, endEndDistance);
   return { 0.0, Xleft, Xright, length };
}

// How far the harped strands are moved up from their grids
CSegmentStrandModel::HarpingPointArray<Float64> CStrandModelBuilder::GetHarpedOffsets(const CSegmentStrandModel& model, const Native::StrandFill& fill) const
{
   const auto& strands = m_Segment.Strands;
   const auto type = strands.GetAdjustableStrandType();
   const auto get_offset = [&](CSegmentStrandModel::HarpingPoint point, HarpedStrandOffsetType measurementType, Float64 offset)
   {
      const bool isEnd = point == CSegmentStrandModel::Start || point == CSegmentStrandModel::End;
      return CHarpedStrandOffsetCalculator(m_GirderEntry, type, model.GetGrids().Harped[point], isEnd, GetHeight(model.GetGrids().HarpingPoints[point]), fill).GetAbsoluteOffset(measurementType, offset);
   };

   CSegmentStrandModel::HarpingPointArray<Float64> offsets{};
   if (type == pgsTypes::asStraight ? m_GirderEntry.IsVerticalAdjustmentAllowedStraight() : m_GirderEntry.IsVerticalAdjustmentAllowedEnd())
   {
      const auto measurementType = strands.GetHarpStrandOffsetMeasurementAtEnd();
      offsets[CSegmentStrandModel::Start] = get_offset(CSegmentStrandModel::Start, measurementType, strands.GetHarpStrandOffsetAtEnd(pgsTypes::metStart));
      offsets[CSegmentStrandModel::End] = get_offset(CSegmentStrandModel::End, measurementType, strands.GetHarpStrandOffsetAtEnd(pgsTypes::metEnd));
   }
   if (type == pgsTypes::asStraight)
   {
      offsets[CSegmentStrandModel::Left] = offsets[CSegmentStrandModel::Start];
      offsets[CSegmentStrandModel::Right] = offsets[CSegmentStrandModel::End];
   }
   else if (m_GirderEntry.IsVerticalAdjustmentAllowedHP())
   {
      const auto measurementType = strands.GetHarpStrandOffsetMeasurementAtHarpPoint();
      offsets[CSegmentStrandModel::Left] = get_offset(CSegmentStrandModel::Left, measurementType, strands.GetHarpStrandOffsetAtHarpPoint(pgsTypes::metStart));
      offsets[CSegmentStrandModel::Right] = get_offset(CSegmentStrandModel::Right, measurementType, strands.GetHarpStrandOffsetAtHarpPoint(pgsTypes::metEnd));
   }
   return offsets;
}

CSegmentStrandModel::Grids CStrandModelBuilder::CreateGridsFromRows(const std::array<Float64, 4>& harpingPoints) const
{
   CSegmentStrandModel::Grids grids;
   grids.HarpingPoints = harpingPoints;
   for (const auto& strandRow : m_Segment.Strands.GetStrandRows())
   {
      const auto Y = GetElevations(strandRow, harpingPoints);
      const auto nGridPoints = (strandRow.m_nStrands + 1) / 2; // the grid is only the right half of the girder
      for (GridIndexType gridIdx = 0; gridIdx < nGridPoints; gridIdx++)
      {
         const Float64 X = strandRow.m_Z / 2 + gridIdx * strandRow.m_Spacing;
         if (strandRow.m_StrandType == pgsTypes::Harped)
         {
            for (size_t i = 0; i < Y.size(); i++) grids.Harped[i].AddPoint({ X, Y[i] });
            continue;
         }
         auto& ends = strandRow.m_StrandType == pgsTypes::Straight ? grids.Straight : grids.Temporary;
         ends.front().AddPoint({ X, Y.front() });
         ends.back().AddPoint({ X, Y.back() });
      }
   }
   return grids;
}

CSegmentStrandModel::Grids CStrandModelBuilder::CreateGridsFromLibrary(Float64 startEndDistance, Float64 endEndDistance) const
{
   CSegmentStrandModel::Grids grids;
   const Float64 HgStart = GetHeight(0.0);
   const Float64 HgEnd = GetHeight(m_Model.GetLength());
   grids.Straight = { CreateGrid(m_GirderEntry, pgsTypes::Straight, pgsTypes::metStart, HgStart), CreateGrid(m_GirderEntry, pgsTypes::Straight, pgsTypes::metEnd, HgEnd) };
   grids.Temporary = { CreateGrid(m_GirderEntry, pgsTypes::Temporary, pgsTypes::metStart, HgStart), CreateGrid(m_GirderEntry, pgsTypes::Temporary, pgsTypes::metEnd, HgEnd) };
   grids.HarpingPoints = GetLibraryHarpingPoints(startEndDistance, endEndDistance);
   for (size_t i = 0; i < grids.Harped.size(); i++)
   {
      const bool isEnd = i == CSegmentStrandModel::Start || i == CSegmentStrandModel::End;
      grids.Harped[i] = CreateHarpedGrid(m_GirderEntry, isEnd, i <= CSegmentStrandModel::Left ? pgsTypes::metStart : pgsTypes::metEnd, GetHeight(grids.HarpingPoints[i]));
   }
   return grids;
}
