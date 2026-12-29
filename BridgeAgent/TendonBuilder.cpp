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
#include "TendonBuilder.h"
#include <PsgLib/DuctLibraryEntry.h>
#include <PsgLib/GirderGroupData.h>
#include <PsgLib/GirderLabel.h>
#include <PsgLib/PrecastSegmentData.h>
#include <PsgLib/SplicedGirderData.h>
#include <PGSuperTypes.h>

namespace Native = WBFL::GenericBridge; // the classes of the COM library have the same names

namespace
{
   Native::Tendon::JackingEnd GetJackingEnd(pgsTypes::JackingEndType end)
   {
      switch (end)
      {
      case pgsTypes::jeStart: return Native::Tendon::JackingEnd::Left;
      case pgsTypes::jeEnd: return Native::Tendon::JackingEnd::Right;
      default: return Native::Tendon::JackingEnd::Both;
      }
   }

   Native::Tendon::Duct GetDuct(const DuctLibraryEntry& entry)
   {
      return { entry.GetOD(), entry.GetID(), entry.GetNominalDiameter() };
   }

   // a negative distance is a fraction of a length
   Float64 ResolveDistance(Float64 distance, Float64 length)
   {
      return distance < 0.0 ? -distance * length : distance;
   }
}

CTendonBuilder::CTendonBuilder(const IGirderLayout& layout, const CSplicedGirderData& girder, const Native::SuperstructureMember& member, StressingIntervals intervals) :
   m_Layout(layout), m_Girder(girder), m_Member(member), m_Intervals(std::move(intervals))
{
}

void CTendonBuilder::SetReportProblem(ReportProblem report)
{
   m_Report = std::move(report);
}

std::vector<CTendonBuilder::TendonPtr> CTendonBuilder::CreateGirderTendons() const
{
   const auto& input = *m_Girder.GetPostTensioning();
   const auto section = m_Member.GetSegment(0).CreateGirderSection(0.0, Native::SectionBias::Right);
   std::vector<TendonPtr> tendons;
   for (DuctIndexType ductIdx = 0; ductIdx < input.GetDuctCount(); ductIdx++)
   {
      const auto& duct = *input.GetDuct(ductIdx);
      const auto path = duct.DuctGeometryType == CDuctGeometry::Parabolic ? CreateParabolicPath(ductIdx, duct.ParabolicDuctGeometry) : CreateLinearPath(ductIdx, duct.LinearDuctGeometry);
      const auto nWebs = section->GetWebCount();
      AddTendons(tendons, path, *section, [&](WebIndexType webIdx)
      {
         // the tendon works together with the girder in the interval after it is stressed, when it is grouted
         const auto intervalIdx = m_Intervals.GirderTendon(nWebs * ductIdx + webIdx) + 1;
         return Native::Tendon(GetDuct(*duct.pDuctLibEntry), std::make_shared<Native::PrestressingStrand>(*input.pStrand, intervalIdx), duct.nStrands, GetJackingEnd(duct.JackingEnd));
      });
   }
   return tendons;
}

std::vector<CTendonBuilder::TendonPtr> CTendonBuilder::CreateSegmentTendons(const CPrecastSegmentData& segment) const
{
   const auto segIdx = segment.GetSegmentKey().segmentIndex;
   const auto& model = m_Member.GetSegment(segIdx);
   const Float64 length = model.GetLength();
   const auto get_point = [&](const CSegmentDuctData& duct, CSegmentDuctData::DuctPointType type, Float64 Xs) -> PathPoint
   {
      const auto& [offset, face] = duct.DuctPoint[type];
      if (face == pgsTypes::TopFace) return { Xs, -offset };
      return { Xs, offset - model.CreateGirderSection(Xs, 0.0 < Xs ? Native::SectionBias::Left : Native::SectionBias::Right)->GetNominalHeight() };
   };

   const auto section = model.CreateGirderSection(0.0, Native::SectionBias::Right);
   const auto& input = segment.Tendons;
   std::vector<TendonPtr> tendons;
   for (DuctIndexType ductIdx = 0; ductIdx < input.GetDuctCount(); ductIdx++)
   {
      const auto& duct = *input.GetDuct(ductIdx);
      const auto start = get_point(duct, CSegmentDuctData::Left, 0.0);
      const auto end = get_point(duct, CSegmentDuctData::Right, length);
      Path path;
      if (duct.DuctGeometryType == CSegmentDuctData::Parabolic)
      {
         const auto middle = get_point(duct, CSegmentDuctData::Middle, length / 2);
         path = { { start, middle, PieceType::FlatEnd }, { middle, end, PieceType::FlatStart } };
      }
      else
      {
         path = { { start, end, PieceType::Line } };
      }
      AddTendons(tendons, path, *section, [&](WebIndexType)
      {
         const auto intervalIdx = m_Intervals.SegmentTendons(segIdx) + 1; // when it is grouted
         return Native::Tendon(GetDuct(*duct.pDuctLibEntry), std::make_shared<Native::PrestressingStrand>(*input.m_pStrand, intervalIdx), duct.nStrands, GetJackingEnd(duct.JackingEnd));
      });
   }
   return tendons;
}

