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
#include "SegmentStrands.h"
#include <GeomModel/Shape.h>
#include <System/Checks.h>
#include <algorithm>
#include <map>
#include <numeric>

namespace Native = WBFL::GenericBridge; // the classes of the COM library have the same names

namespace
{
   constexpr Float64 RowTolerance = 1.0e-4; // strands that are input one by one are in the same row if their elevations are this close

   Native::StrandType GetType(pgsTypes::StrandType type)
   {
      switch (type)
      {
      case pgsTypes::Straight: return Native::StrandType::Straight;
      case pgsTypes::Harped: return Native::StrandType::Harped;
      default:
         PRECONDITIONX(type == pgsTypes::Temporary, _T("only straight, harped or temporary strands"));
         return Native::StrandType::Temporary;
      }
   }

   Float64 GetLength(const Native::GirderStrands::Debonded& debonded, pgsTypes::MemberEndType end)
   {
      return end == pgsTypes::metStart ? debonded.Start : debonded.End;
   }

   const CSegmentStrandModel& GetModel(const std::shared_ptr<const CSegmentStrandModel>& model)
   {
      PRECONDITION_NOT_NULL(model);
      return *model;
   }
}

CSegmentStrands::CSegmentStrands(const Native::GirderSegment& segment, std::shared_ptr<const CSegmentStrandModel> model) :
   m_Segment(&segment), m_Model(std::move(model)), m_Arrangement(GetModel(m_Model).GetArrangement()), m_HarpingPoints(m_Model->GetGrids().HarpingPoints),
   m_Strands(m_Model->GetStrands())
{
}

CSegmentStrands::CSegmentStrands(const Native::GirderSegment& segment, GirderStrands strands, const HarpingPointArray<Float64>& harpingPoints) :
   m_Segment(&segment), m_HarpingPoints(harpingPoints), m_Strands(std::move(strands))
{
}

CSegmentStrands::CSegmentStrands(const CSegmentStrands& other, CSegmentStrandModel::Arrangement arrangement) :
   m_Segment(other.m_Segment), m_Model(other.m_Model), m_Arrangement(std::move(arrangement)), m_HarpingPoints(other.m_HarpingPoints),
   m_Strands(m_Model->CreateStrands(m_Arrangement))
{
}

const CSegmentStrands::GirderStrands& CSegmentStrands::GetStrands() const
{
   return m_Strands;
}

bool CSegmentStrands::HasGrids() const
{
   return m_Model != nullptr;
}

const CSegmentStrandModel::Grids& CSegmentStrands::GetGrids() const
{
   PRECONDITIONX(HasGrids(), _T("these strands aren't in strand grids"));
   return m_Model->GetGrids();
}

const CSegmentStrandModel::Arrangement& CSegmentStrands::GetArrangement() const
{
   PRECONDITIONX(HasGrids(), _T("these strands aren't in strand grids"));
   return m_Arrangement;
}

const CSegmentStrands::HarpingPointArray<Float64>& CSegmentStrands::GetHarpingPoints() const
{
   return m_HarpingPoints;
}

CSegmentStrands CSegmentStrands::CreateTrial(const PRESTRESSCONFIG& config) const
{
   auto arrangement = GetArrangement();
   for (const auto type : { pgsTypes::Straight, pgsTypes::Harped, pgsTypes::Temporary }) arrangement.Fill[type] = config.GetStrandFill(type);
   arrangement.HarpedOffset = { config.EndOffset[pgsTypes::metStart], config.HpOffset[pgsTypes::metStart], config.HpOffset[pgsTypes::metEnd], config.EndOffset[pgsTypes::metEnd] };

   arrangement.Debonding.Clear();
   const auto& debonding = config.Debond[pgsTypes::Straight];
   if (!debonding.empty())
   {
      const auto strands = m_Model->CreateFilledGrid(Native::StrandType::Straight, Native::GirderEnd::Start, arrangement.Fill[pgsTypes::Straight]);
      for (const auto& debond : debonding)
      {
         if (strands.GetStrandCount() <= debond.strandIdx) continue; // design changes the number of strands before their debonding
         arrangement.Debonding.Debond(strands.GetGridIndex(debond.strandIdx), debond.DebondLength[pgsTypes::metStart], debond.DebondLength[pgsTypes::metEnd]);
      }
   }
   return CSegmentStrands(*this, std::move(arrangement));
}

CSegmentStrands CSegmentStrands::CreateTrial(pgsTypes::StrandType type, const Native::StrandFill& fill) const
{
   auto arrangement = GetArrangement();
   arrangement.Fill[static_cast<size_t>(GetType(type))] = fill;
   return CSegmentStrands(*this, std::move(arrangement));
}

StrandIndexType CSegmentStrands::GetStrandCount(pgsTypes::StrandType type) const
{
   if (type == pgsTypes::Permanent) return GetStrandCount(pgsTypes::Straight) + GetStrandCount(pgsTypes::Harped);
   return m_Strands.GetStrandCount(GetType(type));
}