void CTendonBuilder::AddTendons(std::vector<TendonPtr>& tendons, const Path& path, const Native::GirderSection& section, const std::function<Native::Tendon(WebIndexType)>& create) const
{
   for (WebIndexType webIdx = 0; webIdx < section.GetWebCount(); webIdx++)
   {
      const auto web = section.GetWebPlane(webIdx);
      const auto get_point = [&](const PathPoint& point) { return WBFL::Geometry::Point3d(web.GetX(point.Y, point.Z), point.Y, point.Z); };
      auto tendon = std::make_shared<Native::Tendon>(create(webIdx));
      // A straight duct keeps the distance from the center of the girder that it has at its start
      const Float64 Xline = path.empty() ? 0.0 : get_point(path.front().Start).X();
      for (const auto& piece : path)
      {
         if (piece.Type == PieceType::Line)
         {
            tendon->AddSegment(std::make_shared<Native::LinearTendonSegment>(WBFL::Geometry::Point3d(Xline, piece.Start.Y, piece.Start.Z), WBFL::Geometry::Point3d(Xline, piece.End.Y, piece.End.Z)));
            continue;
         }
         using FlatEnd = Native::ParabolicTendonSegment::FlatEnd;
         tendon->AddSegment(std::make_shared<Native::ParabolicTendonSegment>(get_point(piece.Start), get_point(piece.End), piece.Type == PieceType::FlatStart ? FlatEnd::Start : FlatEnd::End));
      }
      tendons.push_back(std::move(tendon));
   }
}

bool CTendonBuilder::AddPiece(Path& path, const PathPoint& start, const PathPoint& end, PieceType type, DuctIndexType ductIdx, SpanIndexType spanIdx, LPCTSTR name) const
{
   if (::IsLT(start.Z, end.Z))
   {
      path.push_back({ start, end, type });
      return true;
   }
   if (m_Report)
   {
      std::_tostringstream os;
      os << _T("Span ") << LABEL_SPAN(spanIdx) << _T(", Duct ") << LABEL_DUCT(ductIdx) << _T(": ") << name << _T(" segment is invalid. Correct duct definition.");
      m_Report(os.str(), true);
   }
   return false;
}

CTendonBuilder::Path CTendonBuilder::CreateLinearPath(DuctIndexType ductIdx, const CLinearDuctGeometry& geometry) const
{
   const Float64 length = m_Layout.GetGirderLength();
   const bool isAlongGirder = geometry.GetMeasurementType() == CLinearDuctGeometry::AlongGirder;

   Float64 location, offset;
   CDuctGeometry::OffsetType offsetType;
   geometry.GetPoint(0, &location, &offset, &offsetType);
   auto start = GetPoint(ResolveDistance(location, length), offset, offsetType);
   Path path;
   for (IndexType pointIdx = 1; pointIdx < geometry.GetPointCount(); pointIdx++)
   {
      geometry.GetPoint(pointIdx, &location, &offset, &offsetType);
      const Float64 Xg = isAlongGirder ? ResolveDistance(location, length) : start.Z + location;
      if (length < Xg)
      {
         if (m_Report)
         {
            std::_tostringstream os;
            os << _T("Duct ") << LABEL_DUCT(ductIdx) << _T(": Point ") << LABEL_INDEX(pointIdx) << _T(" is beyond the end of the girder. This point has been ignored. Correct duct definition.");
            m_Report(os.str(), false);
         }
         continue;
      }
      const auto end = GetPoint(Xg, offset, offsetType);
      if (!::IsLT(start.Z, end.Z)) continue; // two points at the same location
      path.push_back({ start, end, PieceType::Line });
      start = end;
   }
   return path;
}

// Where a tendon starts that begins at a pier, from the start of the girder
Float64 CTendonBuilder::GetStartOfPath(PierIndexType startPierIdx) const
{
   const auto [firstSpanIdx, lastSpanIdx] = m_Layout.GetSpans();
   Float64 Xg = 0.0;
   for (SpanIndexType spanIdx = firstSpanIdx; spanIdx < startPierIdx; spanIdx++)
   {
      Xg += m_Layout.GetSpanLength(spanIdx);
      if (spanIdx == 0) Xg += m_Layout.GetEndDistance(0, pgsTypes::metStart); // the length of the first span is measured from the bearing
   }
   if (startPierIdx == firstSpanIdx || startPierIdx == 0) return Xg;

   // it starts at the face of the segment, not at the pier
   const auto [back, ahead] = m_Layout.GetSegmentsAtPier(startPierIdx);
   if (back != INVALID_INDEX) Xg += m_Layout.GetBearingOffset(ahead, pgsTypes::metStart);
   if (ahead != INVALID_INDEX) Xg -= m_Layout.GetEndDistance(ahead, pgsTypes::metStart);
   return Xg;
}

// Where a tendon ends that goes to a pier, from the start of the girder
Float64 CTendonBuilder::GetEndOfPath(PierIndexType endPierIdx) const
{
   const auto [firstSpanIdx, lastSpanIdx] = m_Layout.GetSpans();
   const SpanIndexType endSpanIdx = endPierIdx - 1;
   Float64 Xg = m_Layout.GetGirderLength();
   if (endSpanIdx == lastSpanIdx) return Xg;

   Xg -= m_Layout.GetEndDistance(m_Member.GetSegmentCount() - 1, pgsTypes::metEnd);
   for (SpanIndexType spanIdx = endPierIdx; spanIdx <= lastSpanIdx; spanIdx++) Xg -= m_Layout.GetSpanLength(spanIdx);
   if (endPierIdx == lastSpanIdx - 1) return Xg;

   // it ends at the face of the segment, not at the pier
   const auto [back, ahead] = m_Layout.GetSegmentsAtPier(endPierIdx);
   if (back != INVALID_INDEX) Xg -= m_Layout.GetBearingOffset(back, pgsTypes::metEnd);
   if (ahead != INVALID_INDEX) Xg += m_Layout.GetEndDistance(back, pgsTypes::metEnd);
   return Xg;
}