std::vector<CSegmentStrands::Point2d> CSegmentStrands::GetPositions(pgsTypes::StrandType type, Float64 Xs) const
{
   return m_Strands.GetStrands(GetType(type), std::clamp(Xs, 0.0, m_Segment->GetLength()));
}

std::vector<CSegmentStrands::Row> CSegmentStrands::GetRows(pgsTypes::StrandType type, Float64 Xs) const
{
   std::vector<Row> rows;
   if (m_Model)
   {
      const auto create_grid = [&]
      {
         if (type != pgsTypes::Harped) return m_Model->CreateFilledGrid(GetType(type), Native::GirderEnd::Start, m_Arrangement.Fill[static_cast<size_t>(GetType(type))]);
         const auto point = Xs < m_HarpingPoints[HarpingPoint::Left] ? HarpingPoint::Start : (m_HarpingPoints[HarpingPoint::Right] < Xs ? HarpingPoint::End : HarpingPoint::Left);
         return m_Model->CreateFilledHarpedGrid(point, m_Arrangement);
      };
      const auto grid = create_grid();
      for (const auto& row : grid.GetRows()) rows.push_back({ row.Elevation, row.Strands });
      return rows;
   }

   const auto positions = GetPositions(type, Xs);
   std::vector<StrandIndexType> order(positions.size());
   std::iota(order.begin(), order.end(), StrandIndexType(0));
   std::stable_sort(order.begin(), order.end(), [&positions](auto i, auto j) { return positions[i].Y() < positions[j].Y(); });
   for (const auto strandIdx : order)
   {
      const Float64 Y = positions[strandIdx].Y();
      if (rows.empty() || rows.back().Elevation + RowTolerance < Y) rows.push_back({ Y, {} });
      rows.back().Strands.push_back(strandIdx);
   }
   for (auto& row : rows) std::sort(row.Strands.begin(), row.Strands.end());
   return rows;
}

StrandIndexType CSegmentStrands::GetDebondedStrandCount(pgsTypes::StrandType type, pgsTypes::MemberEndType end) const
{
   StrandIndexType count = 0;
   for (StrandIndexType strandIdx = 0; strandIdx < GetStrandCount(type); strandIdx++)
   {
      if (IsDebonded(type, strandIdx, end)) count++;
   }
   return count;
}

StrandIndexType CSegmentStrands::GetDebondedStrandCount(pgsTypes::StrandType type, const Row& row) const
{
   StrandIndexType start = 0;
   StrandIndexType end = 0;
   StrandIndexType either = 0;
   for (const auto strandIdx : row.Strands)
   {
      const bool atStart = IsDebonded(type, strandIdx, pgsTypes::metStart);
      const bool atEnd = IsDebonded(type, strandIdx, pgsTypes::metEnd);
      if (atStart) start++;
      if (atEnd) end++;
      if (atStart || atEnd) either++;
   }
   return HasGrids() ? Max(start, end) : either;
}

bool CSegmentStrands::IsExteriorStrandDebonded(pgsTypes::StrandType type, const Row& row) const
{
   PRECONDITIONX(!row.Strands.empty(), _T("a row has at least one strand"));
   const auto positions = GetPositions(type, 0.0);
   const auto [left, right] = std::minmax_element(row.Strands.begin(), row.Strands.end(), [&positions](auto i, auto j) { return positions[i].X() < positions[j].X(); });
   const auto is_debonded = [&](StrandIndexType strandIdx) { return IsDebonded(type, strandIdx, pgsTypes::metStart) || IsDebonded(type, strandIdx, pgsTypes::metEnd); };
   return is_debonded(*left) || is_debonded(*right);
}

std::vector<CSegmentStrands::DebondSection> CSegmentStrands::GetDebondSections(pgsTypes::StrandType type, pgsTypes::MemberEndType end) const
{
   std::map<Float64, std::vector<StrandIndexType>> lengths;
   for (StrandIndexType strandIdx = 0; strandIdx < GetStrandCount(type); strandIdx++)
   {
      if (IsDebonded(type, strandIdx, end)) lengths[GetLength(m_Strands.GetDebonded(GetType(type), strandIdx), end)].push_back(strandIdx);
   }
   std::vector<DebondSection> sections;
   for (auto& [length, strands] : lengths) sections.push_back({ length, std::move(strands) });
   if (end == pgsTypes::metEnd) std::reverse(sections.begin(), sections.end()); // the longest debonding ends first
   return sections;
}

std::vector<CSegmentStrands::DebondConfiguration> CSegmentStrands::GetDebondConfigurations(pgsTypes::StrandType type, const Row& row) const
{
   std::vector<DebondConfiguration> configurations;
   for (const auto strandIdx : row.Strands)
   {
      if (!IsDebonded(type, strandIdx, pgsTypes::metStart) && !IsDebonded(type, strandIdx, pgsTypes::metEnd)) continue;
      const auto& debonded = m_Strands.GetDebonded(GetType(type), strandIdx);
      auto found = std::find_if(configurations.begin(), configurations.end(), [&](const auto& c) { return IsEqual(c.Start, debonded.Start) && IsEqual(c.End, debonded.End); });
      if (found == configurations.end()) found = configurations.insert(found, DebondConfiguration{ debonded.Start, debonded.End, {}, {} });
      found->Strands.push_back(strandIdx);
   }

   const auto positions = GetPositions(type, 0.0);
   for (auto& configuration : configurations)
   {
      for (const auto strandIdx : configuration.Strands)
      {
         configuration.CG.X() += positions[strandIdx].X() / configuration.Strands.size();
         configuration.CG.Y() += positions[strandIdx].Y() / configuration.Strands.size();
      }
   }
   return configurations;
}

Float64 CSegmentStrands::GetMaxHarpedStrandSlope(Float64 Xs) const
{
   Float64 run;
   Float64 maxRise = 0.0;
   for (const Float64 rise : GetHarpedStrandRises(Xs, &run))
   {
      if (fabs(maxRise) < fabs(rise)) maxRise = rise;
   }
   return IsZero(maxRise) ? Float64_Max : run / maxRise;
}

Float64 CSegmentStrands::GetAverageHarpedStrandSlope(Float64 Xs) const
{
   Float64 run;
   const auto rises = GetHarpedStrandRises(Xs, &run);
   const Float64 rise = rises.empty() ? 0.0 : std::accumulate(rises.begin(), rises.end(), 0.0) / rises.size();
   return IsZero(rise) ? Float64_Max : run / rise;
}

Float64 CSegmentStrands::GetHighestHarpedStrand(HarpingPoint point1, HarpingPoint point2) const
{
   if (GetStrandCount(pgsTypes::Harped) == 0) return 0.0;
   Float64 highest = -Float64_Max;
   for (const auto point : { point1, point2 })
   {
      for (const auto& strand : GetPositions(pgsTypes::Harped, m_HarpingPoints[point])) highest = Max(highest, strand.Y());
   }
   return highest;
}

bool CSegmentStrands::IsDebonded(pgsTypes::StrandType type, StrandIndexType strandIdx, pgsTypes::MemberEndType end) const
{
   return !IsZero(GetLength(m_Strands.GetDebonded(GetType(type), strandIdx), end));
}

// How much each harped strand goes up in the part of the segment between two harping points
std::vector<Float64> CSegmentStrands::GetHarpedStrandRises(Float64 Xs, Float64* pRun) const
{
   *pRun = 0.0;
   if (GetStrandCount(pgsTypes::Harped) == 0) return {};
   const auto is_between = [&](HarpingPoint p1, HarpingPoint p2) { return IsLE(m_HarpingPoints[p1], Xs) && IsLE(Xs, m_HarpingPoints[p2]) && IsLT(m_HarpingPoints[p1], m_HarpingPoints[p2]); };
   HarpingPoint p1, p2;
   if (is_between(HarpingPoint::Start, HarpingPoint::Left)) { p1 = HarpingPoint::Start; p2 = HarpingPoint::Left; }
   else if (is_between(HarpingPoint::Right, HarpingPoint::End)) { p1 = HarpingPoint::Right; p2 = HarpingPoint::End; }
   else if (is_between(HarpingPoint::Left, HarpingPoint::Right)) { p1 = HarpingPoint::Left; p2 = HarpingPoint::Right; }
   else return {};

   *pRun = m_HarpingPoints[p2] - m_HarpingPoints[p1];
   return GetHarpedStrandRises(p1, p2);
}

std::vector<Float64> CSegmentStrands::GetHarpedStrandRises(HarpingPoint point1, HarpingPoint point2) const
{
   const Float64 X1 = m_HarpingPoints[point1];
   const Float64 X2 = m_HarpingPoints[point2];
   auto rises = m_Strands.GetPath(Native::StrandType::Harped).GetSlopes(*m_Segment, (X1 + X2) / 2);
   for (auto& rise : rises) rise *= X2 - X1;
   return rises;
}

bool CSegmentStrands::IsHarpedStrandDrapeUpsideDown() const
{
   if (GetStrandCount(pgsTypes::Harped) == 0) return false;

   const auto get_bottom = [this](HarpingPoint point)
   {
      const Float64 X = m_HarpingPoints[point];
      const Float64 height = m_Segment->CreateGirderSection(X, Native::SectionBias::Left)->GetShape().GetBoundingBox().Height();
      return m_Segment->GetTopElevation(X) - m_Segment->GetPrecamber(X) - height;
   };
   // how much the steepest strand goes up, relative to the bottom of the girder
   const auto get_rise = [&](HarpingPoint point1, HarpingPoint point2)
   {
      if (!IsLT(m_HarpingPoints[point1], m_HarpingPoints[point2])) return 0.0;
      const Float64 bottomRise = get_bottom(point2) - get_bottom(point1);
      Float64 steepest = 0.0;
      for (const Float64 rise : GetHarpedStrandRises(point1, point2))
      {
         if (fabs(steepest) < fabs(rise - bottomRise)) steepest = rise - bottomRise;
      }
      return IsZero(steepest) ? 0.0 : steepest;
   };
   return 0.0 < get_rise(HarpingPoint::Start, HarpingPoint::Left) || get_rise(HarpingPoint::Right, HarpingPoint::End) < 0.0;
}