CTendonBuilder::Path CTendonBuilder::CreateParabolicPath(DuctIndexType ductIdx, const CParabolicDuctGeometry& geometry) const
{
   const SegmentIndexType lastSegIdx = m_Member.GetSegmentCount() - 1;
   PierIndexType startPierIdx, endPierIdx;
   geometry.GetRange(&startPierIdx, &endPierIdx);
   const SpanIndexType startSpanIdx = startPierIdx;
   const SpanIndexType endSpanIdx = endPierIdx - 1;
   const auto [firstSpanIdx, lastSpanIdx] = m_Layout.GetSpans();
   const Float64 startEndDistance = m_Layout.GetEndDistance(0, pgsTypes::metStart);
   const Float64 endEndDistance = m_Layout.GetEndDistance(lastSegIdx, pgsTypes::metEnd);
   const bool isOneSpan = startSpanIdx == endSpanIdx && endSpanIdx == lastSpanIdx;

   // the length that the fractions of the first span are for
   Float64 startLength = m_Layout.GetSpanLength(startSpanIdx);
   if (startSpanIdx == 0) startLength += startEndDistance;
   if (isOneSpan) startLength += endEndDistance;

   Path path;
   PierIndexType pierIdx;
   Float64 distance, offset;
   CDuctGeometry::OffsetType offsetType;
   const Float64 startOfPath = GetStartOfPath(startPierIdx);
   Float64 pierLocation = startOfPath;

   // from the start to the low point of the first span
   geometry.GetStartPoint(&pierIdx, &distance, &offset, &offsetType);
   const auto start = GetPoint(startOfPath + ResolveDistance(distance, startLength), offset, offsetType);
   geometry.GetLowPoint(startSpanIdx, &distance, &offset, &offsetType);
   auto low = GetPoint(start.Z + ResolveDistance(distance, startLength), offset, offsetType);
   if (!AddPiece(path, start, low, PieceType::FlatEnd, ductIdx, startSpanIdx, _T("Start to Low"))) return path;

   // over the piers: low point, inflection point, high point, inflection point and low point
   const auto get_inflection = [this](const PathPoint& a, const PathPoint& b, Float64 Z) -> PathPoint { return { Z, (b.Y * (Z - a.Z) + a.Y * (b.Z - Z)) / (b.Z - a.Z) }; };
   for (pierIdx = startPierIdx + 1; pierIdx < endPierIdx; pierIdx++)
   {
      const SpanIndexType prevSpanIdx = pierIdx - 1;
      const SpanIndexType nextSpanIdx = pierIdx;
      Float64 leftDistance, highOffset, rightDistance;
      CDuctGeometry::OffsetType highOffsetType;
      geometry.GetHighPoint(pierIdx, &leftDistance, &highOffset, &highOffsetType, &rightDistance);
      pierLocation += m_Layout.GetSpanLength(prevSpanIdx);
      if (prevSpanIdx == startSpanIdx) pierLocation += startEndDistance;
      const auto high = GetPoint(pierLocation, highOffset, highOffsetType);
      const auto left = get_inflection(low, high, high.Z - ResolveDistance(leftDistance, high.Z - low.Z));
      if (!AddPiece(path, low, left, PieceType::FlatStart, ductIdx, prevSpanIdx, _T("Low to IP"))) return path;
      if (!AddPiece(path, left, high, PieceType::FlatEnd, ductIdx, prevSpanIdx, _T("IP to High"))) return path;

      geometry.GetLowPoint(nextSpanIdx, &distance, &offset, &offsetType);
      Float64 spanLength = m_Layout.GetSpanLength(nextSpanIdx);
      if (nextSpanIdx == endSpanIdx) spanLength += endEndDistance;
      distance = ResolveDistance(distance, spanLength);
      if (nextSpanIdx == endSpanIdx) distance = spanLength - distance; // it is measured from the end of the last span
      const auto nextLow = GetPoint(high.Z + distance, offset, offsetType);
      const auto right = get_inflection(high, nextLow, high.Z + ResolveDistance(rightDistance, nextLow.Z - high.Z));
      if (!AddPiece(path, high, right, PieceType::FlatStart, ductIdx, nextSpanIdx, _T("High to IP"))) return path;
      if (!AddPiece(path, right, nextLow, PieceType::FlatEnd, ductIdx, nextSpanIdx, _T("IP to Low"))) return path;
      low = nextLow;
   }

   // from the last low point to the end
   geometry.GetEndPoint(&pierIdx, &distance, &offset, &offsetType);
   Float64 endLength = m_Layout.GetSpanLength(endSpanIdx) + endEndDistance;
   if (isOneSpan) endLength += m_Layout.GetEndDistance(0, pgsTypes::metEnd);
   const auto end = GetPoint(GetEndOfPath(endPierIdx) - ResolveDistance(distance, endLength), offset, offsetType);
   AddPiece(path, low, end, PieceType::FlatStart, ductIdx, endSpanIdx, _T("Low to End"));
   return path;
}

CTendonBuilder::PathPoint CTendonBuilder::GetPoint(Float64 Xg, Float64 offset, CDuctGeometry::OffsetType offsetType) const
{
   if (offsetType == CDuctGeometry::TopGirder) return { Xg, -offset };
   const auto location = m_Member.FindSegment(Xg);
   const auto section = m_Member.GetSegment(location.Segment).CreateGirderSection(location.Xs, 0.0 < location.Xs ? Native::SectionBias::Left : Native::SectionBias::Right);
   return { Xg, offset - section->GetNominalHeight() };
}
